// image_processing.cpp

#include "image_processing.h"
#include "config.h"
#include <math.h>
#include <algorithm>
#include "esp_log.h"

static const char *TAG = "IMG_PROC";

void configurarSensorParaDeteccionRoja(sensor_t *s) {
    if (!s) return;
    s->set_hmirror(s, 0);
    s->set_saturation(s, 4);
    s->set_brightness(s, 3);
    s->set_contrast(s, 0);
    s->set_special_effect(s, 0);
    // s->set_whitebal(s, 1);
    s->set_wb_mode(s, 0);
}

void rgb565_at(const uint8_t* buf, int pos, uint8_t& r, uint8_t& g, uint8_t& b) {
    int byte_index = pos * 2;
    uint16_t val = ((uint16_t)buf[byte_index] << 8) | buf[byte_index + 1];
    r = (val >> 11) & 0x1F;
    g = (val >> 5) & 0x3F;
    b = val & 0x1F;
    r <<= 3; g <<= 2; b <<= 3; // Escalar a 8 bits
}

static inline bool is_red(uint8_t r, uint8_t g, uint8_t b) {
    return (r > g + RED_DELTA) && (r > b + RED_DELTA) && (r > RED_MIN_R);
}

int contar_rojos_en_linea(const uint8_t* buf, int width, int x_start, int x_end, int paso) {
    int count = 0;
    for (int x = x_start; x <= x_end; x += paso) {
        uint8_t r, g, b;
        rgb565_at(buf, x, r, g, b);
        if (is_red(r, g, b)) {
            count++;
        }
    }
    return count;
}

void control_brightness(sensor_t* s,
                        uint8_t rl, uint8_t gl, uint8_t bl,
                        uint8_t rc, uint8_t gc, uint8_t bc,
                        uint8_t rr, uint8_t gr, uint8_t br) {
    auto intensity = [](uint8_t r, uint8_t g, uint8_t b) {
        return 0.3f * r + 0.6f * g + 0.1f * b;
    };

    float total_intensity = (intensity(rl, gl, bl) + intensity(rc, gc, bc) + intensity(rr, gr, br)) / 3.0f;

    if (total_intensity > BRIGHT_DOWN_THR) {
        if (g_brightness > BRIGHTNESS_MIN) {
            g_brightness--;
            s->set_brightness(s, g_brightness);
        }
    } else if (total_intensity < BRIGHT_UP_THR) {
        if (g_brightness < BRIGHTNESS_MAX) {
            g_brightness++;
            s->set_brightness(s, g_brightness);
        }
    }

    ESP_LOGD(TAG, "brightness: %d | Intensity: %.2f", g_brightness, total_intensity);
}