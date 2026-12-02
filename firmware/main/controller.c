#include "esp_log.h"

#include "freertos/FreeRTOS.h"

#include "controller.h"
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

void controller_task(void *pvParameters)
{

    //variável para dados a serem enviados ao post
    http_posting_t http_posting;
    http_posting.temp_interna=2;
    http_posting.temp_externa=13;
    http_posting.porta_aberta = false;
    http_posting.luz_interna = 750;
    http_posting.alarme_local = true;
    http_posting.umidade_externa = 24;
    http_posting.umidade_interna=23;
    
    // float umidade1, umidade2;

    QueueHandle_t sensors_queue = (QueueHandle_t)pvParameters;
    if (sensors_queue == NULL) {
        ESP_LOGE(TAG, "QueueHandle_t inválido!");
        vTaskDelete(NULL);
    }

    ESP_LOGI(TAG, "Controller task iniciada. Aguardando leituras e eventos...");
    sensor_reading_t reading;
    uint32_t notify_bits = 0;

    while (1) {
        // Aguarda até 50 ms por uma leitura na fila de temperatura e umidade
        if (xQueueReceive(sensors_queue, &reading, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (reading.valid) {
                ESP_LOGI(TAG, "[%s] Temp: %.2f C | Umidade: %.2f %%",
                         sensor_name(reading.sensor_id),
                         reading.temperature,
                         reading.humidity);
                
                //verifico o id do sensor para salvar navariável correta
                // if(reading.sendor_id == SENSOR_AHT10){
                //     http_posting.temp_interna=reading.temperature;
                //     umidade1 = reading.humidity;
                // }else{
                //     http_posting.temp_externa = reading.temperature;
                //     umidade2 = reading.humidity; 
                // };
            } else {
                ESP_LOGW(TAG, "[%s] Leitura inválida recebida",
                         sensor_name(reading.sensor_id));
            }

        }

        // Verifica se chegou alguma Task Notification
        // ULONG_MAX limpa todos os bits lidos ao sair, evitando processar o mesmo evento duas vezes
        if (xTaskNotifyWait(0x00, ULONG_MAX, &notify_bits, 0) == pdTRUE) {
            if (notify_bits & NOTIFY_LDR_LIGHT) {
                ESP_LOGW(TAG, "[LDR] Luz detectada! Possível tampa ABERTA!");
                
            }
            if (notify_bits & NOTIFY_LDR_DARK) {
                ESP_LOGI(TAG, "[LDR] Ambiente escuro! Tampa FECHADA!");
            }
            if (notify_bits & NOTIFY_MC38A_OPEN) {
                ESP_LOGW(TAG, "[MC-38A] Contato magnético ABERTO! Tampa ABERTA!");
            }
            if (notify_bits & NOTIFY_MC38A_CLOSED) {
                ESP_LOGI(TAG, "[MC-38A] Contato magnético FECHADO! Tampa FECHADA!");
            }
        }

        if (xQueueSend(http_queue, &http_posting, pdMS_TO_TICKS(50)) != pdTRUE) {
            ESP_LOGW(TAG, "dados não enviados para post");
        }
    }
}