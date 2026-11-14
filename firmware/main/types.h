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