#pragma once

#include "config.h"

int check_battery();
button_t check_buttons();    // Legacy: devuelve BUTTON_SELECT / START / NONE
void init_inputs();

// Nuevo: pulsación corta (<800ms) o larga (>=800ms)
typedef enum {
    BTN_NONE,
    BTN_A_SHORT,   // SELECT pulsación corta
    BTN_A_LONG,    // SELECT pulsación larga
    BTN_B_SHORT,   // START  pulsación corta
    BTN_B_LONG,    // START  pulsación larga
} button_press_t;

button_press_t check_button_press();

#define MY_ADC1_CHAN ADC_CHANNEL_0   // ADC1 CH0 - GPIO1 para batería
#define MY_ADC_ATTEN ADC_ATTEN_DB_12 // Atenuación
