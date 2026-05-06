// main.cpp

#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include <algorithm>
#include "config.h"
#include "motor_control.h"
#include "image_processing.h"
#include "MatrixDisplay23x8.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "messages.h"
#include "outputs.h"
#include "input.h"
#include "esp_sleep.h"

static const char *TAG = "defender2.01";

// --- Definición de las Variables Globales ---
// Aquí es donde las variables declaradas con 'extern' en robot_globals.h realmente viven.
QueueHandle_t camera_queue = NULL;
sensor_t *sensor = NULL;
int g_brightness = 0; // Valor inicial de brillo
uint64_t tiempo_sin_deteccion = 0;
bool turnDirection = false;
bool last_status_rotate = false;
static bool out_of_range_blink = false;
static uint64_t last_blink_time = 0;          
defender_state_t current_state = STATE_BOOT;
float current_velocity = 0.0f;
int last_error = 0;

nvs_handle_t my_handle;
int32_t high_nvs_score = 0;

// --- Settings globales (cargados desde NVS en app_main) ---
bool g_sound_enabled = true;
int  g_volume        = 100;
bool g_is_carpet     = false;
bool g_is_hard       = false;

// Display Matrix 23x8 con 2 TM1640
MatrixDisplay23x8 display(DISPLAY1_DIN_PIN, DISPLAY1_CLK_PIN, DISPLAY2_DIN_PIN, DISPLAY2_CLK_PIN);
Buzzer buzzer(BUZZER_GPIO);

void stop_all_actions() {
    parar_motores();
    buzzer.off();
    display.clear();
}


// =================================================================
//      TAREA: Captura de Cámara (Productor) - en Núcleo 1
// =================================================================
void camera_task(void *pvParameters) {
    ESP_LOGI(TAG, "Tarea de cámara iniciada en el núcleo %d", xPortGetCoreID());
    while (1) {
        if (current_state == STATE_GAME_RUNNING || current_state == STATE_OUT_OF_RANGE) {
            camera_fb_t *fb = esp_camera_fb_get();
            if (!fb) {
                ESP_LOGE(TAG, "Fallo al capturar frame");
                continue;
            }
            if (xQueueSend(camera_queue, &fb, portMAX_DELAY) != pdPASS) {
                ESP_LOGE(TAG, "Fallo al enviar frame a la cola. Devolviendo buffer.");
                esp_camera_fb_return(fb);
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(100)); // Espera un poco antes de intentar capturar de nuevo
        }
    }
}

uint64_t t0 = 0;
//int counter = 0;
//int loop_counter = 0;
bool camera_processing(){
        camera_fb_t *fb = NULL;
        bool out_of_range = false;
        if (xQueueReceive(camera_queue, &fb, portMAX_DELAY)) {

            const int width = fb->width;
            const int height = fb->height;
            
            int offset[] = {-8, -4, 0, 4, 8};
            size_t num_lines = sizeof(offset) / sizeof(offset[0]);

            uint8_t *local_fb_copy = (uint8_t *)malloc(width * 2 * num_lines);
            if (!local_fb_copy) {
                esp_camera_fb_return(fb);
                ESP_LOGE(TAG, "No hay memoria para copiar las líneas");
                return false;
            }

            for (size_t i = 0; i < num_lines; i++) {
                memcpy(&local_fb_copy[i * width * 2], &fb->buf[((height / 2) + offset[i]) * width * 2], width * 2);
            }
            esp_camera_fb_return(fb);
            
            // <<< --- INICIO DE LA LÓGICA MODIFICADA DE 10 ZONAS --- >>>

            // 1. Contar píxeles rojos en cada una de las 10 zonas
            int red_counts[NUM_ZONAS_DETECCION] = {0};
            bool red_detect[NUM_ZONAS_DETECCION] = {false};
            const int zone_width = width / NUM_ZONAS_DETECCION;

            for (int i = 0; i < NUM_ZONAS_DETECCION; ++i) {
                int x_start = i * zone_width;
                int x_end = (i + 1) * zone_width - 1;
                // Asegurarse de que la última zona llega hasta el final
                if (i == NUM_ZONAS_DETECCION - 1) {
                    x_end = width - 1;
                }
                
                // Sumar los rojos de las 3 líneas de análisis para esta zona
                for (size_t j = 0; j < num_lines; j++) {
                    uint8_t *line_ptr = &local_fb_copy[j * width * 2];
                    red_counts[i] += contar_rojos_en_linea(line_ptr, width, x_start, x_end, 1);
                }
            }

            // 2. Calcular el total de píxeles y el "error de dirección"
            for(int i = 0; i < NUM_ZONAS_DETECCION; ++i) {
                if (red_counts[i] > zone_width * num_lines * umbral_deteccion)
                {
                    red_detect[i]=true;
                }
            }
            // <<< --- NUEVO ALGORITMO: ENCONTRAR EL GRUPO (BLOB) MÁS GRANDE --- >>>

            int max_streak = 0;                 // El tamaño del grupo más grande encontrado
            int best_streak_start_index = -1;   // Dónde empieza el grupo más grande
            int current_streak = 0;             // El tamaño del grupo que estamos contando ahora
            int current_streak_start_index = -1; // Dónde empezó el grupo actual

            for (int i = 0; i < NUM_ZONAS_DETECCION; i++) {
                if (red_detect[i]) { // Si la zona está activa...
                    if (current_streak == 0) { // ...y es el comienzo de un nuevo grupo...
                        current_streak_start_index = i;
                    }
                    current_streak++; // ...incrementamos el contador del grupo actual.
                } else { // Si la zona está inactiva, el grupo se ha roto.
                    if (current_streak > max_streak) { // ¿Era el grupo que acaba de terminar más grande que el mejor que teníamos?
                        max_streak = current_streak; // Si es así, lo guardamos como el nuevo mejor.
                        best_streak_start_index = current_streak_start_index;
                    }
                    current_streak = 0; // Reiniciamos el contador para buscar un nuevo grupo.
                }
            }
            // Comprobación final por si el grupo más grande llega hasta el final del array
            if (current_streak > max_streak) {
                max_streak = current_streak;
                best_streak_start_index = current_streak_start_index;
            }

            // <<< --- FIN DEL ALGORITMO DE BÚSQUEDA DE BLOB --- >>>

            // 4. Calcular el error de dirección BASADO EN EL CENTRO DEL BLOB
            bool rojo_detectado = (max_streak >= MIN_BLOB_SIZE_PARA_REACCIONAR);
            float error_direccion = 0.0f;
            if (rojo_detectado) {
                // El centro del blob es donde empieza + la mitad de su tamaño
                float blob_center = best_streak_start_index + (max_streak / 2.0f);
                // El centro de la visión del robot (para 10 zonas, es 4.5)
                float view_center = (NUM_ZONAS_DETECCION / 2.0f) - 0.5f;
                error_direccion = blob_center - view_center;
                last_error = error_direccion;
            }

            // const int x_center = width / 2;
            // loop_counter = (loop_counter + 1) % 5;
            // if (loop_counter == 0) {
            //     uint8_t rl, gl, bl, rc, gc, bc, rr, gr, br;
            //     rgb565_at(&local_fb_copy[1 * width * 2], 5, rl, gl, bl);
            //     rgb565_at(&local_fb_copy[1 * width * 2], x_center, rc, gc, bc);
            //     rgb565_at(&local_fb_copy[1 * width * 2], width - 6, rr, gr, br);
            //     control_brightness(sensor, rl, gl, bl, rc, gc, bc, rr, gr, br);
            // }
            free(local_fb_copy);


            // 5. LÓGICA DE MOVIMIENTO PROPORCIONAL (ahora usa el nuevo 'error_direccion')
            if (last_status_rotate != rojo_detectado) {
                last_status_rotate = rojo_detectado;
                if (!last_status_rotate) turnDirection = !turnDirection;
            }
            
            float ajute_giro = 0.0f;
            float multiplicadorKP = 0.33f;
            if (current_velocity < 80) ajute_giro = KP_GIRO[0] * multiplicadorKP;
            else if (current_velocity < 90) ajute_giro = KP_GIRO[1] * multiplicadorKP;
            else ajute_giro = KP_GIRO[2] * multiplicadorKP;

            uint64_t current_time = pdTICKS_TO_MS(xTaskGetTickCount());
            int duty_derecho = 0;
            int duty_izquierdo = 0;
            static bool was_detecting = false;
            if (rojo_detectado) {
                tiempo_sin_deteccion = current_time;
                float ajuste = ajute_giro * error_direccion;
                int base_duty =  current_velocity * 255 / 100;
                duty_derecho = std::max(0, std::min(255, (int)(base_duty - ajuste)));
                duty_izquierdo = std::max(0, std::min(255, (int)(base_duty + ajuste)));
                // Primer frame tras una parada: arranque suave para evitar pico de corriente
                if (!was_detecting) m_diferencial_suave(duty_izquierdo, duty_derecho);
                else                m_diferencial(duty_izquierdo, duty_derecho);
                was_detecting = true;
            } else {
                was_detecting = false;
                if (current_time - tiempo_sin_deteccion >= TIEMPO_ESPERA) 
                {
                    dar_vueltas(last_error);
                    out_of_range = true;}
                else parar_motores();
            }

            
            #if MODO_DEBUG
                button_t press_button = check_buttons();
                float fps = 1000.0f / (pdTICKS_TO_MS(xTaskGetTickCount()) - t0 + 1);
                // Construimos la cadena dinámica de red_detect
                char red_str[NUM_ZONAS_DETECCION+1];
                int pos = 0;
                for (int i = 0; i < NUM_ZONAS_DETECCION; i++) {
                    pos += snprintf(red_str + pos, sizeof(red_str) - pos, "%s", red_detect[i] ? "+" : "-");
                }red_str[NUM_ZONAS_DETECCION] = '\0';
                char button_str[6];
                int pos_button = 0;
                if (press_button == BUTTON_NONE) pos_button += snprintf(button_str + pos_button, sizeof(button_str) - pos_button, "N");
                if (press_button == BUTTON_SELECT) pos_button += snprintf(button_str + pos_button, sizeof(button_str) - pos_button, "S");
                if (press_button == BUTTON_START) pos_button += snprintf(button_str + pos_button, sizeof(button_str) - pos_button, "T");
                button_str[5] = '\0';
                ESP_LOGI(TAG, "FPS: %.2f | Blob: %d | Error: %.2f | Zonas: %s | Bright: %d | DUTY: %d - %d | BUTTONS: %s | velocity: %.2f",
                    fps, max_streak, error_direccion, red_str, g_brightness, duty_derecho, duty_izquierdo, button_str, current_velocity);
                t0 = pdTICKS_TO_MS(xTaskGetTickCount());
            #endif
            return out_of_range;
        }
    return false;
}

// =================================================================
//      TAREA: Procesamiento y Motores (Consumidor) - en Núcleo 0
// =================================================================
void processing_task(void *pvParameters) {
    ESP_LOGI(TAG, "Tarea de procesamiento iniciada en el núcleo %d", xPortGetCoreID());

    // ---- Variables de partida ----
    player_mode_t player_mode   = PLAYER_SOLO;
    int   level_game            = 1;
    int   score                 = 0;
    int   lifes                 = GAME_LIFES_START;
    uint64_t last_point_time    = 0;
    int   last_levelup_score    = 0;
    bool  motor_running         = false;

    // ---- Control de flash temporal en pantalla ----
    bool     display_msg_active = false;
    uint64_t display_msg_end_ms = 0;

    // ---- Standby / Settings / CLR ----
    uint64_t standby_enter_time = 0;
    int      settings_sub_idx   = 0;   // 0=SOUND, 1=SURF, 2=CLR
    bool     clr_confirm_step   = false;
    bool     settings_sub_dirty = true; // dispara scroll al mostrar opón

    // ---- Helper: cambiar estado y limpiar display ----
    auto enter_state = [&](defender_state_t s) {
        current_state  = s;
        display.clear();
        if (s == STATE_READY) standby_enter_time = esp_timer_get_time() / 1000;
        if (s == STATE_SETTINGS) { clr_confirm_step = false; settings_sub_dirty = true; }
    };

    enter_state(STATE_BOOT);

    while (1) {
        button_press_t btn = check_button_press();
        uint64_t now = esp_timer_get_time() / 1000;  // ms

        // ---- Detección de tackle (solo mientras juega) ----
        if (current_state == STATE_GAME_RUNNING || current_state == STATE_OUT_OF_RANGE) {
            motor_running = true;
            if (gpio_get_level(TACKLE_SENSOR_GPIO) == 0) {
                parar_motores();
                lifes--;
                display.clear();
                display.showTextCentered(msg_hit);
                buzzer.beep(300);
                //vTaskDelay(pdMS_TO_TICKS(600));
                enter_state(STATE_TACKLE);
            }
        } else {
            if (motor_running) { motor_running = false; parar_motores(); }
        }

        switch (current_state) {

        // ══════════════════════════════════════════════════
        //  BOOT: Logo "DFND" scroll + blink centrado 3x
        // ══════════════════════════════════════════════════
        case STATE_BOOT:
            display.scrollText(msg_boot, 120);
            for (int i = 0; i < 3; i++) {
                display.showTextCentered(msg_boot);
                vTaskDelay(pdMS_TO_TICKS(300));
                display.clear();
                vTaskDelay(pdMS_TO_TICKS(200));
            }
            display.scrollText(msg_ready, 80);  // scroll "READY" completo
            enter_state(STATE_READY);
            break;


        // ══════════════════════════════════════════════════
        //  READY: scroll "READY" al entrar, luego parpadea "RDY"
        // ══════════════════════════════════════════════════
        case STATE_READY: {
            uint64_t cur_ms = esp_timer_get_time() / 1000;
            if (cur_ms - last_blink_time >= 600) {
                last_blink_time = cur_ms;
                out_of_range_blink = !out_of_range_blink;
                if (out_of_range_blink) display.showTextCentered("RDY");
                else                    display.clear();
            }
            if ((cur_ms - standby_enter_time) > 30000) {
                enter_state(STATE_SLEEP);
                break;
            }
            if (btn == BTN_A_SHORT) enter_state(STATE_PLAYER_SELECT);
            if (btn == BTN_B_SHORT) { level_game = 1; enter_state(STATE_LEVEL_SELECT); }
            if (btn == BTN_B_LONG)  { settings_sub_idx = 0; enter_state(STATE_SETTINGS); }
            vTaskDelay(pdMS_TO_TICKS(50));
            break;
        }


        // ══════════════════════════════════════════════════
        //  SLEEP: "ZZZ", solo BTN A despierta → READY
        // ══════════════════════════════════════════════════
        case STATE_SLEEP:
            buzzer.off();
            parar_motores();
            {
                button_press_t wake_btn = (button_press_t)display.scrollTextPoll(msg_zzz, 150);
                if (wake_btn == BTN_A_SHORT || wake_btn == BTN_B_SHORT)   
                    enter_state(STATE_READY);
            }
            break;

        // ══════════════════════════════════════════════════
        //  PLAYER SELECT: SOLO / P2 / P3
        // ══════════════════════════════════════════════════
        case STATE_PLAYER_SELECT: {
            const char* pm_names[] = {msg_solo, msg_p2, msg_p3};
            int pm_idx = (int)player_mode - 1;
            display.showTextCentered(pm_names[pm_idx]);
            vTaskDelay(pdMS_TO_TICKS(20));
            btn = check_button_press();
            if (btn == BTN_A_SHORT) {          // ciclar modos
                pm_idx = (pm_idx + 1) % 3;
                player_mode = (player_mode_t)(pm_idx + 1);
            }
            if (btn == BTN_B_SHORT) {          // confirmar → nivel
                level_game = 1;
                enter_state(STATE_LEVEL_SELECT);
            }
            if (btn == BTN_B_LONG) { settings_sub_idx = 0; enter_state(STATE_SETTINGS); }
            break;
        }

        // ══════════════════════════════════════════════════
        //  LEVEL SELECT: L1 / L2 / L3
        // ══════════════════════════════════════════════════
        case STATE_LEVEL_SELECT: {
            char lvl_buf[12];
            snprintf(lvl_buf, sizeof(lvl_buf), "L%d", level_game);
            display.showTextCentered(lvl_buf);
            vTaskDelay(pdMS_TO_TICKS(20));
            btn = check_button_press();
            if (btn == BTN_A_SHORT) {          // ciclar niveles
                level_game = (level_game % 3) + 1;
            }
            if (btn == BTN_B_SHORT) {          // confirmar → countdown
                current_velocity = GAME_VELOCITY_LEVELS[level_game - 1];
                enter_state(STATE_COUNTDOWN);
            }
            if (btn == BTN_A_LONG) enter_state(STATE_PLAYER_SELECT);
            break;
        }

        // ══════════════════════════════════════════════════
        //  COUNTDOWN: 5 → 4 → 3 → 2 → 1 (800 ms c/u)
        // ══════════════════════════════════════════════════
        case STATE_COUNTDOWN:
            for (int cnt = 5; cnt >= 1; cnt--) {
                char cnt_buf[12];
                snprintf(cnt_buf, sizeof(cnt_buf), "%d", cnt);
                display.showTextCentered(cnt_buf);
                if (g_sound_enabled) buzzer.beep(100);
                vTaskDelay(pdMS_TO_TICKS(800));
            }
            enter_state(STATE_START_ANIM);
            break;

        // ══════════════════════════════════════════════════
        //  START ANIM: "GO" → "START"
        // ══════════════════════════════════════════════════
        case STATE_START_ANIM:
            display.showTextCentered(msg_go);
            if (g_sound_enabled) buzzer.beep(200);
            vTaskDelay(pdMS_TO_TICKS(600));
            display.scrollText(msg_start, 80);
            score = 0; lifes = GAME_LIFES_START;
            last_point_time = esp_timer_get_time() / 1000;
            last_levelup_score = 0;
            display_msg_active = false;
            enter_state(STATE_GAME_RUNNING);
            break;

        // ══════════════════════════════════════════════════
        //  GAME RUNNING
        // ══════════════════════════════════════════════════
        case STATE_GAME_RUNNING: {
            // Botones durante el juego
            if (btn == BTN_A_SHORT || btn == BTN_B_SHORT) { enter_state(STATE_GAME_OVER); break; }
            if (btn == BTN_B_LONG)  { enter_state(STATE_SLEEP); break; }

            // Mensaje temporal en pantalla (HIT! etc.)
            if (display_msg_active && now > display_msg_end_ms) {
                display_msg_active = false;
                ShowNumber(score);
            }
            if (!display_msg_active) ShowNumber(score);

            // Sumar puntos
            if (now - last_point_time > SCORE_INTERVAL_US / 1000) {
                score += SCORE_INCREMENT;
                last_point_time = now;
                // Flash "HIT!"
                // display.clear();
                // display.showText(msg_hit, 0);
                display_msg_active = true;
                display_msg_end_ms = now + 400;
            }

            // Cámara + motores
            if (camera_processing()) {
                enter_state(STATE_OUT_OF_RANGE);
                break;
            }

            // Subir de nivel
            if (score > 0 && score % (SCORE_INCREMENT * 30) == 0 && score != last_levelup_score) {
                last_levelup_score = score;
                enter_state(STATE_LEVEL_UP);
            }
            break;
        }

        // ══════════════════════════════════════════════════
        //  OUT OF RANGE: "SRCH" parpadeante
        // ══════════════════════════════════════════════════
        case STATE_OUT_OF_RANGE: {
            if (btn == BTN_A_SHORT || btn == BTN_B_SHORT) { enter_state(STATE_GAME_OVER); break; }
            uint64_t cur_ms = pdTICKS_TO_MS(xTaskGetTickCount());
            if (cur_ms - last_blink_time >= 500) {
                out_of_range_blink = !out_of_range_blink;
                last_blink_time    = cur_ms;
                if (out_of_range_blink) { display.showTextCentered(msg_srch); if (g_sound_enabled) buzzer.on(); }
                else                    { display.clear();              buzzer.off(); }
            }
            if (!camera_processing()) {
                buzzer.off();
                enter_state(STATE_GAME_RUNNING);
            }
            break;
        }

        // ══════════════════════════════════════════════════
        //  LEVEL UP: "PWRUP"
        // ══════════════════════════════════════════════════
        case STATE_LEVEL_UP:
            display.scrollText(msg_pwrup, 80);
            current_velocity = std::min(100.0f, current_velocity + 3.0f);
            if (g_sound_enabled) buzzer.beep(LEVEL_UP_DISPLAY_TIME_MS);
            enter_state(STATE_GAME_RUNNING);
            break;

        // ══════════════════════════════════════════════════
        //  TACKLE: "BLOK" → vidas restantes
        // ══════════════════════════════════════════════════
        case STATE_TACKLE:
            vTaskDelay(pdMS_TO_TICKS(TACKLE_DISPLAY_TIME_MS));
            if (lifes > 0) {
                display.showLives(lifes, GAME_LIFES_START);
                vTaskDelay(pdMS_TO_TICKS(3000));
                enter_state(STATE_GAME_RUNNING);
            } else {
                enter_state(STATE_GAME_OVER);
            }
            break;

        // ══════════════════════════════════════════════════
        //  GAME OVER → FINAL → HI SCORE
        // ══════════════════════════════════════════════════
        case STATE_GAME_OVER:
            display.scrollText(msg_end, 100);
            if (g_sound_enabled) buzzer.beep(800);
            enter_state(STATE_FINAL_SCORE);
            break;

        case STATE_FINAL_SCORE:
            display.scrollText(msg_final, 100);
            vTaskDelay(pdMS_TO_TICKS(400));
            ShowNumber(score);
            vTaskDelay(pdMS_TO_TICKS(2500));
            enter_state(STATE_SHOW_HIGHSCORE);
            break;

        case STATE_SHOW_HIGHSCORE: {
            bool new_record_set = (score > high_nvs_score);
            if (new_record_set) {
                high_nvs_score = score;
                nvs_set_i32(my_handle, "miNumero", high_nvs_score);
                nvs_commit(my_handle);
            }
            display.scrollText(new_record_set ? msg_newrecord : msg_hiscore, 100);
            ShowNumber(high_nvs_score);
            vTaskDelay(pdMS_TO_TICKS(4000));
            enter_state((player_mode != PLAYER_SOLO) ? STATE_WINNER : STATE_PLAYER_SELECT);
            // (simplificado: solo hay un ganador en P2/P3, lógica real pendiente)
            break;
        }

        // ══════════════════════════════════════════════════
        //  WINNER / LOSER
        // ══════════════════════════════════════════════════
        case STATE_WINNER:
            display.scrollText(msg_winner, 100);
            vTaskDelay(pdMS_TO_TICKS(3000));
            enter_state(STATE_PLAYER_SELECT);
            break;

        case STATE_LOSER:
            display.scrollText(msg_loser, 100);
            vTaskDelay(pdMS_TO_TICKS(3000));
            enter_state(STATE_PLAYER_SELECT);
            break;

        // ══════════════════════════════════════════════════
        //  SETTINGS: SOUND → SURF → CLR (A short cicla, B short entra)
        // ══════════════════════════════════════════════════
        case STATE_SETTINGS: {
            const char* sub_names[] = {msg_sound, msg_floor, msg_clr};
            // scrollTextPoll desplaza el texto Y sondea botones cada frame
            btn = (button_press_t)display.scrollTextPoll(sub_names[settings_sub_idx], 80);
            if (btn == BTN_A_SHORT) {
                settings_sub_idx = (settings_sub_idx + 1) % 3;
            }
            if (btn == BTN_B_SHORT) {
                if (settings_sub_idx == 0) enter_state(STATE_SETTINGS_SOUND);
                else if (settings_sub_idx == 1) enter_state(STATE_SETTINGS_SURF);
                else enter_state(STATE_SETTINGS_CLR);
            }
            if (btn == BTN_A_LONG) enter_state(STATE_PLAYER_SELECT);
            break;
        }

        case STATE_SETTINGS_SOUND: {
            // Cicla: MUTE → V25 → V50 → V75 → V100
            const int vols[] = {0, 25, 50, 75, 100};
            int vi = 0;
            for (int i = 0; i < 5; i++) { if (vols[i] == g_volume) { vi = i; break; } }
            char vol_buf[8];
            if (g_volume == 0) snprintf(vol_buf, sizeof(vol_buf), "MUTE");
            else               snprintf(vol_buf, sizeof(vol_buf), "V%d", g_volume);
            display.showTextCentered(vol_buf);
            vTaskDelay(pdMS_TO_TICKS(20));
            btn = check_button_press();
            if (btn == BTN_A_SHORT) {
                vi = (vi + 1) % 5;
                g_volume = vols[vi];
                g_sound_enabled = (g_volume > 0);
            }
            if (btn == BTN_B_SHORT) {
                nvs_set_i32(my_handle, "sound",  g_sound_enabled ? 1 : 0);
                nvs_set_i32(my_handle, "volume", g_volume);
                nvs_commit(my_handle);
                enter_state(STATE_SETTINGS);
            }
            if (btn == BTN_A_LONG) enter_state(STATE_PLAYER_SELECT);
            break;
        }

        case STATE_SETTINGS_VOL:   // fusionado en SETTINGS_SOUND
            enter_state(STATE_SETTINGS);
            break;

        case STATE_SETTINGS_SURF:
            display.showTextCentered(g_is_carpet ? msg_carpet : msg_hard);
            vTaskDelay(pdMS_TO_TICKS(20));
            btn = check_button_press();
            if (btn == BTN_A_SHORT) {
                g_is_carpet = !g_is_carpet;
                g_is_hard   = !g_is_carpet;
            }
            if (btn == BTN_B_SHORT) {
                nvs_set_i32(my_handle, "surf", g_is_carpet ? 1 : 0);
                nvs_set_i32(my_handle, "hard", g_is_hard   ? 1 : 0);
                nvs_commit(my_handle);
                enter_state(STATE_SETTINGS);
            }
            if (btn == BTN_A_LONG) enter_state(STATE_PLAYER_SELECT);
            break;

        case STATE_SETTINGS_DIFF:  // fusionado en SETTINGS_SURF
            enter_state(STATE_SETTINGS);
            break;

        case STATE_SETTINGS_CLR: {
            // Primera pulsación B: muestra "DELETE". Segunda: borra.
            display.showTextCentered(clr_confirm_step ? msg_delete : msg_clr);
            vTaskDelay(pdMS_TO_TICKS(20));
            btn = check_button_press();
            if (btn == BTN_B_SHORT) {
                if (!clr_confirm_step) {
                    clr_confirm_step = true;
                } else {
                    high_nvs_score = 0;
                    nvs_set_i32(my_handle, "miNumero", 0);
                    nvs_commit(my_handle);
                    display.scrollText("CLEAR", 100);
                    enter_state(STATE_SETTINGS);
                }
            }
            if (btn == BTN_A_LONG) enter_state(STATE_SETTINGS);
            break;
        }

        // ══════════════════════════════════════════════════
        //  SISTEMA
        // ══════════════════════════════════════════════════
        case STATE_BATTERY_LOW:
            display.scrollText("BATT", 100);
            buzzer.beep(1000);
            stop_all_actions();
            esp_deep_sleep_start();
            break;

        case STATE_OFF:
            stop_all_actions();
            vTaskDelay(pdMS_TO_TICKS(100));
            break;
        }
    }
}

// =================================================================
//      app_main: Configuración inicial y creación de Tareas
// =================================================================
extern "C" void app_main(void) {
    gpio_set_direction(GPIO_NUM_2, GPIO_MODE_OUTPUT);
    gpio_set_direction((gpio_num_t)MRIGHT_A, GPIO_MODE_OUTPUT); gpio_set_level((gpio_num_t)MRIGHT_A, 0);
    gpio_set_direction((gpio_num_t)MRIGHT_B, GPIO_MODE_OUTPUT); gpio_set_level((gpio_num_t)MRIGHT_B, 0);
    gpio_set_direction((gpio_num_t)MLEFT_A, GPIO_MODE_OUTPUT); gpio_set_level((gpio_num_t)MLEFT_A, 0);
    gpio_set_direction((gpio_num_t)MLEFT_B, GPIO_MODE_OUTPUT); gpio_set_level((gpio_num_t)MLEFT_B, 0);

    ESP_LOGI(TAG, "Inicializando motores (PWM)...");
    setup_motors_pwm();
    parar_motores();

    ESP_LOGI(TAG, "Inicializando Botones y Bateria...");
    init_inputs();

    // Inicializar NVS
    ESP_LOGI(TAG, "Inicializando NVS...");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Formatear NVS si es necesario
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Abrir espacio de almacenamiento
    ESP_ERROR_CHECK(nvs_open("storage", NVS_READWRITE, &my_handle));

    // Leer valor de NVS
    ret = nvs_get_i32(my_handle, "miNumero", &high_nvs_score);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "Clave 'miNumero' no encontrada, inicializando a 0");
        high_nvs_score = 0;
        nvs_set_i32(my_handle, "miNumero", high_nvs_score);
        nvs_commit(my_handle);
    } else {
        ESP_ERROR_CHECK(ret); // cualquier otro error detiene la ejecución
    }

    // Leer ajustes guardados
    {
        int32_t tmp = 1;
        ret = nvs_get_i32(my_handle, "sound", &tmp);
        g_sound_enabled = (ret == ESP_OK) ? (tmp != 0) : true;

        tmp = 100;
        ret = nvs_get_i32(my_handle, "volume", &tmp);
        g_volume = (ret == ESP_OK) ? (int)tmp : 100;

        tmp = 0;
        ret = nvs_get_i32(my_handle, "surf", &tmp);
        g_is_carpet = (ret == ESP_OK) ? (tmp != 0) : false;

        tmp = 0;
        ret = nvs_get_i32(my_handle, "hard", &tmp);
        g_is_hard = (ret == ESP_OK) ? (tmp != 0) : false;
    }

    ESP_LOGI(TAG, "Inicializando Buzzer...");
    buzzer.init(); 
    buzzer.beep(500);
    
    ESP_LOGI(TAG, "Inicializando sensor de impacto (tackle)...");
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << 42); // GPIO42 - Impact Switch
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    gpio_config(&io_conf);
    ESP_LOGI(TAG, "Inicializando display Matrix 23x8 con 2x TM1640 [180º]...");
    display.begin(true, 0);
    display.setRotation180(true);
    display.setFramePollFn((MatrixDisplay23x8::frame_poll_fn_t)check_button_press);
    // El boot animation lo gestiona processing_task (STATE_BOOT)


    ESP_LOGI(TAG, "Inicializando cámara...");
    camera_config_t config;
    // ... tu configuración de cámara no cambia ...
    config.ledc_channel = LEDC_CHANNEL_4; config.ledc_timer = LEDC_TIMER_1;
    config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM; config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM; config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
    config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM; config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM; config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
    config.xclk_freq_hz = 20000000; config.frame_size = FRAME_SIZE_DETECCION; config.pixel_format = PIXFORMAT_DETECCION;
    config.grab_mode = CAMERA_GRAB_LATEST; config.fb_location = CAMERA_FB_IN_PSRAM;
    config.jpeg_quality = 4; config.fb_count = 2;

    if (esp_camera_init(&config) != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al iniciar la cámara"); return;
    }
    sensor = esp_camera_sensor_get();
    configurarSensorParaDeteccionRoja(sensor);

    camera_queue = xQueueCreate(1, sizeof(camera_fb_t *));
    if (!camera_queue) {
        ESP_LOGE(TAG, "Error al crear la cola"); return;
    }
    ESP_LOGI(TAG, "Creando tareas para los dos núcleos...");
    xTaskCreatePinnedToCore(camera_task, "Camera Task", 4096, NULL, 5, NULL, 1);
    xTaskCreatePinnedToCore(processing_task, "Processing Task", 4096, NULL, 5, NULL, 0);

    ESP_LOGI(TAG, "Configuración completada. Tareas en ejecución.");
}