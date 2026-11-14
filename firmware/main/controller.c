#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "controller.h"
#include "types.h"

static const char *TAG = "controller_task";

// Função para retornar o nome do sensor com base no sensor_id_t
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

// Por enquanto só recebe as leituras dos sensores da fila e as imprime no log
void controller_task(void *pvParameters)
{
    // Pega o handle da fila passado no xTaskCreate()
    QueueHandle_t sensors_queue = (QueueHandle_t)pvParameters;
    if (sensors_queue == NULL) {
        ESP_LOGE(TAG, "QueueHandle_t inválido!");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "Controller task iniciada. Aguardando leituras...");

    // Loop infinito para receber leituras da fila (coloca a task em estado Blocked sem gastar a CPU até que algum sensor escreva)
    sensor_reading_t reading;
    while (1) {
        if (xQueueReceive(sensors_queue, &reading, portMAX_DELAY) == pdTRUE) {
            if (reading.valid) {
                ESP_LOGI(TAG, "[%s] Temp: %.2f C | Umidade: %.2f %%",
                         sensor_name(reading.sensor_id),
                         reading.temperature,
                         reading.humidity);
            } else {
                ESP_LOGW(TAG, "[%s] Leitura inválida recebida",
                         sensor_name(reading.sensor_id));
            }
        }
    }
}