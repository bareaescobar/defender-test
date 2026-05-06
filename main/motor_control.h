// motor_control.h

#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

// Inicializa el hardware PWM para los motores
void setup_motors_pwm();

// Funciones de control de movimiento
void parar_motores();        // Parada inmediata (emergencia)
void parar_motores_suave();  // Ramp-down + dead-time antes de cambiar dirección
void m_delante(int duty);
void m_derecha(); // Se mantiene por si se necesita, pero no se usa en la lógica principal
void m_izquierda(); // Se mantiene por si se necesita, pero no se usa en la lógica principal
void dar_vueltas(int error);

// Control diferencial: velocidades distintas por motor
void m_diferencial(int duty_izquierdo, int duty_derecho);       // Cambio inmediato (con ramp-down previo)
void m_diferencial_suave(int duty_izquierdo, int duty_derecho); // Ramp-down + ramp-up (arranque suave)

#endif // MOTOR_CONTROL_H