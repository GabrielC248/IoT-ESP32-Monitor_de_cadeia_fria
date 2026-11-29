#include "sdkconfig.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "types.h"
#include "controller.h"
#include "aht10.h"
#include "aht20.h"
#include "ldr.h"
#include "mc38a.h"
#include "led_rgb.h"

static const char *TAG = "app_main";

void app_main(void)
{
    if (CONFIG_MIN_TEMP > CONFIG_MAX_TEMP) {
        ESP_LOGE(TAG, "Faixa de temperatura inválida: MIN_TEMP=%d > MAX_TEMP=%d", CONFIG_MIN_TEMP, CONFIG_MAX_TEMP);
        return;
    }

    const int config_gpios[] = {
        CONFIG_AHT10_SDA_GPIO, CONFIG_AHT10_SCL_GPIO,
        CONFIG_AHT20_SDA_GPIO, CONFIG_AHT20_SCL_GPIO,
        CONFIG_LDR_GPIO, CONFIG_MC38A_GPIO,
        CONFIG_LED_RGB_R_GPIO, CONFIG_LED_RGB_G_GPIO, CONFIG_LED_RGB_B_GPIO,
    };
    const int gpio_count = (int)(sizeof(config_gpios) / sizeof(config_gpios[0]));
    for (int i = 0; i < gpio_count; i++) {
        for (int j = i + 1; j < gpio_count; j++) {
            if (config_gpios[i] == config_gpios[j]) {
                ESP_LOGE(TAG, "Conflito de GPIO: pino %d configurado para múltiplos periféricos", config_gpios[i]);
                return;
            }
        }
    }

    // Fila para os dados dos sensores
    QueueHandle_t sensor_queue = xQueueCreate(10, sizeof(sensor_reading_t));
    if (sensor_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar sensor_queue");
        return;
    }

    // Tasks dos atuadores
    TaskHandle_t led_rgb_handle = NULL;
    if (xTaskCreate(led_rgb_task, "led_rgb_task", 2048, NULL, 3, &led_rgb_handle) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar led_rgb_task");
        return;
    }

    // Task do controller
    static controller_parameters_t ctrl_parameters;
    ctrl_parameters.sensor_queue = sensor_queue;
    ctrl_parameters.led_rgb_handle = led_rgb_handle;

    TaskHandle_t controller_handle = NULL;
    if (xTaskCreate(controller_task, "controller_task", 3072, (void *)&ctrl_parameters, 5, &controller_handle) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar controller_task");
        return;
    }

    // Tasks dos sensores
    if (xTaskCreate(aht10_task, "aht10_task", 3072, (void *)sensor_queue, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar aht10_task");
    }
    if (xTaskCreate(aht20_task, "aht20_task", 3072, (void *)sensor_queue, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar aht20_task");
    }
    if (xTaskCreate(ldr_task, "ldr_task", 2560, (void *)controller_handle, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar ldr_task");
    }
    if (xTaskCreate(mc38a_task, "mc38a_task", 2560, (void *)controller_handle, 6, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Falha ao criar mc38a_task");
    }
}