#include <stdio.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "types.h"
#include "controller.h"
#include "aht10.h"
#include "aht20.h"

static const char *TAG = "app_main";

void app_main(void)
{
    // Cria a fila com capacidade para até 10 leituras simultâneas do tipo sensor_reading_t
    QueueHandle_t sensor_queue = xQueueCreate(10, sizeof(sensor_reading_t));
    if (sensor_queue == NULL) {
        ESP_LOGE(TAG, "Falha ao criar sensor_queue");
        return;
    }

    // xTaskCreate(função, nome_debug, stack_em_bytes, parâmetro, prioridade, handle_opcional)
    xTaskCreate(controller_task, "controller_task", 3072, (void *)sensor_queue, 5, NULL);
    xTaskCreate(aht10_task     , "aht10_task"     , 3072, (void *)sensor_queue, 5, NULL);
    xTaskCreate(aht20_task     , "aht20_task"     , 3072, (void *)sensor_queue, 5, NULL);
}