#include "sdkconfig.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "driver/ledc.h"

#include "led_rgb.h"
#include "types.h"

static const char *TAG = "led_rgb_task";

#define LEDC_MODE       LEDC_LOW_SPEED_MODE
#define LEDC_TIMER      LEDC_TIMER_0
#define LEDC_RESOLUTION LEDC_TIMER_8_BIT
#define LEDC_FREQ_HZ    5000

#define LEDC_CH_R LEDC_CHANNEL_0
#define LEDC_CH_G LEDC_CHANNEL_1
#define LEDC_CH_B LEDC_CHANNEL_2

// Configura 1 timer LEDC e 3 canais PWM (R, G, B) para o LED RGB
static esp_err_t led_rgb_init(void)
{
    // Configura o timer compartilhado pelos 3 canais
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_MODE,
        .duty_resolution = LEDC_RESOLUTION,
        .timer_num = LEDC_TIMER,
        .freq_hz = LEDC_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    esp_err_t ret = ledc_timer_config(&timer_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao configurar timer LEDC: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configura os 3 canais
    const struct {
        ledc_channel_t channel;
        int gpio;
    } channels[3] = {
        {LEDC_CH_R, CONFIG_LED_RGB_R_GPIO},
        {LEDC_CH_G, CONFIG_LED_RGB_G_GPIO},
        {LEDC_CH_B, CONFIG_LED_RGB_B_GPIO},
    };

    for (int i = 0; i < 3; i++) {
        ledc_channel_config_t ch_conf = {
            .gpio_num = channels[i].gpio,
            .speed_mode = LEDC_MODE,
            .channel = channels[i].channel,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LEDC_TIMER,
            .duty = 0,
            .hpoint = 0,
        };
        ret = ledc_channel_config(&ch_conf);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Falha ao configurar canal LEDC %d (GPIO %d): %s",
                     channels[i].channel, channels[i].gpio, esp_err_to_name(ret));
            return ret;
        }
    }

    return ESP_OK;
}

// Função para definir a cor RGB (0 a 255 por canal) aplicando a porcentagem de brilho do Kconfig
static void led_rgb_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t duty_r = (r * CONFIG_LED_RGB_BRIGHTNESS_PCT) / 100;
    uint32_t duty_g = (g * CONFIG_LED_RGB_BRIGHTNESS_PCT) / 100;
    uint32_t duty_b = (b * CONFIG_LED_RGB_BRIGHTNESS_PCT) / 100;

    ledc_set_duty(LEDC_MODE, LEDC_CH_R, duty_r);
    ledc_update_duty(LEDC_MODE, LEDC_CH_R);

    ledc_set_duty(LEDC_MODE, LEDC_CH_G, duty_g);
    ledc_update_duty(LEDC_MODE, LEDC_CH_G);

    ledc_set_duty(LEDC_MODE, LEDC_CH_B, duty_b);
    ledc_update_duty(LEDC_MODE, LEDC_CH_B);
}

// Aplica a cor correspondente ao estado do sistema e retorna o tempo até o próximo passo
static TickType_t led_rgb_apply_state(system_state_t state, bool blink_on)
{
    if (!blink_on) {
        led_rgb_set_color(0, 0, 0);
    }
    switch (state) {
        case SYS_STATE_NORMAL:
            led_rgb_set_color(0, 255, 0); // Verde fixo
            return portMAX_DELAY;
        case SYS_STATE_LID_OPEN:
            if (blink_on) {
                led_rgb_set_color(255, 48, 0); // Amarelo piscando lento
            }
            return pdMS_TO_TICKS(500);
        case SYS_STATE_CRITICAL_TEMPERATURE:
            if (blink_on) {
                led_rgb_set_color(255, 0, 0); // Vermelho piscando rápido
            }
            return pdMS_TO_TICKS(150);
        case SYS_STATE_SENSOR_ERROR:
            if (blink_on) {
                led_rgb_set_color(255, 0, 255); // Magenta piscando
            }
            return pdMS_TO_TICKS(300);
        case SYS_STATE_OFF:
        default:
            led_rgb_set_color(0, 0, 0);
            return portMAX_DELAY;
    }
}

// Task do LED RGB que recebe notificações da controller_task e atualiza a cor do LED
void led_rgb_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Iniciando LED RGB (R:%d G:%d B:%d)...", CONFIG_LED_RGB_R_GPIO, CONFIG_LED_RGB_G_GPIO, CONFIG_LED_RGB_B_GPIO);
    if (led_rgb_init() != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao inicializar LED RGB");
        vTaskDelete(NULL);
    }

    // Estado inicial ao ligar o sistema
    system_state_t current_state = SYS_STATE_NORMAL;
    bool blink_on = true;
    uint32_t notify_val = 0;

    while (1) {
        // Atualiza o LED e recebe o tempo que deve esperar antes de alternar a piscada
        TickType_t wait_ticks = led_rgb_apply_state(current_state, blink_on);

        // O xTaskNotifyWait funciona ao mesmo tempo como delay da piscada e como receptor dos comandos da controller_task
        if (xTaskNotifyWait(0x00, ULONG_MAX, &notify_val, wait_ticks) == pdTRUE) {
            // Quando chega um novo estado, atualiza o estado e força blink_on = true para acender a nova cor
            current_state = (system_state_t)notify_val;
            blink_on = true;
            ESP_LOGD(TAG, "Novo estado LED RGB: %d", current_state);
        } else {
            // Se não chegou nenhum novo estado, alterna o blink_on para a próxima piscada
            blink_on = !blink_on;
        }
    }
}