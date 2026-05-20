#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_adc/adc_oneshot.h"
#include "mic_funktionen.h"


#define MIC_ANALOG_PIN 2 // GPIO 2


adc_oneshot_unit_handle_t adc1_handle;

volatile bool paused = false;

void setup_adc() {
    // Create ADC unit
    adc_oneshot_unit_init_cfg_t unit_config = {
        .unit_id = ADC_UNIT_1,
    };
    adc_oneshot_new_unit(&unit_config, &adc1_handle);

    // Configure channels
    adc_oneshot_chan_cfg_t mic_channel_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel(adc1_handle, MIC_ANALOG_PIN, &mic_channel_cfg);

}

void setup_microphone() {
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << MIC_ANALOG_PIN,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE
    };
    gpio_config(&io_conf);
}


int read_microphone_amplitude(adc_oneshot_unit_handle_t handle, adc_channel_t channel) {
    int max_val = 0, min_val = 4095;
    const int SAMPLE_COUNT = 128;
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        int raw;
        adc_oneshot_read(handle, channel, &raw);
        if (raw > max_val) max_val = raw;
        if (raw < min_val) min_val = raw;
    }
    return max_val - min_val;
}

int mic_sensor_activate(int *mic_level) {
    setup_adc();         
    setup_microphone();
    while (1) {
        int amplitude = read_microphone_amplitude(adc1_handle, MIC_ANALOG_PIN);
        *mic_level = amplitude;
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
