#include <stdio.h>
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "APP_MAIN";

void app_main(void)
{
    // Teste Kconfig
    ESP_LOGI(TAG, "AHT10 Address: %#x", CONFIG_AHT10_I2C_ADDRESS);
    ESP_LOGI(TAG, "AHT10 SDA: %d", CONFIG_AHT10_SDA_GPIO);
    ESP_LOGI(TAG, "AHT10 SCL: %d", CONFIG_AHT10_SCL_GPIO);
    ESP_LOGI(TAG, "AHT10 I2C Frequency: %d Hz", CONFIG_AHT10_I2C_FREQ_HZ);
}