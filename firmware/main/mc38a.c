#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_attr.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#include "mc38a.h"
#include "types.h"

static const char *TAG = "mc38a_task";

// Armazena o handle da mc38a_task para que a ISR saiba qual task acordar
static TaskHandle_t mc38a_task_handle = NULL;

// Função chamada pela interrupção do MC-38A
static void IRAM_ATTR mc38a_isr_handler(void *arg)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    gpio_intr_disable(CONFIG_MC38A_GPIO);
    if (mc38a_task_handle != NULL) {
        vTaskNotifyGiveFromISR(mc38a_task_handle, &xHigherPriorityTaskWoken);
    }
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

static esp_err_t mc38a_init(void)
{
    // Configura o GPIO do MC-38A como entrada digital com pull-up interno e interrupção em qualquer borda
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << CONFIG_MC38A_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao configurar GPIO %d: %s", CONFIG_MC38A_GPIO, esp_err_to_name(ret));
        return ret;
    }

    // Instala o serviço de interrupções por pino
    ret = gpio_install_isr_service(0);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Falha ao instalar serviço de ISR GPIO: %s", esp_err_to_name(ret));
        return ret;
    }

    // Associa a função mc38a_isr_handler ao GPIO do MC-38A
    ret = gpio_isr_handler_add(CONFIG_MC38A_GPIO, mc38a_isr_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Falha ao registrar handler ISR no GPIO %d: %s", CONFIG_MC38A_GPIO, esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

void mc38a_task(void *pvParameters)
{
    TaskHandle_t controller_handle = (TaskHandle_t)pvParameters;
    if (controller_handle == NULL) {
        ESP_LOGE(TAG, "TaskHandle_t inválido");
        vTaskDelete(NULL);
    }

    // Guarda o handle da task atual antes de habilitar a interrupção
    mc38a_task_handle = xTaskGetCurrentTaskHandle();

    ESP_LOGI(TAG, "Iniciando MC-38A no GPIO %d...", CONFIG_MC38A_GPIO);
    if (mc38a_init() != ESP_OK) {
        ESP_LOGE(TAG, "Erro na inicialização do MC-38A");
        vTaskDelete(NULL);
    }
    ESP_LOGI(TAG, "MC-38A inicializado com sucesso");

    // Estado inicial -1 garante que no boot a task informe imediatamente o estado atual da tampa
    int last_open = -1; // -1 = desconhecido / 0 = fechada / 1 = aberta

    while (1) {
        int level = gpio_get_level(CONFIG_MC38A_GPIO);
        int is_open = (level == 1) ? 1 : 0;
        if (is_open != last_open) {
            last_open = is_open;
            uint32_t bit = is_open ? NOTIFY_MC38A_OPEN : NOTIFY_MC38A_CLOSED;
            ESP_LOGD(TAG, "Estado MC-38A: level=%d -> %s", level, is_open ? "ABERTA" : "FECHADA");
            xTaskNotify(controller_handle, bit, eSetBits);
        }

        // Dorme até a ISR acordar a task
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Aguarda o tempo de debounce definido
        vTaskDelay(pdMS_TO_TICKS(CONFIG_MC38A_DEBOUNCE_MS));

        // Reabilita a interrupção
        gpio_intr_enable(CONFIG_MC38A_GPIO);
    }
}