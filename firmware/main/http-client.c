#include "http-client.h"

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_http_client.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "wifi.h"
#include "types.h"

static const char *TAGH = "HTTP-CLIENT";

static char resposta[256] = {0};
static int resposta_len = 0;
static esp_http_client_handle_t cliente = NULL;

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->data_len > 0) {
        int space_left = (int)sizeof(resposta) - 1 - resposta_len;
        if (space_left > 0) {
            int copy_len = (evt->data_len < space_left) ? evt->data_len : space_left;
            memcpy(resposta + resposta_len, evt->data, copy_len);
            resposta_len += copy_len;
            resposta[resposta_len] = '\0';
        }
    }
    return ESP_OK;
}

esp_err_t http_get_with_url(const char *url)
{
    if (cliente == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    resposta_len = 0;
    resposta[0] = '\0';

    esp_http_client_set_url(cliente, url);
    esp_http_client_set_method(cliente, HTTP_METHOD_GET);

    esp_err_t err = esp_http_client_perform(cliente);
    if (err == ESP_OK) {
        ESP_LOGI(TAGH, "HTTP GET Status = %d, content_length = %" PRId64, esp_http_client_get_status_code(cliente), esp_http_client_get_content_length(cliente));
        if (resposta_len > 0) {
            ESP_LOGD(TAGH, "Resposta GET: %s", resposta);
        }
        esp_http_client_close(cliente);
        return ESP_OK;
    }

    ESP_LOGE(TAGH, "Falha ao enviar GET: %s", esp_err_to_name(err));
    esp_http_client_close(cliente);
    return err;
}

esp_err_t http_post_with_url(const char *url, const char *dados)
{
    if (cliente == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    resposta_len = 0;
    resposta[0] = '\0';

    esp_http_client_set_url(cliente, url);
    esp_http_client_set_method(cliente, HTTP_METHOD_POST);
    esp_http_client_set_header(cliente, "Content-Type", "application/json");
    esp_http_client_set_header(cliente, "x-api-key", CONFIG_API_KEY);
    esp_http_client_set_post_field(cliente, dados, strlen(dados));

    ESP_LOGI(TAGH, "Enviando POST para %s\nPayload: %s", url, dados);

    esp_err_t err = esp_http_client_perform(cliente);
    if (err == ESP_OK) {
        ESP_LOGI(TAGH, "HTTP POST Status = %d, content_length = %" PRId64, esp_http_client_get_status_code(cliente), esp_http_client_get_content_length(cliente));
        if (resposta_len > 0) {
            ESP_LOGD(TAGH, "Resposta POST: %s", resposta);
        }
        esp_http_client_close(cliente);
        return ESP_OK;
    }

    ESP_LOGE(TAGH, "Falha ao enviar POST: %s", esp_err_to_name(err));
    esp_http_client_close(cliente);
    return err;
}

void http_task(void *pvParameters)
{
    QueueHandle_t http_queue = (QueueHandle_t)pvParameters;
    if (http_queue == NULL) {
        ESP_LOGE(TAGH, "http_queue inválida! Encerrando http_task.");
        vTaskDelete(NULL);
    }

    esp_http_client_config_t config = {
        .url = CONFIG_HTTP_SERVER_URL,
        .event_handler = http_event_handler,
        .disable_auto_redirect = true,
        .timeout_ms = CONFIG_HTTP_TIMEOUT,
    };

    cliente = esp_http_client_init(&config);
    if (cliente == NULL) {
        ESP_LOGE(TAGH, "Falha ao criar cliente HTTP! Encerrando http_task.");
        vTaskDelete(NULL);
    }

    http_posting_t reading;
    char payload[256];

    while (1) {
        // Bloqueia sem consumir CPU nem gerar spam de logs até chegar um pacote na fila
        if (xQueueReceive(http_queue, &reading, portMAX_DELAY) == pdTRUE) {
            if (wifi_wait_connection() == ESP_OK) {
                int payload_length = snprintf(
                    payload, sizeof(payload),
                    "{\"temp_interna\":%.2f,\"umidade_interna\":%.2f,"
                    "\"porta_aberta\":%s,\"luz_interna\":%.2f,"
                    "\"alarme_local\":%s}",
                    reading.temp_interna,
                    reading.umidade_interna,
                    reading.porta_aberta ? "true" : "false",
                    reading.luz_interna,
                    reading.alarme_local ? "true" : "false"
                );

                if (payload_length < 0 || payload_length >= (int)sizeof(payload)) {
                    ESP_LOGE(TAGH, "Leitura muito grande para o buffer do payload HTTP");
                } else {
                    http_post_with_url(CONFIG_HTTP_SERVER_URL, payload);
                }
            }
        }
    }
}
