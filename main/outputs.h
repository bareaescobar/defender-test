#pragma once
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ==================================================
// Clase Led
// ==================================================
class Led {
public:
    Led(gpio_num_t pin);
    void init();
    void on(uint16_t brightness = 1023);
    void off();
    void setBrightness(uint16_t brightness);
    void fadeTo(uint16_t brightness, int duration_ms);

private:
    gpio_num_t _pin;
    ledc_channel_t _channel;
    ledc_timer_t _timer;
};

// ==================================================
// Clase Buzzer
// ==================================================
class Buzzer {
public:
    Buzzer(gpio_num_t pin);
    void init();
    void on();
    void off();
    void beep(int duration_ms);

private:
    gpio_num_t _pin;
    ledc_channel_t _channel;
    ledc_timer_t _timer;
};
