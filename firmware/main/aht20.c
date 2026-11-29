#include "sdkconfig.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "driver/i2c_master.h"

#include "aht20.h"
#include "types.h"

static const char *TAG = "aht20_task";

// Handle do AHT20 no barramento I2C
static i2c_master_dev_handle_t aht20_dev_handle = NULL;

// Inicializa o barramento I2C e calibra o AHT20
static esp_err_t aht20_init(void)
{
    //Configuração do barramento I2C
    i2c_master_bus_config_t bus_config = {
        .i2c_port = CONFIG_AHT20_I2C_PORT,
        .sda_io_num = CONFIG_AHT20_SDA_GPIO,
        .scl_io_num = CONFIG_AHT20_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus_handle;
    esp_err_t ret = i2c_new_master_bus(&bus_config, &bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao criar o barramento I2C: %s", esp_err_to_name(ret));
        return ret;
    }

    // Registro do AHT20 dentro do barramento criado
    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = CONFIG_AHT20_I2C_ADDRESS,
        .scl_speed_hz = CONFIG_AHT20_I2C_FREQ_HZ,
    };
    ret = i2c_master_bus_add_device(bus_handle, &dev_config, &aht20_dev_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar o AHT20 no barramento I2C: %s", esp_err_to_name(ret));
        return ret;
    }

    // Aguarda 40 ms antes de enviar comandos para estabilização
    vTaskDelay(pdMS_TO_TICKS(40));

    // Soft Reset do AHT20
    uint8_t reset_cmd = 0xBA;
    ret = i2c_master_transmit(aht20_dev_handle, &reset_cmd, 1, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Sensor não respondeu ao Soft Reset: %s", esp_err_to_name(ret));
        return ret;
    }

    // Aguarda 20 ms após o Soft Reset
    vTaskDelay(pdMS_TO_TICKS(20));
    
    // Lê o byte de status enviando 0x71
    // Se o bit 3 (0x08) for 0, o sensor ainda não carregou a calibração, então envia 0xE1 0x08 0x00 para calibrar
    uint8_t status = 0;
    uint8_t status_cmd = 0x71;
    ret = i2c_master_transmit_receive(aht20_dev_handle, &status_cmd, 1, &status, 1, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao ler o byte de status do AHT20: %s", esp_err_to_name(ret));
        return ret;
    }
    if (!(status & 0x08)) {
        uint8_t init_cmd[3] = {0xE1, 0x08, 0x00};
        ret = i2c_master_transmit(aht20_dev_handle, init_cmd, sizeof(init_cmd), pdMS_TO_TICKS(100));
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Aviso ao tentar calibrar AHT20: %s", esp_err_to_name(ret));
        }
    }

    // Aguarda 10 ms após a verificação do status
    vTaskDelay(pdMS_TO_TICKS(10));

    return ESP_OK;
}

// Dispara uma conversão no AHT20, lê os 6 bytes de resposta e os converte
static esp_err_t aht20_read(float *temperature, float *humidity)
{
    if (aht20_dev_handle == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    // Envia comando de trigger de medição (0xAC 0x33 0x00)
    uint8_t trigger_cmd[3] = {0xAC, 0x33, 0x00};
    esp_err_t ret = i2c_master_transmit(aht20_dev_handle, trigger_cmd, sizeof(trigger_cmd), pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        return ret;
    }

    // O sensor leva ~75 ms para medir a temperatura e a umidade
    vTaskDelay(pdMS_TO_TICKS(80));

    // Lê os 6 bytes retornados pelo sensor: [0] = Status | [1, 2 e 3(high)] = Umidade (20 bits) | [3(low), 4 e 5] = Temperatura (20 bits)
    uint8_t raw_bytes[6] = {0};
    ret = i2c_master_receive(aht20_dev_handle, raw_bytes, sizeof(raw_bytes), pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        return ret;
    }

    // Bit 7 (0x80) do byte de status em 1 significa que o sensor ainda está ocupado
    if (raw_bytes[0] & 0x80) {
        ESP_LOGW(TAG, "Sensor ocupado durante a tentativa de leitura");
        return ESP_ERR_INVALID_RESPONSE;
    }

    // Montagem dos 20 bits de umidade
    uint32_t raw_humidity = (((uint32_t)raw_bytes[1] << 16) | ((uint32_t)raw_bytes[2] << 8) | (uint32_t)raw_bytes[3]) >> 4;
    // Fórmula do datasheet: RH(%) = (S_RH / 2^20) * 100
    *humidity = ((float)raw_humidity * 100.0f) / 1048576.0f;

    //Montagem dos 20 bits de temperatura
    uint32_t raw_temp = (((uint32_t)(raw_bytes[3] & 0x0F) << 16) | ((uint32_t)raw_bytes[4] << 8) | (uint32_t)raw_bytes[5]);
    // Fórmula do datasheet: T(°C) = (S_T / 2^20) * 200 - 50
    *temperature = (((float)raw_temp * 200.0f) / 1048576.0f) - 50.0f;

    return ESP_OK;
}

// Task que lê periodicamente o AHT20 e envia os dados para a fila
void aht20_task(void *pvParameters)
{
    // Pega o handle da fila passado no xTaskCreate()
    QueueHandle_t temp_queue = (QueueHandle_t)pvParameters;
    if (temp_queue == NULL) {
        ESP_LOGE(TAG, "QueueHandle_t inválido!");
        vTaskDelete(NULL);
    }

    ESP_LOGI(TAG, "Iniciando barramento I2C (porta %d) e sensor AHT20...", CONFIG_AHT20_I2C_PORT);
    if (aht20_init() != ESP_OK) {
        ESP_LOGE(TAG, "Erro na inicialização do AHT20. Encerrando a task");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "AHT20 inicializado");

    // Guarda o tick inicial para usar com vTaskDelayUntil()
    TickType_t last_wake_time = xTaskGetTickCount();

    while (1) {
        sensor_reading_t reading = {
            .sensor_id = SENSOR_AHT20,
            .temperature = 0.0f,
            .humidity = 0.0f,
            .valid = false,
        };

        esp_err_t err = aht20_read(&reading.temperature, &reading.humidity);
        if (err == ESP_OK) {
            reading.valid = true;
        } else {
            ESP_LOGE(TAG, "Falha na leitura do AHT20: %s", esp_err_to_name(err));
        }

        // Envia a struct por cópia para a fila (Aguarda até 50 ms caso a fila esteja cheia)
        if (xQueueSend(temp_queue, &reading, pdMS_TO_TICKS(50)) != pdTRUE) {
            ESP_LOGW(TAG, "Fila de temperatura cheia, leitura descartada");
        }
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(CONFIG_AHT20_SAMPLE_RATE_MS));
    }
}