#include <stdio.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "types.h"
#include "controller.h"
#include "aht10.h"
#include "aht20.h"
#include "ldr.h"
#include "mc38a.h"
#include "wifi.h"
#include "http-client.h"
#include "led_rgb.h"

static const char *TAG = "app_main";
QueueHandle_t http_queue;

void app_main(void)
{
    // Fila para os dados dos sensores
    QueueHandle_t sensor_queue = xQueueCreate(10, sizeof(sensor_reading_t));
    if (sensor_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar sensor_queue");
        return;
    }

    //fila para dados do post
    http_queue = xQueueCreate(10, sizeof(http_posting_t));
    if (http_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar sensor_queue");
        return;
    }



    // TaskHandle_t controller_handle = NULL;
    // xTaskCreate(controller_task, "controller_task", 3072, (void *)sensor_queue, 5, &controller_handle);
    // Tasks dos atuadores
    TaskHandle_t led_rgb_handle = NULL;
    xTaskCreate(led_rgb_task, "led_rgb_task", 2048, NULL, 3, &led_rgb_handle);

    // Task do controller
    static controller_parameters_t ctrl_parameters;
    ctrl_parameters.sensor_queue = sensor_queue;
    ctrl_parameters.led_rgb_handle = led_rgb_handle;

    TaskHandle_t controller_handle = NULL;
    xTaskCreate(controller_task, "controller_task", 3072, (void *)&ctrl_parameters, 5, &controller_handle);


    // Tasks dos sensores
    xTaskCreate(aht10_task, "aht10_task", 3072, (void *)sensor_queue     , 5, NULL);
    xTaskCreate(aht20_task, "aht20_task", 3072, (void *)sensor_queue     , 5, NULL);
    xTaskCreate(ldr_task  , "ldr_task"  , 2560, (void *)controller_handle, 4, NULL);
    xTaskCreate(mc38a_task, "mc38a_task", 2560, (void *)controller_handle, 6, NULL);
    xTaskCreate(wifi_task, "wifi_task", 4056, NULL, 5, NULL);
    xTaskCreate(http_task, "http_task", 2560, NULL, 5, NULL);
}