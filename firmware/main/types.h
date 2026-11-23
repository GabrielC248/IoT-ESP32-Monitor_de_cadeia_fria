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