// motor_control.cpp

#include "motor_control.h"
#include "config.h"        // debe ir antes que task.h (incluye FreeRTOS.h)
#include "freertos/task.h"
#include "driver/ledc.h"

// Mapeo dinámico de canales basado en MRIGHT_INVERSE y MLEFT_INVERSE
#if MRIGHT_INVERSE
  #define MRIGHT_FWD LEDC_CHANNEL_0  // B adelante (invertido)
  #define MRIGHT_BWD LEDC_CHANNEL_1  // A atrás (invertido)
#else
  #define MRIGHT_FWD LEDC_CHANNEL_1  // A adelante (normal)
  #define MRIGHT_BWD LEDC_CHANNEL_0  // B atrás (normal)
#endif

#if MLEFT_INVERSE
  #define MLEFT_FWD  LEDC_CHANNEL_3  // A adelante (invertido)
  #define MLEFT_BWD  LEDC_CHANNEL_2  // B atrás (invertido)
#else
  #define MLEFT_FWD  LEDC_CHANNEL_2  // B adelante (normal)
  #define MLEFT_BWD  LEDC_CHANNEL_3  // A atrás (normal)
#endif

// ... (setup_motors_pwm, motor_pwm_write, parar_motores, etc., no cambian) ...
// ... (m_delante, m_derecha, m_izquierda, vueltas_derecha/izquierda, dar_vueltas, no cambian) ...

// Se mantienen todas las funciones anteriores. Añadimos la nueva.

// Registro del duty actual de cada canal para el ramp-down
static int s_duty[4] = {0, 0, 0, 0};
static int last_error = 1; // Para recordar la última dirección detectada en dar_vueltas() y evitar cambios bruscos

// Definición de la función que hemos declarado en el .h
static void motor_pwm_write(int channel, int duty);

void setup_motors_pwm() {
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_TIMER_8_BIT,
        .timer_num        = LEDC_TIMER_2,
        .freq_hz          = 5000,
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    ledc_channel_config_t ledc_channel[] = {
        { .gpio_num = MRIGHT_B, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_2, .duty = 0, .hpoint = 0 },
        { .gpio_num = MRIGHT_A, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_1, .timer_sel = LEDC_TIMER_2, .duty = 0, .hpoint = 0 },
        { .gpio_num = MLEFT_B,  .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_2, .timer_sel = LEDC_TIMER_2, .duty = 0, .hpoint = 0 },
        { .gpio_num = MLEFT_A,  .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_3, .timer_sel = LEDC_TIMER_2, .duty = 0, .hpoint = 0 }
    };

    for (int i = 0; i < 4; i++) {
        ledc_channel_config(&ledc_channel[i]);
    }
}

static void motor_pwm_write(int channel, int duty) {
    s_duty[channel] = duty;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)channel, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)channel);
}

// Corte inmediato (parada de emergencia o parada final)
void parar_motores() {
    motor_pwm_write(LEDC_CHANNEL_0, 0); motor_pwm_write(LEDC_CHANNEL_1, 0);
    motor_pwm_write(LEDC_CHANNEL_2, 0); motor_pwm_write(LEDC_CHANNEL_3, 0);
}

// Rampa de frenado suave + dead-time antes de invertir dirección.
// Evita el pico de back-EMF al cambiar de sentido.
void parar_motores_suave() {
    // Calcular el duty máximo activo actualmente
    int max_duty = 0;
    for (int ch = 0; ch < 4; ch++) {
        if (s_duty[ch] > max_duty) max_duty = s_duty[ch];
    }

    if (max_duty > 0) {
        // Reducir proporcionalmente todos los canales activos en MOTOR_RAMP_STEPS pasos
        for (int step = MOTOR_RAMP_STEPS - 1; step >= 0; step--) {
            for (int ch = 0; ch < 4; ch++) {
                if (s_duty[ch] > 0) {
                    int new_duty = (s_duty[ch] * step) / MOTOR_RAMP_STEPS;
                    motor_pwm_write(ch, new_duty);
                }
            }
            vTaskDelay(pdMS_TO_TICKS(MOTOR_RAMP_STEP_MS));
        }
    }

    // Corte final y dead-time para que la corriente de la bobina se disipe
    parar_motores();
    vTaskDelay(pdMS_TO_TICKS(MOTOR_DEAD_TIME_MS));
}

// <<< --- NUEVA FUNCIÓN IMPLEMENTADA --- >>>
/**
 * @brief Controla los motores para avanzar con velocidades potencialmente diferentes.
 * @param duty_izquierdo Velocidad del motor izquierdo (0-255)
 * @param duty_derecho Velocidad del motor derecho (0-255)
 */
void m_diferencial(int duty_izquierdo, int duty_derecho) {
    motor_pwm_write(MLEFT_BWD, 0); motor_pwm_write(MRIGHT_BWD, 0);
    motor_pwm_write(MLEFT_FWD, duty_izquierdo);
    motor_pwm_write(MRIGHT_FWD, duty_derecho);
}

// Igual que m_diferencial pero con rampa de aceleración suave al arrancar.
// Recomendado para arranques desde 0 para evitar pico de corriente de inrush.
void m_diferencial_suave(int duty_izquierdo, int duty_derecho) {
    motor_pwm_write(MLEFT_BWD, 0); motor_pwm_write(MRIGHT_BWD, 0);
    for (int step = 1; step <= MOTOR_ACCEL_STEPS; step++) {
        int d_izq = (duty_izquierdo * step) / MOTOR_ACCEL_STEPS;
        int d_der = (duty_derecho  * step) / MOTOR_ACCEL_STEPS;
        motor_pwm_write(MLEFT_FWD, d_izq);
        motor_pwm_write(MRIGHT_FWD, d_der);
        vTaskDelay(pdMS_TO_TICKS(MOTOR_ACCEL_STEP_MS));
    }
    // Asegurar que llegamos al duty exacto pedido
    motor_pwm_write(MLEFT_FWD, duty_izquierdo);
    motor_pwm_write(MRIGHT_FWD, duty_derecho);
}

// ... El resto de funciones (m_delante, etc.) se quedan como estaban ...
static int Duty_Vueltas = VELOCIDAD_VUELTAS * 255 / 100;

static void vueltas_derecha_suave() {
    for (int step = 1; step <= MOTOR_ACCEL_STEPS; step++) {
        int d = (Duty_Vueltas * step) / MOTOR_ACCEL_STEPS;
        motor_pwm_write(MLEFT_FWD, d);
        motor_pwm_write(MRIGHT_BWD, d);
        vTaskDelay(pdMS_TO_TICKS(MOTOR_ACCEL_STEP_MS));
    }
    motor_pwm_write(MLEFT_FWD, Duty_Vueltas);
    motor_pwm_write(MRIGHT_BWD, Duty_Vueltas);
}

static void vueltas_derecha() {
    motor_pwm_write(MLEFT_FWD, Duty_Vueltas);
    motor_pwm_write(MRIGHT_BWD, Duty_Vueltas);
}

static void vueltas_izquierda_suave() {
    for (int step = 1; step <= MOTOR_ACCEL_STEPS; step++) {
        int d = (Duty_Vueltas * step) / MOTOR_ACCEL_STEPS;
        motor_pwm_write(MLEFT_BWD, d);
        motor_pwm_write(MRIGHT_FWD, d);
        vTaskDelay(pdMS_TO_TICKS(MOTOR_ACCEL_STEP_MS));
    }
    motor_pwm_write(MLEFT_BWD, Duty_Vueltas);
    motor_pwm_write(MRIGHT_FWD, Duty_Vueltas);
}

static void vueltas_izquierda() {
    motor_pwm_write(MLEFT_BWD, Duty_Vueltas);
    motor_pwm_write(MRIGHT_FWD, Duty_Vueltas);
}

void dar_vueltas(int error) {
    if (error>0) { 
        if (last_error > 0) {
            vueltas_derecha();
        }
        else{
            parar_motores();
            vTaskDelay(pdMS_TO_TICKS(MOTOR_DEAD_TIME_MS));
            vueltas_derecha_suave();
        }
    } else { 
        if (last_error <= 0) {
            vueltas_izquierda();
        } else {
            parar_motores();
            vTaskDelay(pdMS_TO_TICKS(MOTOR_DEAD_TIME_MS));
            vueltas_izquierda_suave();
        }
    }
    last_error = error;
}