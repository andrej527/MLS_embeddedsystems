#ifndef GLOBALE_VARIABLE_H
#define GLOBALE_VARIABLE_H

extern volatile bool system_active; //sensors_active in itemis
extern volatile bool system_alarm;

extern float dht_temperature;
extern float dht_humidity;
extern int mic_sound_level;

extern int distance_of_object;

#endif