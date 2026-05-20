#include "display_funktionen.hpp"
#include "gloable_variable.hpp"
#include "LCD_helper.hpp"
#include "freertos/FreeRTOS.h"

#define SYS_OFF_PLACE_CARD 0
#define CARD_READ 1
#define CARD_APPROVED 2
#define CARD_NOT_APPROVED_ALARM 3
#define SYSTEM_COUNTDOWN 4
#define CARD_APPR_SYS_OFF 5
#define CARD_NOT_APPR_SYS_ON 6
#define SYS_ACTIVE 7

// i uns x sind Parameter die etscheiden was ausgegeben werden muss, siehe auch oben die defines
void lcd_display_test(int i, int x) {
    static LGFX lcd;
    static int initialized = 0;
    if (!initialized) {
        lcd.init();
        lcd.apply_extra_init();
        initialized = 1;
    }
    // eventuell statt lcd.clear einfach nur fill rect grün
    if (i == SYS_OFF_PLACE_CARD) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("System off", 50, 60);
        lcd.drawString("place card to", 40, 70);
        lcd.drawString("activate", 50, 80);
    }
    if (i == CARD_READ) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("Card read", 60, 60);
    }

    if (i == CARD_APPROVED) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("Card approved", 60, 60);
    }

    if (i == CARD_NOT_APPROVED_ALARM) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("Card not approved (Alarm)", 30, 60);
    }
    if (i == SYSTEM_COUNTDOWN) {
        lcd.clear();
        lcd.drawString("Card approved", 60, 60);
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("System starting in:", 40, 70);
        lcd.drawNumber(x, 80, 80);
    }
    if (i == CARD_APPR_SYS_OFF) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("Card approved", 60, 60);
        lcd.drawString("System deactivated", 40, 70);
    }
    if (i == CARD_NOT_APPR_SYS_ON) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("Card not approved", 50, 60);
        lcd.drawString("System active", 60, 70);
    }
    if (i == SYS_ACTIVE) {
        lcd.clear();
        lcd.drawRect(30,30,130,70,TFT_GREEN);
        lcd.drawString("System active", 60, 60);
        if(x == 1) {
            lcd.drawString("(Alarm has been deactivated)", 10, 70);
        }
    }

    // diese daten werden immer angezeigt
    lcd.drawString("Data:", 5, 110);
    lcd.drawString("Temperature:", 5, 120);
    lcd.drawFloat(dht_temperature, 1, 80, 120);
    lcd.drawString("Humidity: ", 5, 130);
    lcd.drawFloat(dht_humidity, 1, 80, 130);
    lcd.drawString("Mic level: ", 5, 140);
    lcd.drawNumber(mic_sound_level, 80, 140);
    lcd.drawString("System alarm: ", 5, 150);
    lcd.drawNumber(system_alarm, 80, 150);
    lcd.drawString("Distance:", 5, 160);
    lcd.drawFloat(distance_of_object, 3,  80, 160);

}