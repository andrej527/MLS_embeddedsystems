#include "dht_funktionen.h"
#include "dht.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"


#define DHT_PIN 1
int dht_sensor_activate(float *dht_temperature, float *dht_humidity) {
    // hier kommen die sachen für dht sensor
    dht_sensor_type_t sensor = DHT_TYPE_DHT11;
    float humidity = 0.0f;
    float temperature = 0.0f;

    // eventuell daten nur lesen wenn system active = true
    while(1) {
        dht_read_float_data(sensor, DHT_PIN, &humidity, &temperature);
        *dht_temperature = temperature;
        *dht_humidity = humidity;
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    return 1;
}