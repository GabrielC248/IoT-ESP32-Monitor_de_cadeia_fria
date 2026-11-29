#pragma once

#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// Definições das flags das notificações enviadas pelos sensores para o controller
#define NOTIFY_LDR_LIGHT    (1U << 0) // LDR detectou luz (possível tampa aberta)
#define NOTIFY_LDR_DARK     (1U << 1) // LDR detectou escuro (tampa fechada)
#define NOTIFY_MC38A_OPEN   (1U << 2) // MC-38A detectou abertura (tampa aberta)
#define NOTIFY_MC38A_CLOSED (1U << 3) // MC-38A detectou fechamento (tampa fechada)

// Struct do pacote de dados enviado pelos sensores para o controller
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

// Estados do sistema
typedef enum {
    SYS_STATE_OFF                  = 0, // Sistema desligado ou em idle
    SYS_STATE_NORMAL               = 1, // Temperatura OK e tampa fechada (Verde fixo)
    SYS_STATE_LID_OPEN             = 2, // Tampa aberta (Amarelo piscando)
    SYS_STATE_CRITICAL_TEMPERATURE = 3, // Temperatura fora da faixa (Vermelho piscando)
    SYS_STATE_SENSOR_ERROR         = 4, // Falha em ambos os sensores de temperatura (Magenta piscando)
} system_state_t;

// Conjunto de Handles que o controller_task precisa
typedef struct {
    QueueHandle_t sensor_queue;
    TaskHandle_t led_rgb_handle;
} controller_parameters_t;