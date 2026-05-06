#include "Outputs.h"

// ==================================================
// Implementación Led
// ==================================================

Led::Led(gpio_num_t pin) {
    _pin = pin;
    _channel = LEDC_CHANNEL_6;
    _timer = LEDC_TIMER_3;
}

void Led::init() {
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = _timer,
        .freq_hz = 4000,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer_conf);

    ledc_channel_config_t channel_conf = {
        .gpio_num = _pin,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = _channel,
        .timer_sel = _timer,
        .duty = 0,
        .hpoint = 0
    };
    ledc_channel_config(&channel_conf);
}

void Led::on(uint16_t brightness) {
    if (brightness > 1023) brightness = 1023; 
    else if (brightness < 0) brightness = 0;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, brightness);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

void Led::off() {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

void Led::setBrightness(uint16_t brightness) {
    on(brightness);
}

void Led::fadeTo(uint16_t brightness, int duration_ms) {
    if (brightness > 1023) brightness = 1023;
    ledc_set_fade_with_time(LEDC_LOW_SPEED_MODE, _channel, brightness, duration_ms);
    ledc_fade_start(LEDC_LOW_SPEED_MODE, _channel, LEDC_FADE_WAIT_DONE);
}

// ==================================================
// Implementación Buzzer
// ==================================================

Buzzer::Buzzer(gpio_num_t pin) {
    _pin = pin;
    _channel = LEDC_CHANNEL_5;
    _timer = LEDC_TIMER_3;
}

void Buzzer::init() {
    ledc_timer_config_t timer_conf = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = _timer,
        .freq_hz = 4000,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ledc_timer_config(&timer_conf);

    ledc_channel_config_t channel_conf = {
        .gpio_num = _pin,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = _channel,
        .timer_sel = _timer,
        .duty = 0,
        .hpoint = 0
    };
    ledc_channel_config(&channel_conf);
}

void Buzzer::on() {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, 512);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

void Buzzer::off() {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
}

void Buzzer::beep(int duration_ms) {
    on();
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    off();
}
