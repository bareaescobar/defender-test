// components/TM16xx/Arduino_compat.h (VERSIÓN FINAL Y COMPLETA)

#ifndef ARDUINO_COMPAT_H
#define ARDUINO_COMPAT_H

#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include <stdint.h>

// --- Definiciones de Tipos y Macros de Arduino ---
#define byte uint8_t
#define word uint16_t
#define HIGH 1
#define LOW 0

// Modos para pinMode
#define INPUT  GPIO_MODE_INPUT
#define OUTPUT GPIO_MODE_OUTPUT

// PROGMEM es para arquitecturas AVR. En ESP32, los datos constantes ya están en flash
// y son accesibles directamente. Lo definimos como nada.
#define PROGMEM

// pgm_read_byte_near en ESP32 es simplemente una lectura directa del puntero.
#define pgm_read_byte_near(addr) (*(const uint8_t*)(addr))


// --- "Traducción" de Funciones de Arduino a ESP-IDF ---

inline void digitalWrite(byte pin, byte val) {
    gpio_set_level((gpio_num_t)pin, val);
}

inline int digitalRead(byte pin) {
    return gpio_get_level((gpio_num_t)pin);
}

inline void delayMicroseconds(unsigned int us) {
    esp_rom_delay_us(us);
}

inline unsigned long micros() {
    return (unsigned long)esp_timer_get_time();
}

inline void pinMode(byte pin, gpio_mode_t mode) {
    // En esta librería, solo se usa para OUTPUT e INPUT.
    gpio_set_direction((gpio_num_t)pin, mode);
}

#endif