// config.h

#ifndef CONFIG_H
#define CONFIG_H

#include "freertos/FreeRTOS.h" // Necesario para tipos de FreeRTOS
#include "freertos/queue.h"    // Necesario para QueueHandle_t
#include "esp_camera.h"        // Necesario para sensor_t

// ------- MODOS ---------
#define MODO_DEBUG          1   // 1 = prints detallados, 0 = silencioso
#define LOW_VOLTAGE_MV      4500 // mV - Voltaje bajo de batería
// ------- CÁMARA --------
// Si tu core no tiene FRAMESIZE_96X96, usa FRAMESIZE_QQVGA FRAMESIZE_CIF(160x120)
#define FRAME_SIZE_DETECCION   FRAMESIZE_QQVGA
#define PIXFORMAT_DETECCION    PIXFORMAT_RGB565

// ------- DETECCIÓN ROJO --------
#define RED_DELTA       40
#define RED_MIN_R       120
#define RATIO_RED       0.45f
#define NUM_ZONAS_DETECCION 20   // Dividir la línea horizontal en 10 zonas
#define MIN_BLOB_SIZE_PARA_REACCIONAR 2
// Umbrales en %
#define umbral_deteccion   0.1f   // 0 - 1

// ------- AUTO BRILLO --------
#define BRIGHTNESS_MIN  -2
#define BRIGHTNESS_MAX   2
#define BRIGHT_UP_THR   150.0f
#define BRIGHT_DOWN_THR 200.0f

// ===================================================================
//      CONFIGURACIÓN DE PINES (Dependiente de la placa seleccionada)
// ===================================================================
// Pinout actualizado para ESP-CAM-F3
#define MRIGHT_B     38  // Motor derecho - Channel B
#define MRIGHT_A     39  // Motor derecho - Channel A
#define MLEFT_B      40  // Motor izquierdo - Channel B
#define MLEFT_A      41  // Motor izquierdo - Channel A

// ------- INVERSIÓN DE DIRECCIÓN MOTORES --------
#define MRIGHT_INVERSE  false  // true = invertir dirección motor derecho
#define MLEFT_INVERSE   false  // true = invertir dirección motor izquierdo

// Pines para Display Matrix 23x8 con 2x TM1640
#define DISPLAY1_DIN_PIN    14  // TX del primer TM1640
#define DISPLAY1_CLK_PIN    21  // CLK del primer TM1640
#define DISPLAY2_DIN_PIN    47  // TX del segundo TM1640
#define DISPLAY2_CLK_PIN    48  // CLK del segundo TM1640
// ------- CONFIGURACIÓN PWM MOTOR (Común para ambas placas) --------
#define VELOCIDAD_VUELTAS   70 // 0-100%                                                 <------- VALOR A TESTEAR
#define TIEMPO_ESPERA 50 // ms de espera antes de empezar a girar si no detecta nada

// ------- PROTECCIÓN PICOS DE TENSIÓN (cambio de dirección motor) --------
#define MOTOR_RAMP_STEPS    5       // Pasos para reducir PWM a 0 gradualmente
#define MOTOR_RAMP_STEP_MS  50       // ms por paso (total ~18ms de rampa)
#define MOTOR_DEAD_TIME_MS  300     // ms de pausa tras la rampa antes de re-activar
#define MOTOR_ACCEL_STEPS   5       // Pasos para subir PWM suavemente al arrancar
#define MOTOR_ACCEL_STEP_MS 50       // ms por paso (total ~32ms de aceleración)
// ORIGINAL -- const float KP_GIRO[3] = {7.5f, 5.0f, 2.5f}; // % de velocidad según nivel (1, 2, 3)     <------- VALOR A TESTEAR
const float KP_GIRO[3] = {3.8f, 2.5f, 1.2f}; // % de velocidad según nivel (1, 2, 3)     <------- VALOR A TESTEAR
// ORIGINAL -- const int GAME_VELOCITY_LEVELS[3] = {75, 78, 81}; // % de velocidad según nivel (1, 2, 3)
const int GAME_VELOCITY_LEVELS[3] = {60, 65, 70}; // % de velocidad según nivel (1, 2, 3)

// --- PINES DE HARDWARE ---
#define BUTTON_SELECT_GPIO      GPIO_NUM_19  // Botón Select
#define BUTTON_START_GPIO       GPIO_NUM_20  // Botón Start  
#define TACKLE_SENSOR_GPIO      GPIO_NUM_42  // Impact Switch
#define BUZZER_GPIO             GPIO_NUM_2   // Buzzer
#define BATTERY_ADC_GPIO        GPIO_NUM_1   // ADC para voltaje de batería 

// --- CONFIGURACIÓN DEL JUEGO ---
const int GAME_LIFES_START = 3;
const int SCORE_INCREMENT = 5;
const uint64_t SCORE_INTERVAL_US = 1 * 1000 * 1000;      // 1 segundo
const uint64_t LEVEL_UP_INTERVAL_US = 30 * 1000 * 1000;  // 30 segundos
const uint64_t TACKLE_DISPLAY_TIME_MS = 2000;
const uint64_t LEVEL_UP_DISPLAY_TIME_MS = 1000;
// --- CONFIGURACIÓN DE BOTONES (ADC) ---
const int ADC_BUFFER_SIZE = 10;
const int BUTTON_DEBOUNCE_COUNT = 20;

typedef enum {
    BUTTON_NONE,
    BUTTON_SELECT,  // GPIO 19
    BUTTON_START    // GPIO 20
} button_t;


// --- CONFIGURACIÓN DEL BUZZER ---
const int BUZZER_FREQ_HZ = 4000;
const ledc_channel_t BUZZER_LEDC_CHANNEL = LEDC_CHANNEL_5;
const ledc_timer_t BUZZER_LEDC_TIMER = LEDC_TIMER_3;


// extern le dice al compilador que estas variables están DEFINIDAS en otro archivo
// (en nuestro caso, en main.cpp)
extern QueueHandle_t camera_queue;
extern sensor_t *sensor;

// Variables de estado del robot
extern int g_brightness;
extern uint64_t tiempo_sin_deteccion;
extern bool turnDirection;
extern bool last_status_rotate;

typedef enum {
    PLAYER_SOLO = 1,
    PLAYER_P2   = 2,
    PLAYER_P3   = 3
} player_mode_t;

typedef enum {
    VOL_0   = 0,
    VOL_25  = 25,
    VOL_50  = 50,
    VOL_75  = 75,
    VOL_100 = 100
} volume_level_t;

typedef enum {
    // Boot & Idle
    STATE_BOOT,           // Animación logo "DFND"
    STATE_READY,          // "READY" parpadeante, timeout 30s → SLEEP
    STATE_SLEEP,          // Display apagado, bajo consumo

    // Selección de modo
    STATE_PLAYER_SELECT,  // Elige SOLO / P2 / P3
    STATE_LEVEL_SELECT,   // Elige L1 / L2 / L3

    // Inicio de partida
    STATE_COUNTDOWN,      // 5 → 4 → 3 → 2 → 1
    STATE_START_ANIM,     // "GO!" → "START!"

    // Juego
    STATE_GAME_RUNNING,   // Jugando
    STATE_OUT_OF_RANGE,   // Objetivo perdido - "SRCH"
    STATE_LEVEL_UP,       // Sube nivel - "PWRUP"
    STATE_TACKLE,         // Impacto recibido - "BLOK"

    // Fin de partida
    STATE_GAME_OVER,      // "END"
    STATE_FINAL_SCORE,    // "FINAL" + puntuación
    STATE_SHOW_HIGHSCORE, // "HI SCR" + récord
    STATE_WINNER,         // "WIN!" (multijugador)
    STATE_LOSER,          // "LOSE" (multijugador)

    // Ajustes
    STATE_SETTINGS,       // Menú ajustes "SET"
    STATE_SETTINGS_SOUND, // Sonido on/off "SOUN"
    STATE_SETTINGS_VOL,   // Volumen "VOL xx"
    STATE_SETTINGS_SURF,  // Superficie "FLOR"/"CARP"
    STATE_SETTINGS_DIFF,  // Dificultad "NORM"/"HARD"
    STATE_SETTINGS_CLR,   // Borrar record "CLR?"

    // Sistema
    STATE_BATTERY_LOW,    // Batería baja
    STATE_OFF             // Apagado
} defender_state_t;

#endif // CONFIG_H
