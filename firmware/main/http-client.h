#pragma once

#include "esp_err.h"

esp_err_t http_get_with_url(const char *url);
esp_err_t http_post_with_url(const char *url, const char *dados);
void http_task(void *pvParameters);
