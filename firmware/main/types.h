#pragma once

#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// Definições das flags das notificações enviadas pelos sensores para o controller
#define NOTIFY_LDR_LIGHT    (1U << 0) // LDR detectou luz (possível tampa aberta)
#define NOTIFY_LDR_DARK     (1U << 1) // LDR detectou escuro (tampa fechada)
#define NOTIFY_MC38A_OPEN   (1U << 2) // MC-38A detectou abertura (tampa aberta)
#define NOTIFY_MC38A_CLOSED (1U << 3) // MC-38A detectou fechamento (tampa fechada)

// Pacote de dados enviado pelos sensores de temperatura para o controller
typedef enum {
    SENSOR_AHT10 = 0,
    SENSOR_AHT20 = 1,
} sensor_id_t;

typedef struct {
    sensor_id_t sensor_id;
    float temperature;
    float humidity;
    bool valid;
} sensor_reading_t;

// Pacote de dados enviado pelo controller para a http_task
typedef struct {
    float temp_interna;
    float umidade_interna;
    bool porta_aberta;
    float luz_interna;
    bool alarme_local;
} http_posting_t;

// Estados globais do sistema
typedef enum {
    SYS_STATE_OFF                  = 0, // Sistema desligado ou em idle
    SYS_STATE_NORMAL               = 1, // Temperatura OK e tampa fechada (Verde fixo)
    SYS_STATE_LID_OPEN             = 2, // Tampa aberta (Amarelo piscando)
    SYS_STATE_CRITICAL_TEMPERATURE = 3, // Temperatura fora da faixa (Vermelho piscando)
    SYS_STATE_SENSOR_ERROR         = 4, // Falha em ambos os sensores de temperatura (Magenta piscando)
} system_state_t;

// Conjunto de Handles que a controller_task precisa
typedef struct {
    QueueHandle_t sensor_queue;
    QueueHandle_t http_queue;
    TaskHandle_t led_rgb_handle;
    TaskHandle_t buzzer_handle;
} controller_parameters_t;
