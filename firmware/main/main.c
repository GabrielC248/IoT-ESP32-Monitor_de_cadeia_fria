#include <stdio.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "types.h"
#include "controller.h"
#include "aht10.h"
#include "aht20.h"
#include "ldr.h"
#include "mc38a.h"
#include "wifi.h"
#include "http-client.h"
#include "led_rgb.h"
#include "buzzer.h"

static const char *TAG = "app_main";

void app_main(void)
{
    // Inicializa NVS, netif, event loop e EventGroup do Wi-Fi antes de criar tasks de rede
    if (wifi_init() != ESP_OK) {
        ESP_LOGE(TAG, "Falha crítica na inicialização do Wi-Fi");
        return;
    }

    // Fila para os dados dos sensores de temperatura/umidade
    QueueHandle_t sensor_queue = xQueueCreate(10, sizeof(sensor_reading_t));
    if (sensor_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar sensor_queue");
        return;
    }

    // Fila para pacotes de telemetria enviados via HTTP POST
    QueueHandle_t http_queue = xQueueCreate(10, sizeof(http_posting_t));
    if (http_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar http_queue");
        return;
    }

    // Tasks dos atuadores
    TaskHandle_t led_rgb_handle = NULL;
    xTaskCreate(led_rgb_task, "led_rgb_task", 2048, NULL, 3, &led_rgb_handle);

    TaskHandle_t buzzer_handle = NULL;
    xTaskCreate(buzzer_task, "buzzer_task", 2048, NULL, 3, &buzzer_handle);

    // Task do controller
    static controller_parameters_t ctrl_parameters;
    ctrl_parameters.sensor_queue   = sensor_queue;
    ctrl_parameters.http_queue     = http_queue;
    ctrl_parameters.led_rgb_handle = led_rgb_handle;
    ctrl_parameters.buzzer_handle  = buzzer_handle;

    TaskHandle_t controller_handle = NULL;
    xTaskCreate(controller_task, "controller_task", 3584, (void *)&ctrl_parameters, 5, &controller_handle);

    // Tasks dos sensores
    xTaskCreate(aht10_task, "aht10_task", 3072, (void *)sensor_queue,      5, NULL);
    xTaskCreate(aht20_task, "aht20_task", 3072, (void *)sensor_queue,      5, NULL);
    xTaskCreate(ldr_task,   "ldr_task",   2560, (void *)controller_handle, 4, NULL);
    xTaskCreate(mc38a_task, "mc38a_task", 2560, (void *)controller_handle, 6, NULL);

    // Tasks de conectividade
    xTaskCreate(wifi_task, "wifi_task", 4096, NULL,               5, NULL);
    xTaskCreate(http_task, "http_task", 6144, (void *)http_queue, 4, NULL);
}
