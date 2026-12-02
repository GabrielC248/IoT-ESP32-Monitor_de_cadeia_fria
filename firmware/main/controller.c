#define LOG_LOCAL_LEVEL ESP_LOG_DEBUG
#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "controller.h"
#include "types.h"

//intervalo de 5 minutos para envio periódico
#define INTERVALO_POST pdMS_TO_TICKS(1 * 60 * 1000)  //1minuto

static const char *TAG = "controller_task";

// Função para obter o nome do sensor a partir do sensor_id_t
static const char *sensor_name(sensor_id_t id)
{
    switch (id) {
        case SENSOR_AHT10:
            return "AHT10";
        case SENSOR_AHT20:
            return "AHT20";
        default:
            return "UNKNOWN";
    }
}

// Função para obter o nome do estado do sistema a partir do system_state_t
static const char *state_name(system_state_t state)
{
    switch (state) {
        case SYS_STATE_OFF:
            return "OFF";
        case SYS_STATE_NORMAL:
            return "NORMAL";
        case SYS_STATE_LID_OPEN:
            return "LID_OPEN";
        case SYS_STATE_CRITICAL_TEMPERATURE:
            return "CRITICAL_TEMPERATURE";
        case SYS_STATE_SENSOR_ERROR:
            return "SENSOR_ERROR";
        default:
            return "UNKNOWN";
    }
}

// Função para calcular a temperatura a ser considerada pelo sistema a partir das leituras dos sensores
static bool effective_temperature(const sensor_reading_t *aht10, const sensor_reading_t *aht20, float *out_temp)
{
    if (aht10->valid && aht20->valid) {
        *out_temp = (aht10->temperature + aht20->temperature) / 2.0f;
        return true;
    }
    if (aht10->valid) {
        *out_temp = aht10->temperature;
        return true;
    }
    if (aht20->valid) {
        *out_temp = aht20->temperature;
        return true;
    }
    return false;
}

// Task do controller
void controller_task(void *pvParameters)
{

    //variável para dados a serem enviados ao post
    http_posting_t http_posting;
    // http_posting.temp_interna=2;
    // http_posting.temp_externa=13;
    // http_posting.porta_aberta = false;
    // http_posting.luz_interna = 750;
    // http_posting.alarme_local = true;
    // http_posting.umidade_externa = 24;
    // http_posting.umidade_interna=23;
    
    
    // float umidade1, umidade2;
    // Ativa o log de DEBUG só para o controller_task
    esp_log_level_set(TAG, ESP_LOG_DEBUG);

    controller_parameters_t *params = (controller_parameters_t *)pvParameters;
    if (params == NULL || params->sensor_queue == NULL || params->led_rgb_handle == NULL) {
        ESP_LOGE(TAG, "Parâmetros inválidos para o controller_task");
        vTaskDelete(NULL);
    }

    sensor_reading_t last_aht10 = {.sensor_id = SENSOR_AHT10, .valid = false};
    sensor_reading_t last_aht20 = {.sensor_id = SENSOR_AHT20, .valid = false};
    bool got_any_temp_msg = false;
    //salva dados default
    http_posting.temp_interna=6;
    http_posting.temp_externa=6;
    http_posting.umidade_externa = 10;
    http_posting.umidade_interna= 10;

    bool mc38a_open = false;
    bool ldr_light = false;

    http_posting.luz_interna = 750; //claro >500 no back
    http_posting.porta_aberta = false; //porta inicialmente fechada
    http_posting.alarme_local = false; //alarme inicialmente desligado

    QueueHandle_t sensors_queue = (QueueHandle_t)pvParameters;
    if (sensors_queue == NULL) {
        ESP_LOGE(TAG, "QueueHandle_t inválido!");
        vTaskDelete(NULL);
    }

    // Força envio do estado inicial na primeira iteração
    system_state_t last_state = SYS_STATE_OFF;
    ESP_LOGI(TAG, "Controller iniciado. Faixa permitida: %d °C até %d °C", CONFIG_MIN_TEMP, CONFIG_MAX_TEMP);

    sensor_reading_t reading;
    uint32_t notify_bits = 0;
    TickType_t ultimo_envio = xTaskGetTickCount();
    TickType_t agora = xTaskGetTickCount();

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
                ESP_LOGD(TAG, "[%s] Temp: %.2f °C | Umidade: %.2f %%", sensor_name(reading.sensor_id), reading.temperature, reading.humidity);
                
            } else {
                ESP_LOGW(TAG, "[%s] Leitura inválida recebida", sensor_name(reading.sensor_id));
            }
            
        }

        if (last_aht10.valid) {
            http_posting.temp_interna = last_aht10.temperature;
            http_posting.umidade_interna = last_aht10.humidity;
        }

        if (last_aht20.valid) {
            http_posting.temp_externa = last_aht20.temperature;
            http_posting.umidade_externa = last_aht20.humidity;
        }
                

        // Verifica notificações do MC-38A e LDR
        if (xTaskNotifyWait(0x00, ULONG_MAX, &notify_bits, 0) == pdTRUE) {
            if (notify_bits & NOTIFY_LDR_LIGHT) {
                ldr_light = true;
                ESP_LOGD(TAG, "[LDR] Luz detectada (CLARO)");
                http_posting.luz_interna = 750;
            }
            if (notify_bits & NOTIFY_LDR_DARK) {
                ldr_light = false;
                ESP_LOGD(TAG, "[LDR] Ambiente escuro (ESCURO)");
                http_posting.luz_interna = 200;
            }
            if (notify_bits & NOTIFY_MC38A_OPEN) {
                mc38a_open = true;
                ESP_LOGD(TAG, "[MC-38A] Contato magnético ABERTO");
                http_posting.porta_aberta = true;
                http_posting.alarme_local = true;
            }
            if (notify_bits & NOTIFY_MC38A_CLOSED) {
                mc38a_open = false;
                ESP_LOGD(TAG, "[MC-38A] Contato magnético FECHADO");
                http_posting.porta_aberta = false;
                http_posting.alarme_local = false;
            }

            // http_posting.temp_interna = last_aht10.temperature;
            // http_posting.umidade_interna = last_aht10.humidity;               //SALVA LEITURAS DE TEMPERATURA
        
            // http_posting.temp_externa = last_aht20.temperature;
            // http_posting.umidade_externa = last_aht10.humidity;
            

            if (xQueueSend(http_queue, &http_posting, pdMS_TO_TICKS(50)) != pdTRUE) {
                ESP_LOGW(TAG, "dados do notify não enviados para post");
            }
        }

        // if (xQueueSend(http_queue, &http_posting, pdMS_TO_TICKS(50)) != pdTRUE) {
        //     ESP_LOGW(TAG, "dados não enviados para post");
        // }
        // Avalia o estado atual do sistema
        float temp_avg = 0.0f;
        bool temp_ok = effective_temperature(&last_aht10, &last_aht20, &temp_avg);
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
        if (next_state != last_state) {
            last_state = next_state;
            ESP_LOGI(TAG, "Estado do sistema -> %s (Temp = %.2f °C, Tampa = %s)", state_name(next_state), temp_avg, lid_open ? "ABERTA" : "FECHADA");
            xTaskNotify(params->led_rgb_handle, (uint32_t)next_state, eSetValueWithOverwrite);

            //enviar um post aqui
            if (xQueueSend(http_queue, &http_posting, pdMS_TO_TICKS(50)) != pdTRUE) {
                ESP_LOGW(TAG, "dados do notify não enviados para post");
            }

        }

        agora = xTaskGetTickCount();
        //envio periódico de http a cada 5 minutos
        if ((agora - ultimo_envio) >= INTERVALO_POST) {

            if (xQueueSend(http_queue, &http_posting, pdMS_TO_TICKS(50)) == pdTRUE) {
                ESP_LOGI(TAG, "Leitura enviada para fila HTTP");

                ultimo_envio = agora;
            } else {
                ESP_LOGW(TAG, "Fila HTTP cheia. Tentando novamente depois.");
            }
        }

    }
}