#define LOG_LOCAL_LEVEL ESP_LOG_DEBUG
#include "esp_log.h"
#include "sdkconfig.h"

#include <limits.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "controller.h"
#include "ldr.h"
#include "types.h"

static const char *TAG = "controller_task";

static const char *sensor_name(sensor_id_t id)
{
    switch (id) {
        case SENSOR_AHT10: return "AHT10";
        case SENSOR_AHT20: return "AHT20";
        default:           return "UNKNOWN";
    }
}

static const char *state_name(system_state_t state)
{
    switch (state) {
        case SYS_STATE_OFF:                  return "OFF";
        case SYS_STATE_NORMAL:               return "NORMAL";
        case SYS_STATE_LID_OPEN:             return "LID_OPEN";
        case SYS_STATE_CRITICAL_TEMPERATURE: return "CRITICAL_TEMPERATURE";
        case SYS_STATE_SENSOR_ERROR:         return "SENSOR_ERROR";
        default:                             return "UNKNOWN";
    }
}

// Calcula a média de temperatura e umidade interna usando os sensores válidos (redundância AHT10 + AHT20)
static bool effective_internal_readings(const sensor_reading_t *aht10, const sensor_reading_t *aht20, float *out_temp, float *out_hum)
{
    if (aht10->valid && aht20->valid) {
        *out_temp = (aht10->temperature + aht20->temperature) / 2.0f;
        *out_hum  = (aht10->humidity + aht20->humidity) / 2.0f;
        return true;
    }
    if (aht10->valid) {
        *out_temp = aht10->temperature;
        *out_hum  = aht10->humidity;
        return true;
    }
    if (aht20->valid) {
        *out_temp = aht20->temperature;
        *out_hum  = aht20->humidity;
        return true;
    }
    return false;
}

void controller_task(void *pvParameters)
{
    esp_log_level_set(TAG, ESP_LOG_DEBUG);

    controller_parameters_t *params = (controller_parameters_t *)pvParameters;
    if (params == NULL || params->sensor_queue == NULL ||
        params->http_queue == NULL || params->led_rgb_handle == NULL ||
        params->buzzer_handle == NULL) {
        ESP_LOGE(TAG, "Parâmetros inválidos para o controller_task");
        vTaskDelete(NULL);
    }

    sensor_reading_t last_aht10 = { .sensor_id = SENSOR_AHT10, .valid = false };
    sensor_reading_t last_aht20 = { .sensor_id = SENSOR_AHT20, .valid = false };
    bool got_any_temp_msg = false;

    bool mc38a_open = false;
    bool ldr_light = false;

    // Força envio do estado inicial na primeira iteração
    system_state_t last_state = SYS_STATE_OFF;
    TickType_t last_http_post_tick = 0;
    bool sent_first_post = false;

    ESP_LOGI(TAG, "Controller iniciado. Faixa permitida: %d °C até %d °C | POST periódico: %d ms",
             CONFIG_MIN_TEMP, CONFIG_MAX_TEMP, CONFIG_HTTP_POST_INTERVAL_MS);

    sensor_reading_t reading;
    uint32_t notify_bits = 0;

    while (1) {
        // Lê a fila de temperatura/umidade com timeout de 50 ms
        if (xQueueReceive(params->sensor_queue, &reading, pdMS_TO_TICKS(50)) == pdTRUE) {
            got_any_temp_msg = true;
            if (reading.sensor_id == SENSOR_AHT10) {
                last_aht10 = reading;
            } else if (reading.sensor_id == SENSOR_AHT20) {
                last_aht20 = reading;
            }

            if (reading.valid) {
                ESP_LOGD(TAG, "[%s] Temp: %.2f °C | Umidade: %.2f %%",
                         sensor_name(reading.sensor_id), reading.temperature, reading.humidity);
            } else {
                ESP_LOGW(TAG, "[%s] Leitura inválida recebida", sensor_name(reading.sensor_id));
            }
        }

        // Verifica notificações do MC-38A e LDR
        bool lid_event_received = false;
        if (xTaskNotifyWait(0x00, ULONG_MAX, &notify_bits, 0) == pdTRUE) {
            if (notify_bits & NOTIFY_LDR_LIGHT) {
                ldr_light = true;
                lid_event_received = true;
                ESP_LOGD(TAG, "[LDR] Luz detectada (CLARO) | raw=%d", ldr_get_last_raw());
            }
            if (notify_bits & NOTIFY_LDR_DARK) {
                ldr_light = false;
                lid_event_received = true;
                ESP_LOGD(TAG, "[LDR] Ambiente escuro (ESCURO) | raw=%d", ldr_get_last_raw());
            }
            if (notify_bits & NOTIFY_MC38A_OPEN) {
                mc38a_open = true;
                lid_event_received = true;
                ESP_LOGD(TAG, "[MC-38A] Contato magnético ABERTO");
            }
            if (notify_bits & NOTIFY_MC38A_CLOSED) {
                mc38a_open = false;
                lid_event_received = true;
                ESP_LOGD(TAG, "[MC-38A] Contato magnético FECHADO");
            }
        }

        // Avalia o estado atual do sistema
        float temp_avg = 0.0f;
        float hum_avg = 0.0f;
        bool temp_ok = effective_internal_readings(&last_aht10, &last_aht20, &temp_avg, &hum_avg);
        bool lid_open = (mc38a_open || ldr_light);

        system_state_t next_state = SYS_STATE_NORMAL;
        if (temp_ok && (temp_avg < CONFIG_MIN_TEMP || temp_avg > CONFIG_MAX_TEMP)) {
            next_state = SYS_STATE_CRITICAL_TEMPERATURE;
        } else if (got_any_temp_msg && !temp_ok) {
            next_state = SYS_STATE_SENSOR_ERROR;
        } else if (lid_open) {
            next_state = SYS_STATE_LID_OPEN;
        } else {
            next_state = SYS_STATE_NORMAL;
        }

        // Notifica os atuadores apenas quando o estado muda
        bool state_changed = (next_state != last_state);
        if (state_changed) {
            last_state = next_state;
            ESP_LOGI(TAG, "Estado do sistema -> %s (Temp = %.2f °C, Umid = %.1f %%, Tampa = %s)", state_name(next_state), temp_avg, hum_avg, lid_open ? "ABERTA" : "FECHADA");
            xTaskNotify(params->led_rgb_handle, (uint32_t)next_state, eSetValueWithOverwrite);
            xTaskNotify(params->buzzer_handle,  (uint32_t)next_state, eSetValueWithOverwrite);
        }

        // Envia telemetria única quando há mudança de estado, evento de porta ou intervalo periódico
        TickType_t now = xTaskGetTickCount();
        bool interval_elapsed = !sent_first_post || ((now - last_http_post_tick) >= pdMS_TO_TICKS(CONFIG_HTTP_POST_INTERVAL_MS));

        if (temp_ok && (state_changed || lid_event_received || interval_elapsed)) {
            http_posting_t post_data = {
                .temp_interna    = temp_avg,
                .umidade_interna = hum_avg,
                .porta_aberta    = lid_open,
                .luz_interna     = (float)ldr_get_last_raw(),
                .alarme_local    = (next_state != SYS_STATE_NORMAL),
            };

            if (xQueueSend(params->http_queue, &post_data, pdMS_TO_TICKS(50)) == pdTRUE) {
                last_http_post_tick = now;
                sent_first_post = true;
            } else {
                ESP_LOGW(TAG, "Fila HTTP cheia, leitura descartada");
            }
        }
    }
}
