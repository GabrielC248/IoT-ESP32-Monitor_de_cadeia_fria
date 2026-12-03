#include <limits.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "driver/ledc.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "buzzer.h"
#include "types.h"

static const char *TAG = "buzzer_task";

// Usa LEDC_TIMER_1 e LEDC_CHANNEL_3 para não conflitar com o LED RGB
#define BUZZER_LEDC_MODE       LEDC_LOW_SPEED_MODE
#define BUZZER_LEDC_TIMER      LEDC_TIMER_1
#define BUZZER_LEDC_CHANNEL    LEDC_CHANNEL_3
#define BUZZER_LEDC_RESOLUTION LEDC_TIMER_10_BIT // 0..1023 (50% = 512)
#define BUZZER_LEDC_MAX_DUTY   ((1U << 10) - 1)
#define BUZZER_DEFAULT_FREQ_HZ 2000

// Frequências dos tons por tipo de alerta (Hz)
#define BUZZER_FREQ_LID_OPEN_HZ   2000
#define BUZZER_FREQ_CRITICAL_HZ   3000
#define BUZZER_FREQ_SENSOR_ERR_HZ 1200

// Configura o timer e o canal LEDC ligados ao GPIO do buzzer passivo e inicia com duty = 0 (nível LOW) para começar totalmente silencioso
static esp_err_t buzzer_init(void)
{
    ledc_timer_config_t timer_conf = {
        .speed_mode = BUZZER_LEDC_MODE,
        .duty_resolution = BUZZER_LEDC_RESOLUTION,
        .timer_num = BUZZER_LEDC_TIMER,
        .freq_hz = BUZZER_DEFAULT_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t ret = ledc_timer_config(&timer_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao configurar timer LEDC do buzzer: %s", esp_err_to_name(ret));
        return ret;
    }

    ledc_channel_config_t ch_conf = {
        .gpio_num = CONFIG_BUZZER_GPIO,
        .speed_mode = BUZZER_LEDC_MODE,
        .channel = BUZZER_LEDC_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BUZZER_LEDC_TIMER,
        .duty = 0, // Inicia em LOW
        .hpoint = 0,
    };
    ret = ledc_channel_config(&ch_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao configurar canal LEDC do buzzer (GPIO %d): %s",
                 CONFIG_BUZZER_GPIO, esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

// Silencia o buzzer zerando o duty cycle (mantém o pino em nível LOW).
static void buzzer_tone_off(void)
{
    // Duty 0%
    ledc_set_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CHANNEL, 0);
    ledc_update_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CHANNEL);
}

// Gera um som contínuo na frequência parametrizada
static void buzzer_tone_on(uint32_t freq_hz)
{
    ledc_set_freq(BUZZER_LEDC_MODE, BUZZER_LEDC_TIMER, freq_hz);
    uint32_t duty = (BUZZER_LEDC_MAX_DUTY * CONFIG_BUZZER_DUTY_PCT) / 100;
    ledc_set_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CHANNEL, duty);
    ledc_update_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CHANNEL);
}

// Aplicao o som estado atual e retorna o tempo até o próximo passo
static TickType_t buzzer_apply_state(system_state_t state, bool beep_on)
{
    switch (state) {
        case SYS_STATE_LID_OPEN:
            // Aviso suave: bipe curto de 150 ms a cada 2 segundos
            if (beep_on) {
                buzzer_tone_on(BUZZER_FREQ_LID_OPEN_HZ);
                return pdMS_TO_TICKS(150);
            } else {
                buzzer_tone_off();
                return pdMS_TO_TICKS(1850);
            }

        case SYS_STATE_CRITICAL_TEMPERATURE:
            // Alarme crítico: bipes agudos e rápidos (200 ms ON / 200 ms OFF)
            if (beep_on) {
                buzzer_tone_on(BUZZER_FREQ_CRITICAL_HZ);
                return pdMS_TO_TICKS(200);
            } else {
                buzzer_tone_off();
                return pdMS_TO_TICKS(200);
            }

        case SYS_STATE_SENSOR_ERROR:
            // Erro de hardware: bipe mais grave (250 ms ON / 750 ms OFF)
            if (beep_on) {
                buzzer_tone_on(BUZZER_FREQ_SENSOR_ERR_HZ);
                return pdMS_TO_TICKS(250);
            } else {
                buzzer_tone_off();
                return pdMS_TO_TICKS(750);
            }

        case SYS_STATE_NORMAL:
        case SYS_STATE_OFF:
        default:
            buzzer_tone_off();
            return portMAX_DELAY;
    }
}

void buzzer_task(void *pvParameters)
{
    (void)pvParameters;

    ESP_LOGI(TAG, "Iniciando Buzzer Passivo no GPIO %d (duty: %d%%)...",
             CONFIG_BUZZER_GPIO, CONFIG_BUZZER_DUTY_PCT);

    if (buzzer_init() != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao inicializar buzzer. Encerrando task.");
        vTaskDelete(NULL);
    }

    system_state_t current_state = SYS_STATE_NORMAL;
    bool beep_on = true;
    uint32_t notify_val = 0;

    while (1) {
        TickType_t wait_ticks = buzzer_apply_state(current_state, beep_on);

        // xTaskNotifyWait serve ao mesmo tempo de temporizador do bipe e receptor instantâneo de novos estados
        if (xTaskNotifyWait(0x00, ULONG_MAX, &notify_val, wait_ticks) == pdTRUE) {
            current_state = (system_state_t)notify_val;
            beep_on = true;
            ESP_LOGD(TAG, "Novo estado do sistema no Buzzer: %d", current_state);
        } else {
            beep_on = !beep_on;
        }
    }
}
