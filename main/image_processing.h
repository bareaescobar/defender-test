// image_processing.h

#ifndef IMAGE_PROCESSING_H
#define IMAGE_PROCESSING_H

#include "esp_camera.h"
#include <stdint.h>

// Configura los parámetros del sensor para la detección de rojo
void configurarSensorParaDeteccionRoja(sensor_t *s);

// Ajusta el brillo del sensor dinámicamente basado en la imagen
void control_brightness(sensor_t* s,
                        uint8_t rl, uint8_t gl, uint8_t bl,
                        uint8_t rc, uint8_t gc, uint8_t bc,
                        uint8_t rr, uint8_t gr, uint8_t br);

// Cuenta los píxeles rojos en un segmento de una línea de la imagen
int contar_rojos_en_linea(const uint8_t* buf, int width, int x_start, int x_end, int paso);

// Obtiene los componentes RGB de un píxel en formato RGB565
void rgb565_at(const uint8_t* buf, int pos, uint8_t& r, uint8_t& g, uint8_t& b);

//CAMERA PIN CONFIGURATION
#define PWDN_GPIO_NUM  -1
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  15
#define SIOD_GPIO_NUM  4
#define SIOC_GPIO_NUM  5

#define Y2_GPIO_NUM 11
#define Y3_GPIO_NUM 9
#define Y4_GPIO_NUM 8
#define Y5_GPIO_NUM 10
#define Y6_GPIO_NUM 12
#define Y7_GPIO_NUM 18
#define Y8_GPIO_NUM 17
#define Y9_GPIO_NUM 16

#define VSYNC_GPIO_NUM 6
#define HREF_GPIO_NUM  7
#define PCLK_GPIO_NUM  13


#endif // IMAGE_PROCESSING_H