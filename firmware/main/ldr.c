#include "sdkconfig.h"
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "esp_adc/adc_oneshot.h"

#include "ldr.h"
#include "types.h"

static const char *TAG = "ldr_task";

// Quantidade de amostras tiradas a cada ciclo de medição do ADC
#define ADC_SAMPLES 8

// Handles do ADC1 e do canal do LDR
static adc_oneshot_unit_handle_t adc1_handle = NULL;
static adc_channel_t ldr_channel;

// Inicializa a unidade ADC1 e configura o canal correspondente ao pino GPIO do LDR
static esp_err_t ldr_init(void)
{
    // Converte o número do GPIO escolhido para a unidade e o canal ADC correspondente
    adc_unit_t unit_id;
    esp_err_t ret = adc_oneshot_io_to_channel(CONFIG_LDR_GPIO, &unit_id, &ldr_channel);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GPIO %d não corresponde a um pino ADC válido: %s", CONFIG_LDR_GPIO, esp_err_to_name(ret));
        return ret;
    }
    if (unit_id != ADC_UNIT_1) {
        ESP_LOGE(TAG, "GPIO %d pertence ao ADC2, use um pino do ADC1", CONFIG_LDR_GPIO);
        return ESP_ERR_INVALID_ARG;
    }

    // Inicializa a instância da unidade ADC1 em modo normal
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ret = adc_oneshot_new_unit(&init_config, &adc1_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao inicializar o ADC1: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configura o canal do LDR com atenuação de 12 dB e resolução padrão (12 bits)
    adc_oneshot_chan_cfg_t chan_config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    ret = adc_oneshot_config_channel(adc1_handle, ldr_channel, &chan_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao configurar canal ADC1 %d: %s", ldr_channel, esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

// Retira amostras do valor lido pelo ADC e retorna a média em out_raw
static esp_err_t ldr_read(int *out_raw)
{
    int sum = 0;
    int sample = 0;

    for (int i = 0; i < ADC_SAMPLES; i++) {
        esp_err_t ret = adc_oneshot_read(adc1_handle, ldr_channel, &sample);
        if (ret != ESP_OK) {
            return ret;
        }
        sum += sample;
    }
    *out_raw = sum / ADC_SAMPLES;
    
    ESP_LOGD(TAG, "Leitura do LDR: %d", *out_raw);

    return ESP_OK;
}

// Task para monitorar o nível de luz e notificar a controller_task quando há transição
void ldr_task(void *pvParameters)
{
    // Recupera o TaskHandle_t da controller_task passado em xTaskCreate()
    TaskHandle_t controller_handle = (TaskHandle_t)pvParameters;
    if (controller_handle == NULL) {
        ESP_LOGE(TAG, "TaskHandle_t inválido");
        vTaskDelete(NULL);
    }

    // Inicializa o ADC1 e o canal do LDR
    ESP_LOGI(TAG, "Iniciando o LDR no GPIO %d...", CONFIG_LDR_GPIO);
    if (ldr_init() != ESP_OK) {
        ESP_LOGE(TAG, "Erro na inicialização do LDR");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "LDR inicializado no canal ADC1_%d!", ldr_channel);

    // Estado inicial indefinido (-1) garante que a primeira leitura sempre notifique o estado atual
    // -1 = desconhecido / 0 = escuro / 1 = claro
    int last_state = -1;
    TickType_t last_wake_time = xTaskGetTickCount();

    while (1) {
        int raw_value = 0;
        if (ldr_read(&raw_value) == ESP_OK) {
            int new_state = last_state;

            // Na primeira leitura (-1), decide diretamente pelo THRESHOLD
            // Para ir para CLARO (1), precisa passar de THRESHOLD + HYSTERESIS
            // Para voltar a ESCURO (0), precisa cair abaixo de THRESHOLD - HYSTERESIS
            const int hysteresis = (CONFIG_LDR_HYSTERESIS_RAW < CONFIG_LDR_THRESHOLD_RAW)
                                       ? CONFIG_LDR_HYSTERESIS_RAW
                                       : CONFIG_LDR_THRESHOLD_RAW;
            if (last_state == -1) {
                new_state = (raw_value >= CONFIG_LDR_THRESHOLD_RAW) ? 1 : 0;
            } else if (last_state == 0 && raw_value >= (CONFIG_LDR_THRESHOLD_RAW + hysteresis)) {
                new_state = 1;
            } else if (last_state == 1 && raw_value <= (CONFIG_LDR_THRESHOLD_RAW - hysteresis)) {
                new_state = 0;
            }

            // Se houver mudança de estado, notifica a controller_task com o bit correspondente (NOTIFY_LDR_LIGHT ou NOTIFY_LDR_DARK)
            if (new_state != last_state) {
                last_state = new_state;

                // Se new_state for 1, seta o bit NOTIFY_LDR_LIGHT, caso contrário, seta o bit NOTIFY_LDR_DARK
                uint32_t bit = (new_state == 1) ? NOTIFY_LDR_LIGHT : NOTIFY_LDR_DARK;

                ESP_LOGD(TAG, "Mudança no estado do LDR: raw = %d -> %s", raw_value, (new_state == 1) ? "CLARO" : "ESCURO");
                xTaskNotify(controller_handle, bit, eSetBits);
            }
        } else {
            ESP_LOGE(TAG, "Falha ao ler o ADC1");
        }

        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(CONFIG_LDR_SAMPLE_RATE_MS));
    }
}