//FreeRTOS include
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

//ESP includes
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_check.h"

//Vorprogrammierte includes
#include "driver/ledc.h"
#include "led_strip.h"

//Statechart includes
#include "base/sc_types.h"
#include "base/sc_timer_service.h"
#include "src-gen/Statechart_MLS_required.h"
#include "src-gen/Statechart_MLS.h"
#include "src-gen/Statechart_MLS_tracer.h"
#include "util/yet_logger.h"
#include "util/yet_udp_stream.h"

//eigene includes
#include "gloable_variable.hpp"
#include "display_funktionen.hpp"

#define WIFI_CHANNEL 1
#define AP_SSID "ESP_MLS" 
#define AP_PW   "create123"

#define SCT_IP   "192.168.4.2"
#define SCT_PORT 4444

// Pins
#define TRIG_PIN_1 GPIO_NUM_15
#define ECHO_PIN_1 GPIO_NUM_23
#define TRIG_PIN_2 GPIO_NUM_9
#define ECHO_PIN_2 GPIO_NUM_6
#define TRIG_PIN_3 GPIO_NUM_5
#define ECHO_PIN_3 GPIO_NUM_4
#define SERVO_PIN GPIO_NUM_16

// Timeout für Messung (35ms)
#define TIMEOUT_US 35000

//Funktionskonstanten
#define FUNCTION_FAILED -1;
// Ultraschall Konstanten
#define MAX_DISTANCE INT_MAX 
#define MIN_DISTANCE 2.0 
#define TIME_BETWEEN_MEASSURE 60 
#define DISTANCE_THRESHOLD 40

// PWM-Konfiguration Servo
#define LEDC_TIMER          LEDC_TIMER_0
#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL        LEDC_CHANNEL_0
#define LEDC_DUTY_RES       LEDC_TIMER_14_BIT
#define LEDC_FREQUENCY      50
#define SERVO_PERIOD_US (1000000 / LEDC_FREQUNECY)

// Servo-Parameter
#define SERVO_MIN_PULSEWIDTH_US 500
#define SERVO_MAX_PULSEWIDTH_US 2500
#define SERVO_MAX_DEGREE 180
#define SERVO_MIDDLE_DEGREE (SERVO_MAX_DEGREE/2) 

// Display Konstanten
#define SYS_OFF_PLACE_CARD 0
#define CARD_READ 1
#define CARD_APPROVED 2
#define CARD_NOT_APPROVED_ALARM 3
#define SYSTEM_COUNTDOWN 4
#define CARD_APPR_SYS_OFF 5
#define CARD_NOT_APPR_SYS_ON 6
#define SYS_ACTIVE 7

// Globale Variablen 
volatile bool system_active = false; //sensors_active in itemis
volatile bool system_alarm = false;

volatile int angle = SERVO_MIDDLE_DEGREE;

bool middle_tracking = false;
bool left_tracking = false;
bool right_tracking = false;

int distance_of_object = 0;

float dht_temperature = 0.0f;
float dht_humidity = 0.0f;
int mic_sound_level = 0;



/* ---------- Timer für Statechart ---------- */
#define MAX_TIMERS 3
static sc_timer_t timers[MAX_TIMERS];
static sc_timer_service_t timer_service;

void statechart_MLS_set_timer(Statechart_MLS* handle, const sc_eventid evid, const sc_integer time_ms, const sc_boolean periodic){
    sc_timer_set(&timer_service, (void*) handle, evid, time_ms, periodic);
}
void statechart_MLS_unset_timer(Statechart_MLS* handle, const sc_eventid evid) {
    sc_timer_unset(&timer_service, evid);
}

/* ---------- Zeitquelle für YET ---------- */
static uint64_t t0_ms = 0;
static inline uint64_t now_ms(void) { return (uint64_t)(esp_timer_get_time() / 1000ULL); }
yet_timestamp yet_current_timestamp(void) {
    return (yet_timestamp)(now_ms() - t0_ms);
}

/* ---------- Statechart + Tracing ---------- */
static Statechart_MLS statechart;
static yet_sc_tracer statechartTracer;
static yet_udp_stream yet_stream;
static yet_logger     yet_log;

static void setupStatechartYET(void)
{
    printf("Sending to %s:%d\n", SCT_IP, SCT_PORT);

    // Timer-Service only necessary if time events are used in Statechart (may throw error here if no time events are used)
    sc_timer_service_init(&timer_service, timers, MAX_TIMERS, (sc_raise_time_event_fp)&statechart_MLS_raise_time_event);

    statechart_MLS_init(&statechart);
    statechart_MLS_init_sc_tracer(&statechartTracer, &statechart, sc_null);

    yet_udp_stream_init(&yet_stream, SCT_IP, (uint16_t)SCT_PORT);
    yet_logger_init(&yet_log);

    sc_single_subscription_observer_sc_string_subscribe(&(yet_log.receive_logger), &(yet_stream.received_messages));
    sc_single_subscription_observer_sc_string_subscribe(&(statechartTracer.scope.message_receiver), &(yet_stream.received_messages));
    sc_single_subscription_observer_sc_string_subscribe(&(yet_log.send_logger), &(statechartTracer.scope.trace_messages));
    sc_single_subscription_observer_sc_string_subscribe(&(yet_stream.message_sender), &(statechartTracer.scope.trace_messages));

    yet_udp_stream_connect(&yet_stream);

    vTaskDelay(pdMS_TO_TICKS(2000));

    statechart_MLS_enter(&statechart);
}

/* ---------- STA & SoftAP init ---------- */
static void wifi_init_apsta_for_espnow_and_yet(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // beide Netifs anlegen
    (void)esp_netif_create_default_wifi_ap();
    (void)esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    // AP+STA gleichzeitig
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));

    // SoftAP für YET (gleicher Kanal wie ESP-NOW, damit nicht umgeschaltet wird)
    wifi_config_t ap = {0};
    strcpy((char*)ap.ap.ssid,     AP_SSID);
    strcpy((char*)ap.ap.password, AP_PW);   // >=8 Zeichen
    ap.ap.ssid_len       = 0;
    ap.ap.channel        = WIFI_CHANNEL;
    ap.ap.authmode       = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 4;
    ap.ap.pmf_cfg.required = false;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));

    ESP_ERROR_CHECK(esp_wifi_start());
    // Kanal fixieren (für ESP-NOW)
    ESP_ERROR_CHECK(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE));

    // ESPNOW auf STA-Interface initialisieren 
    ESP_ERROR_CHECK(esp_now_init());

    uint8_t mac[6]; esp_wifi_get_mac(WIFI_IF_STA, mac);
    ESP_LOGI("ESPNOW", "WIFI ready on channel %d, MAC %02X:%02X:%02X:%02X:%02X:%02X",
             WIFI_CHANNEL, mac[0],mac[1],mac[2],mac[3],mac[4],mac[5]);
}


/* ---------- Main-Loop Task ---------- */
static void loop_task(void *arg) {
    uint64_t last = now_ms();
    for (;;) {
        vTaskDelay(1); // 1 tick
        uint64_t t = now_ms();
        sc_timer_service_proceed(&timer_service, (sc_integer)(t - last));
        last = t;
        yet_udp_stream_receive(&yet_stream);
    }
}



float measureDistance(gpio_num_t trig_pin, gpio_num_t echo_pin) {
    gpio_set_level(trig_pin, 0);
    vTaskDelay(pdMS_TO_TICKS(2));  
    
    gpio_set_level(trig_pin, 1);
    vTaskDelay(pdMS_TO_TICKS(2)); 
    gpio_set_level(trig_pin, 0);
    
    int64_t start_time = esp_timer_get_time();
    while (gpio_get_level(echo_pin) == 0) {
        if ((esp_timer_get_time() - start_time) > TIMEOUT_US) {
            return FUNCTION_FAILED;
        }
    }
    
    int64_t echo_start = esp_timer_get_time();
    while (gpio_get_level(echo_pin) == 1) {
        if ((esp_timer_get_time() - echo_start) > TIMEOUT_US) {
            return FUNCTION_FAILED;
        }
    }
    int64_t echo_end = esp_timer_get_time();
    
    int64_t duration = echo_end - echo_start;
    // Utraschallgeschwindigkeit = 343,46m/s in Luft und der Schall muss auf dem Hin und Rückweg fliegen deswegen /2
    float distance = (duration * 0.0343) / 2.0;
    
    //Filters out wrong sensor Data 
    if (distance < MIN_DISTANCE || distance > MAX_DISTANCE) {
        return FUNCTION_FAILED;
    }
    
    return distance;
}

// Berechne angle zu Puls da der Servo keine Winkel kennt
uint32_t servoAngleToDuty(int angle) {
    if (angle < 0) angle = 0;
    if (angle > SERVO_MAX_DEGREE) angle = SERVO_MAX_DEGREE;
    
     uint32_t pulse_width_us = SERVO_MIN_PULSEWIDTH_US + 
                              (SERVO_MAX_PULSEWIDTH_US - SERVO_MIN_PULSEWIDTH_US) * angle / SERVO_MAX_DEGREE;
    
    uint32_t duty = (pulse_width_us * ((1 << LEDC_DUTY_RES) - 1)) / 20000;
    
    return duty;
}


void servoSetAngle(int new_angle) {

        angle = new_angle;
        if (angle < 0) angle = 0; 
        if (angle > SERVO_MAX_DEGREE) angle = SERVO_MAX_DEGREE;
        
        uint32_t duty = servoAngleToDuty(angle);
        ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
        ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
   
}

//Task für Ultraschallsensoren
void ultrasonicTask(void *pvParameter) {
    float distance_left = -1;
    float distance_middle = -1;
    float distance_right = -1;
    int new_angle = angle; // kann evtl. später entfernt werden

    while (1) {
        distance_left = measureDistance(TRIG_PIN_1, ECHO_PIN_1); 
        vTaskDelay(pdMS_TO_TICKS(TIME_BETWEEN_MEASSURE)); 
        distance_middle = measureDistance(TRIG_PIN_2, ECHO_PIN_2);
        vTaskDelay(pdMS_TO_TICKS(TIME_BETWEEN_MEASSURE));
        distance_right = measureDistance(TRIG_PIN_3, ECHO_PIN_3); 
        vTaskDelay(pdMS_TO_TICKS(TIME_BETWEEN_MEASSURE));

        if (system_active) {

            new_angle = angle;
                
            if(distance_left > DISTANCE_THRESHOLD && distance_middle > DISTANCE_THRESHOLD && distance_right > DISTANCE_THRESHOLD){
                //stop tracking
                middle_tracking = false;
                right_tracking = false;
                left_tracking = false;
                distance_of_object = 0;
            }

            
            else if (distance_middle > 0 && distance_middle < distance_right && distance_middle < distance_left) {
                // Da in die Person in der Mitte steht muss hier nichts passieren
                if(distance_middle < DISTANCE_THRESHOLD) {
                middle_tracking = true;
                right_tracking = false;
                left_tracking = false;
                distance_of_object = distance_middle;
                }
            }
            
            else if (distance_left > 0 && distance_left < distance_middle && distance_left < distance_right) {
                if (distance_left < DISTANCE_THRESHOLD) {
                new_angle += 10;
                middle_tracking = false;
                right_tracking = false;
                left_tracking = true;
                distance_of_object = distance_left;
                }
            }
        
            else if (distance_right > 0 && distance_right < distance_middle && distance_right < distance_left) {
                if (distance_right < DISTANCE_THRESHOLD) {
                new_angle -= 10;
                middle_tracking = false;
                right_tracking = true;
                left_tracking = false;
                distance_of_object = distance_right;
                }
            }

            servoSetAngle(new_angle);
            vTaskDelay(pdMS_TO_TICKS(16));

            if (middle_tracking == false && right_tracking == false && left_tracking == false) {
                new_angle = SERVO_MIDDLE_DEGREE;
                servoSetAngle(new_angle);
            }
        }
    }
}

// Servo initialisieren
void servoInit(void) {
    
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE,
        .duty_resolution  = LEDC_DUTY_RES,
        .timer_num        = LEDC_TIMER,
        .freq_hz          = LEDC_FREQUENCY,
        .clk_cfg          = LEDC_AUTO_CLK,
        .deconfigure      = false  // reinfolge kann noch falsch sein
        //TODO add missing filed initialisers

    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
    
    ledc_channel_config_t ledc_channel = {
        .gpio_num       = SERVO_PIN,
        .speed_mode     = LEDC_MODE,
        .channel        = LEDC_CHANNEL,
        .intr_type      = LEDC_INTR_DISABLE,
        .timer_sel      = LEDC_TIMER,
        .duty           = 0,
        .hpoint         = 0,
        .sleep_mode =  LEDC_SLEEP_MODE_NO_ALIVE_NO_PD,
        .flags = 0
        //TODO add missing filed initialisers

    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
    
   
}


extern "C"{
    //Standart Includes
    #include <stdio.h>
    #include <string.h>
    // RFID includes
    #include <esp_log.h>
    #include "rc522.h"
    #include "driver/rc522_spi.h"
    #include "rc522_picc.h" 

    //eigene includes
    #include "dht_funktionen.h"
    #include "mic_funktionen.h"
    #include "buzzer_funktion.h"


    // RFID Konstanten
    #define RC522_SPI_BUS_GPIO_MISO    (18)
    #define RC522_SPI_BUS_GPIO_MOSI    (20)
    #define RC522_SPI_BUS_GPIO_SCLK    (19)
    #define RC522_SPI_SCANNER_GPIO_SDA (22)

    #define RC522_SCANNER_GPIO_RST     (GPIO_NUM_7) 


    void buzzer_alarm_task(void *arg) {
        while (1) {
            if (system_alarm) {
                buzzer_sensor_activate(&system_alarm);
            }
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    void set_led(int r, int g, int b);

    void statechart_MLS_setRed(Statechart_MLS* handle) {
        set_led(255, 0, 0);
    }

    void statechart_MLS_setGreen(Statechart_MLS* handle) {
        set_led(0, 255, 0);
    }

    void statechart_MLS_setYellow(Statechart_MLS* handle) {
        set_led(255, 255, 0);
    }

    void statechart_MLS_setBlue(Statechart_MLS* handle) {
        set_led(0, 0, 255);
    }


    static led_strip_handle_t rgb_led_handle;
    void init_rgb_led(void) {
        led_strip_config_t strip_config = {
            .strip_gpio_num     = GPIO_NUM_8,
            .max_leds           = 1,
            .led_model          = LED_MODEL_WS2812,
            .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
            .flags                  = {.invert_out = false } };
        led_strip_rmt_config_t rmt_config = {
            .clk_src            = RMT_CLK_SRC_DEFAULT,
            .resolution_hz      = 10 * 1000 * 1000, // 10 MHz
            .mem_block_symbols  = 64,
            .flags              = {.with_dma = false} };
                ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_config, &rmt_config, &rgb_led_handle));
                ESP_ERROR_CHECK(led_strip_clear(rgb_led_handle));
    }

    void set_led(int r, int g, int b) {
        led_strip_set_pixel(rgb_led_handle, 0 , r ,g ,b);
        led_strip_refresh(rgb_led_handle);
    }

    // Check if read RFID cards is allowed Card
    int check_RFID_is_allowed(char *readUID) {
        const char *allowed[] = {
            "22 C9 E8 EF",
            // hier weitere UID Keys "xx xx xx xx"
        };

        int found = 0;

        for (size_t i = 0; i < sizeof(allowed) / sizeof(allowed[0]); i++) {
            if (strcmp(readUID, allowed[i]) == 0) {
                found = 1;
                break;
            }
        }
    
        if (found) {
            printf("Match found\n");
            return 1;
        } else {
            printf("No match\n");
            return 0;
        }

        return 0;
    }

    // 10 Sekunden Countdow beim starten des Systems
    void start_countdown(void) {
        int i;
        for (i = 10; i >= 0; i--) {
            lcd_display_test(SYSTEM_COUNTDOWN, i);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        statechart_MLS_raise_system_on(&statechart);
        lcd_display_test(SYS_ACTIVE, 0);
    }

   

    //  SPI Bus Config
    static spi_bus_config_t rc522_bus_config = {
        .mosi_io_num = RC522_SPI_BUS_GPIO_MOSI,
        .miso_io_num = RC522_SPI_BUS_GPIO_MISO,
        .sclk_io_num = RC522_SPI_BUS_GPIO_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .data_io_default_level = true,
        .max_transfer_sz = 0,
        .flags = SPICOMMON_BUSFLAG_MASTER,
        .isr_cpu_id = ESP_INTR_CPU_AFFINITY_AUTO,
        .intr_flags = 0
        
        //TODO add missing filed initialisers
    };

    //  RC522 SPI Config
    static rc522_spi_config_t driver_config = {
        .host_id = SPI2_HOST,
        .bus_config = &rc522_bus_config,
        .dev_config = {
        .command_bits     = 0,
        .address_bits     = 0,
        .dummy_bits       = 0,
        .mode             = 0,                      
        .duty_cycle_pos   = 128,                    // default
        .cs_ena_pretrans  = 0,
        .cs_ena_posttrans = 0,
        .clock_speed_hz   = 1 * 1000 * 1000,       // 1 MHz
        .input_delay_ns   = 0,
        .spics_io_num     = RC522_SPI_SCANNER_GPIO_SDA,
        .flags            = 0,
        .queue_size       = 7
    },

        .rst_io_num = RC522_SCANNER_GPIO_RST,
        //TODO add missing filed initialisers

    };



    static rc522_driver_handle_t driver;
    static rc522_handle_t scanner;


    static void on_picc_state_changed(void *arg, esp_event_base_t base, int32_t event_id, void *data)
    {
       rc522_picc_state_changed_event_t *event = (rc522_picc_state_changed_event_t *)data;
        rc522_picc_t *picc = event->picc;

        if (picc->state == RC522_PICC_STATE_ACTIVE) {
            rc522_picc_print(picc);
            lcd_display_test(CARD_READ , 0);
        }
        else if (picc->state == RC522_PICC_STATE_IDLE && event->old_state >= RC522_PICC_STATE_ACTIVE) {
            
            // Creating String from a read RFID Card and checking if it is a allowed one
            char uid_str[RC522_PICC_UID_STR_BUFFER_SIZE_MAX];
            rc522_picc_uid_to_str(&picc->uid, uid_str, sizeof(uid_str));
            int result = check_RFID_is_allowed(uid_str);
            
            // Wenn es die richtige Karte ist, entscheiden was geschehen soll
            if (result) {
                lcd_display_test(CARD_APPROVED, 0);
                if(!system_active && system_alarm == false) {
                    statechart_MLS_raise_valid_keycard(&statechart);
                    start_countdown();
                } else if (!system_active && system_alarm == true) {
                    system_alarm = false;
                    lcd_display_test(SYS_OFF_PLACE_CARD, 0);
                } else if (system_active) {
                    statechart_MLS_raise_valid_keycard(&statechart);
                    lcd_display_test(CARD_APPR_SYS_OFF, 0);
                }
            // wenn es die falsche Karte ist
            } else {
                if(system_active) {
                    // not allowed card (no alarm)
                    lcd_display_test(CARD_NOT_APPR_SYS_ON, 0);
                } else if (!system_active) {
                    statechart_MLS_raise_invalid_keycard(&statechart);
                    lcd_display_test(CARD_NOT_APPROVED_ALARM, 0);
                }
            }

        }
    }
    

    void dht_daten_lesen_task(void *arg) {
       dht_sensor_activate(&dht_temperature, &dht_humidity);
    }

    void mic_daten_lesen_task(void *arg) {
       mic_sensor_activate(&mic_sound_level);
    }

    void daten_lesen_lcd_task(void *arg) {
        while (1) {
             lcd_display_test(15, 10);
             vTaskDelay(pdMS_TO_TICKS(500));
        }
    }

    void daten_aktualisieren_itemis(void *arg) {
        while (1) {
            system_active = statechart_MLS_get_system_active(&statechart);
            system_alarm = statechart_MLS_get_system_alarm(&statechart);
            statechart_MLS_set_temperature_level(&statechart,(float) dht_temperature);
            statechart_MLS_set_humidity_level(&statechart, (float) dht_humidity);
            statechart_MLS_set_sound_level(&statechart, (float) mic_sound_level);
            statechart_MLS_set_middle_tracking(&statechart, (bool) middle_tracking);
            statechart_MLS_set_right_tracking(&statechart, (bool) right_tracking);
            statechart_MLS_set_left_tracking(&statechart, left_tracking);
            vTaskDelay(pdMS_TO_TICKS(30));
        }
    }


    void app_main(void) {
    
    init_rgb_led();
    set_led(0,0,255);

    xTaskCreate(buzzer_alarm_task, "buzzer_alarm", 4096, NULL, 4, NULL);

    xTaskCreate(dht_daten_lesen_task, "dht_daten_lesen", 4096, NULL, 5, NULL);

    xTaskCreate(mic_daten_lesen_task, "mic_daten_lesen", 4096, NULL, 5, NULL);

    // RFID card
    rc522_spi_create(&driver_config, &driver);
    rc522_driver_install(driver);

    rc522_config_t scanner_config = {
        //TODO add missing filed initialisers
        .driver = driver,
        .poll_interval_ms = 100, 
    };

    rc522_create(&scanner_config, &scanner);
    rc522_register_events(scanner, RC522_EVENT_PICC_STATE_CHANGED, on_picc_state_changed, NULL);
    rc522_start(scanner);
    
    // Servo initialisieren
    angle = SERVO_MIDDLE_DEGREE;
    servoInit();
    servoSetAngle(angle);
    vTaskDelay(pdMS_TO_TICKS(100)); 
    
    // GPIO-Konfiguration für alle Trigger-Pins
    gpio_config_t trig_conf = {
        .pin_bit_mask = (1ULL << TRIG_PIN_1) | (1ULL << TRIG_PIN_2) | (1ULL << TRIG_PIN_3),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&trig_conf);
    
    // GPIO-Konfiguration für alle Echo-Pins
    gpio_config_t echo_conf = {
        .pin_bit_mask = (1ULL << ECHO_PIN_1) | (1ULL << ECHO_PIN_2) | (1ULL << ECHO_PIN_3),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&echo_conf);
    
    // Trigger-Pins auf LOW
    gpio_set_level(TRIG_PIN_1, 0);
    gpio_set_level(TRIG_PIN_2, 0);
    gpio_set_level(TRIG_PIN_3, 0);
    
    // Ultraschall Task erstellen 
    xTaskCreate(
        ultrasonicTask,
        "ultrasonic_task",
        4096, 
        NULL,  
        5,  
        NULL
    );

    // Display erster aufruf zur initialisierung
    lcd_display_test(SYS_OFF_PLACE_CARD, 0);

    // DHt sensor task aufruf, daten werden parallel immer gelesen.
    xTaskCreate(daten_lesen_lcd_task, "daten_lesen", 4096, NULL, 4, NULL);

    xTaskCreate(daten_aktualisieren_itemis, "daten_aktualiesiern", 4096, NULL, 4, NULL);


    // --- Init WiFi-AP, Statechart & YET-Tracing ---
    printf("Init WiFi and Statechart\n");
    wifi_init_apsta_for_espnow_and_yet();
    
    t0_ms = now_ms();

    setupStatechartYET();

    // --- Peripherie initialisieren ---
    printf("Init Peripherie...\n");

    printf("Init done. Now LOOP\n");
    xTaskCreate(loop_task, "loop", 4096, NULL, 5, NULL);

    while (1) {
        statechart_MLS_trigger_without_event(&statechart);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    }
}