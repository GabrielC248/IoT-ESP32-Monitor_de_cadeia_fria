#pragma once

#include "esp_err.h"

#define WIFI_TENTATIVA_MAX 10

esp_err_t wifi_init(void);
esp_err_t wifi_disconnect(void);
esp_err_t wifi_shutdown(void);
esp_err_t wifi_wait_connection(void);
void wifi_task(void *pvParameters);
