#include "wifi.h"

#include <stdio.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

static const char *TAGW = "WIFI";

#define WIFI_CONNECTED_BIT    BIT0
#define WIFI_FAIL_BIT         BIT1
#define WIFI_DISCONNECTED_BIT BIT2
#define WIFI_NUM_SSIDS        3

static esp_netif_t *netif_instance = NULL;
static esp_event_handler_instance_t c_ip_event_handler = NULL;
static esp_event_handler_instance_t c_wifi_event_handler = NULL;
static EventGroupHandle_t c_wifi_event_group = NULL;

static const char *SSID_SALVAS[WIFI_NUM_SSIDS]   = { CONFIG_WIFI_SSID1, CONFIG_WIFI_SSID2, CONFIG_WIFI_SSID3 };
static const char *SENHAS_SALVAS[WIFI_NUM_SSIDS] = { CONFIG_WIFI_PASSWORD1, CONFIG_WIFI_PASSWORD2, CONFIG_WIFI_PASSWORD3 };

static int tentativas_con = 0;
static int ssid_atual = 0;

static esp_err_t wifi_led_init(void)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << CONFIG_WIFI_LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAGW, "Falha ao configurar GPIO %d do LED Wi-Fi: %s",
                 CONFIG_WIFI_LED_GPIO, esp_err_to_name(ret));
        return ret;
    }
    gpio_set_level(CONFIG_WIFI_LED_GPIO, 0);
    return ESP_OK;
}

static inline void wifi_led_set(int level)
{
    gpio_set_level(CONFIG_WIFI_LED_GPIO, level ? 1 : 0);
}

// Retorna o próximo índice >= start_idx que possua SSID não vazio
static int find_next_valid_ssid(int start_idx)
{
    for (int i = start_idx; i < WIFI_NUM_SSIDS; i++) {
        if (SSID_SALVAS[i] != NULL && strlen(SSID_SALVAS[i]) > 0) {
            return i;
        }
    }
    return -1;
}

static esp_err_t wifi_apply_credentials(int idx)
{
    const char *ssid = SSID_SALVAS[idx];
    const char *pass = SENHAS_SALVAS[idx];

    if (strlen(ssid) == 0 || strlen(ssid) > 32 || strlen(pass) > 64) {
        ESP_LOGE(TAGW, "Credenciais inválidas no índice %d", idx);
        return ESP_ERR_INVALID_ARG;
    }

    wifi_config_t conf = {0};
    snprintf((char *)conf.sta.ssid, sizeof(conf.sta.ssid), "%s", ssid);
    snprintf((char *)conf.sta.password, sizeof(conf.sta.password), "%s", pass);
    conf.sta.threshold.authmode = (strlen(pass) > 0) ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;

    esp_err_t ret = esp_wifi_set_config(WIFI_IF_STA, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAGW, "Falha ao aplicar config Wi-Fi (%s): %s", ssid, esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAGW, "Configuração Wi-Fi aplicada para SSID: %s", ssid);
    return ESP_OK;
}

static void c_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(c_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
        xEventGroupSetBits(c_wifi_event_group, WIFI_DISCONNECTED_BIT);

        if (tentativas_con < WIFI_TENTATIVA_MAX) {
            tentativas_con++;
            ESP_LOGW(TAGW, "Reconectando em '%s' (%d/%d)...",
                     SSID_SALVAS[ssid_atual], tentativas_con, WIFI_TENTATIVA_MAX);
            esp_wifi_connect();
        } else {
            int next_idx = find_next_valid_ssid(ssid_atual + 1);
            if (next_idx >= 0) {
                ssid_atual = next_idx;
                tentativas_con = 0;
                ESP_LOGW(TAGW, "Trocando para rede reserva: '%s'", SSID_SALVAS[ssid_atual]);
                if (wifi_apply_credentials(ssid_atual) == ESP_OK) {
                    esp_wifi_connect();
                } else {
                    xEventGroupSetBits(c_wifi_event_group, WIFI_FAIL_BIT);
                }
            } else {
                ESP_LOGE(TAGW, "Falha ao conectar em todas as redes configuradas.");
                xEventGroupSetBits(c_wifi_event_group, WIFI_FAIL_BIT);
            }
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAGW, "Conectado em '%s' | IP: " IPSTR,
                 SSID_SALVAS[ssid_atual], IP2STR(&event->ip_info.ip));
        tentativas_con = 0;
        xEventGroupClearBits(c_wifi_event_group, WIFI_DISCONNECTED_BIT | WIFI_FAIL_BIT);
        xEventGroupSetBits(c_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

esp_err_t wifi_init(void)
{
    wifi_led_init();

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAGW, "Falha ao inicializar NVS: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_ERROR_CHECK(esp_netif_init());

    ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAGW, "Falha ao criar event loop: %s", esp_err_to_name(ret));
        return ret;
    }

    netif_instance = esp_netif_create_default_wifi_sta();

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    c_wifi_event_group = xEventGroupCreate();
    if (c_wifi_event_group == NULL) {
        ESP_LOGE(TAGW, "Falha ao criar c_wifi_event_group");
        return ESP_FAIL;
    }

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &c_event_handler,
                                                        NULL,
                                                        &c_wifi_event_handler));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &c_event_handler,
                                                        NULL,
                                                        &c_ip_event_handler));

    ESP_LOGI(TAGW, "Driver Wi-Fi inicializado com sucesso (LED status no GPIO %d)", CONFIG_WIFI_LED_GPIO);
    return ESP_OK;
}

void wifi_task(void *pvParameters)
{
    (void)pvParameters;

    int first_idx = find_next_valid_ssid(0);
    if (first_idx < 0) {
        ESP_LOGE(TAGW, "Nenhum SSID configurado no menuconfig! Encerrando wifi_task.");
        wifi_led_set(0);
        vTaskDelete(NULL);
    }

    ssid_atual = first_idx;
    tentativas_con = 0;

    if (wifi_apply_credentials(ssid_atual) != ESP_OK) {
        wifi_led_set(0);
        vTaskDelete(NULL);
    }

    ESP_ERROR_CHECK(esp_wifi_start());

    // Gerencia o LED azul de status diretamente na wifi_task (0 tasks extras):
    // - Conectado: aceso fixo (0% CPU aguardando evento de desconexão)
    // - Conectando/reconectando: piscando rápido (250 ms)
    // - Todas as redes falharam: apagado durante pausa de 30s antes de tentar novamente
    int led_blink = 0;

    while (1) {
        EventBits_t bits = xEventGroupGetBits(c_wifi_event_group);

        if (bits & WIFI_CONNECTED_BIT) {
            wifi_led_set(1);
            xEventGroupWaitBits(c_wifi_event_group,
                                WIFI_DISCONNECTED_BIT | WIFI_FAIL_BIT,
                                pdFALSE,
                                pdFALSE,
                                portMAX_DELAY);
        } else if (bits & WIFI_FAIL_BIT) {
            wifi_led_set(0);
            xEventGroupClearBits(c_wifi_event_group, WIFI_FAIL_BIT);

            ESP_LOGW(TAGW, "Aguardando 30s antes de tentar reconectar a partir do primeiro SSID...");
            vTaskDelay(pdMS_TO_TICKS(30000));

            ssid_atual = first_idx;
            tentativas_con = 0;
            if (wifi_apply_credentials(ssid_atual) == ESP_OK) {
                esp_wifi_connect();
            }
        } else {
            // Conectando ou reconectando: alterna o LED a cada 250 ms e acorda imediatamente ao conectar
            led_blink = !led_blink;
            wifi_led_set(led_blink);
            xEventGroupWaitBits(c_wifi_event_group,
                                WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                pdFALSE,
                                pdFALSE,
                                pdMS_TO_TICKS(250));
        }
    }
}

esp_err_t wifi_disconnect(void)
{
    return esp_wifi_disconnect();
}

esp_err_t wifi_shutdown(void)
{
    wifi_led_set(0);

    if (esp_wifi_stop() != ESP_OK) {
        ESP_LOGW(TAGW, "Wi-Fi não estava em execução");
        return ESP_OK;
    }

    if (c_ip_event_handler != NULL) {
        esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, c_ip_event_handler);
        c_ip_event_handler = NULL;
    }
    if (c_wifi_event_handler != NULL) {
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, c_wifi_event_handler);
        c_wifi_event_handler = NULL;
    }

    esp_wifi_deinit();
    if (netif_instance != NULL) {
        esp_wifi_clear_default_wifi_driver_and_handlers(netif_instance);
        esp_netif_destroy(netif_instance);
        netif_instance = NULL;
    }

    return ESP_OK;
}

esp_err_t wifi_wait_connection(void)
{
    if (c_wifi_event_group == NULL) {
        ESP_LOGE(TAGW, "Event Group ainda não foi criado!");
        return ESP_ERR_INVALID_STATE;
    }

    EventBits_t bits = xEventGroupWaitBits(c_wifi_event_group,
                                           WIFI_CONNECTED_BIT,
                                           pdFALSE,
                                           pdFALSE,
                                           portMAX_DELAY);
    return (bits & WIFI_CONNECTED_BIT) ? ESP_OK : ESP_FAIL;
}
