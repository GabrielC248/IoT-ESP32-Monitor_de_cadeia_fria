#include "http-client.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "wifi.h"
#include "types.h"

//incluir sdkconfig para a chave da api


char resposta[256] = {0};

esp_http_client_config_t config = {
    .query = "esp",
    .url = CONFIG_HTTP_SERVER_URL,
    .user_data = resposta,
    .disable_auto_redirect = true,
    .timeout_ms = 15000,
};

esp_http_client_handle_t cliente;

const char *TAGH = "HTTP-CLIENT";

esp_err_t http_get_with_url(char *url){
    
    // inciar na task
    // cliente = esp_http_client_init(&config);

    esp_http_client_set_url(cliente, url);

    esp_http_client_set_method(cliente, HTTP_METHOD_GET);

    esp_err_t err = esp_http_client_perform(cliente);

    if(err == ESP_OK){
        ESP_LOGI(TAGH, "HTTP GET Status = %d, content_length = %"PRId64,
                esp_http_client_get_status_code(cliente),
                esp_http_client_get_content_length(cliente));
    }else{
        ESP_LOGE(TAGH, "Falha ao enviar get: %s", esp_err_to_name(err));
        return ESP_FAIL;
    }

    ESP_LOG_BUFFER_HEX(TAGH, resposta, strlen(resposta));

    return ESP_OK;

};

esp_err_t http_post_with_url(char *url, char *dados){
    // const char *post_data = "{\"field1\":\"value1\"}";
    esp_http_client_set_url(cliente, url);
    esp_http_client_set_method(cliente, HTTP_METHOD_POST);
    esp_http_client_set_header(cliente, "Content-Type", "application/json");
    esp_http_client_set_header(cliente, "x-api-key", CONFIG_API_KEY); //substituir por variável do menu
    esp_http_client_set_post_field(cliente, dados, strlen(dados));
    ESP_LOGI(TAGH, "Dados a serem envidados: /n %s", dados);
    esp_err_t err = esp_http_client_perform(cliente);

    if(err == ESP_OK){
        ESP_LOGI(TAGH, "HTTP GET Status = %d, content_length = %"PRId64,
                esp_http_client_get_status_code(cliente),
                esp_http_client_get_content_length(cliente));
    }else{
        ESP_LOGE(TAGH, "Falha ao enviar post: %s", esp_err_to_name(err));
        return ESP_FAIL;
    };

    ESP_LOG_BUFFER_HEX(TAGH, resposta, strlen(resposta));

    // esp_http_client_set_post_field(cliente, NULL, 0);
    esp_http_client_close(cliente);

    return ESP_OK;
};

void http_task(void *pvParameters){

    http_posting_t reading;

    cliente = esp_http_client_init(&config);

    if(cliente==NULL){
        ESP_LOGE(TAGH, "Falha ao criar cliente! Desativando a task");
        vTaskDelete(NULL);
        return;
    }


    while(true){
    
        if (wifi_wait_connection()==ESP_OK) {

            if (xQueueReceive(http_queue, &reading, pdMS_TO_TICKS(50)) == pdTRUE) {
                
                // char payload[256];
                //     int payload_length;

                    ESP_LOGI(TAGH,
                             "Leitura recebida: T interna=%.2f, T externa=%.2f, umidade externa=%.2f",
                             reading.temp_interna,
                             reading.temp_externa,
                             reading.umidade_externa);
                    //formatar json

                    char payload[256];
                    int payload_length;

                    // if (reading.luz_interna == 0) {
                    //     ESP_LOGE(TAGH, "Leitura sem valor para luz_interna");
                    // } else {
                        payload_length = snprintf(
                            payload, sizeof(payload),
                            "{\"temp_interna\":%.2f,\"temp_externa\":%.2f,"
                            "\"umidade_interna\":%.2f,\"umidade_externa\":%.2f,"
                            "\"porta_aberta\":%s,\"luz_interna\":\"%d\","
                            "\"alarme_local\":%s}",
                            reading.temp_interna,
                            reading.temp_externa,
                            reading.umidade_interna,
                            reading.umidade_externa,
                            reading.porta_aberta ? "true" : "false",
                            reading.luz_interna,
                            reading.alarme_local ? "true" : "false"
                        );

                        if (payload_length < 0 || payload_length >= sizeof(payload)) {
                            ESP_LOGE(TAGH, "Leitura muito grande para o payload HTTP");
                        } else {
                            ESP_LOGI(TAGH, "URL configurada: %s", CONFIG_HTTP_SERVER_URL);
                            http_post_with_url(CONFIG_HTTP_SERVER_URL, payload);
                        }
                    // }

                             // http_post_with_url(CONFIG_HTTP_SERVER_URL, reading);
            }else{
                ESP_LOGI(TAGH, "Sem dados na fila");
            };
            // ESP_LOGI(TAGH, "enviando post");
        };

        //verifica com frequência se tem post para pegar os eventos
        vTaskDelay(pdMS_TO_TICKS(100));
    };
    

};
