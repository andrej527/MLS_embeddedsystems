#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_err.h"

#define BUZZER_PIN GPIO_NUM_0
#define BUZZER_CHANNEL LEDC_CHANNEL_1
#define BUZZER_TIMER LEDC_TIMER_1
#define BUZZER_FREQ 2000        // 2 kHz
#define BUZZER_RESOLUTION LEDC_TIMER_8_BIT

static void buzzer_init(void)
{
    // Configure LEDC timer
    ledc_timer_config_t ledc_timer_buzzer = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .timer_num        = BUZZER_TIMER,
        .duty_resolution  = BUZZER_RESOLUTION,
        .freq_hz          = BUZZER_FREQ,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer_buzzer);

    // Configure LEDC channel
    ledc_channel_config_t ledc_channel_buzzer = {
        .speed_mode     = LEDC_LOW_SPEED_MODE,
        .channel        = BUZZER_CHANNEL,
        .timer_sel      = BUZZER_TIMER,
        .intr_type      = LEDC_INTR_DISABLE,
        .gpio_num       = BUZZER_PIN,
        .duty           = 0,
        .hpoint         = 0
    };
    ledc_channel_config(&ledc_channel_buzzer);
}

static void buzzer_on(void)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0); // 128: 50% duty, 255: max
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

static void buzzer_off(void)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, BUZZER_CHANNEL);
}

void buzzer_sensor_activate(volatile bool *system_alarm)
{
    buzzer_init();
    while (*system_alarm) { 
            buzzer_on();
            vTaskDelay(pdMS_TO_TICKS(1000));

            buzzer_off();
            vTaskDelay(pdMS_TO_TICKS(1000));
    
    }
}
