#pragma once

void ldr_task(void *pvParameters);

// Retorna a última leitura bruta (0..4095) do ADC1 para envio na telemetria HTTP
int ldr_get_last_raw(void);
