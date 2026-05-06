#include "input.h"
#include "config.h"
#include "driver/adc.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_timer.h"

adc_oneshot_unit_handle_t adc1_handle;

void init_inputs(){
    // --- Inicializar ADC1 para batería ---
    adc_oneshot_unit_init_cfg_t init_config1 = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config1, &adc1_handle));

    adc_oneshot_chan_cfg_t chan_config1 = {
        .atten = MY_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, MY_ADC1_CHAN, &chan_config1));

    // --- Configurar botones digitales (GPIO 19 y 20) ---
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << 19) | (1ULL << 20);
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;  // Habilitar pull-up interno
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    gpio_config(&io_conf);
}

int check_battery() {
    int val=0;
    int suma=0;
    int buffer=10;
    int rtop=200; // 200k
    int rbottom=100; // 100k
    
    for (int i = 0 ;i <buffer; i++){
        if (adc_oneshot_read(adc1_handle, MY_ADC1_CHAN, &val) == ESP_OK) {
            suma += val;
        }
        else {
            return 0;
        }
    }

    //V_in = V_adc * (rtop + rbottom) / rbottom
    suma = suma / buffer;
    float V_adc = (suma / 4095.0) * 3.3;
    float V_in = V_adc * (rtop + rbottom) / rbottom;
    int Vbat = (int)(V_in * 1000); // en mV
    Vbat = Vbat + 500; // V_diodo proteccion
    return Vbat;
}



button_t check_buttons() {
    static int select_count = 0;
    static int start_count = 0;
    
    // Leer estado de los botones (activos en LOW con pull-up)
    bool select_pressed = (gpio_get_level(BUTTON_SELECT_GPIO) == 0);
    bool start_pressed = (gpio_get_level(BUTTON_START_GPIO) == 0);
    
    // Debounce para botón SELECT
    if (select_pressed) {
        select_count++;
    } else {
        select_count = 0;
    }
    
    // Debounce para botón START
    if (start_pressed) {
        start_count++;
    } else {
        start_count = 0;
    }
    
    // Retornar botón presionado (con prioridad a SELECT)
    if (select_count >= BUTTON_DEBOUNCE_COUNT) {
        return BUTTON_SELECT;
    }
    if (start_count >= BUTTON_DEBOUNCE_COUNT) {
        return BUTTON_START;
    }
    
    return BUTTON_NONE;
}

// Detección de pulsación corta y larga sin bloqueo
button_press_t check_button_press() {
    static uint64_t a_press_start = 0;
    static uint64_t b_press_start = 0;
    static bool a_prev         = false;
    static bool b_prev         = false;
    static bool a_long_fired   = false;
    static bool b_long_fired   = false;

    const uint64_t LONG_PRESS_MS = 800;

    uint64_t now = esp_timer_get_time() / 1000;  // ms
    bool a = (gpio_get_level(BUTTON_SELECT_GPIO) == 0);
    bool b = (gpio_get_level(BUTTON_START_GPIO)  == 0);

    button_press_t result = BTN_NONE;

    // --- BTN A (SELECT) ---
    if (a && !a_prev) {                             // flanco de subida
        a_press_start  = now;
        a_long_fired   = false;
    }
    if (a && !a_long_fired && (now - a_press_start) >= LONG_PRESS_MS) {
        a_long_fired = true;
        result = BTN_A_LONG;
    }
    if (!a && a_prev && !a_long_fired) {            // flanco de bajada sin larga
        result = BTN_A_SHORT;
    }
    a_prev = a;

    // --- BTN B (START) ---
    if (b && !b_prev) {
        b_press_start = now;
        b_long_fired  = false;
    }
    if (b && !b_long_fired && (now - b_press_start) >= LONG_PRESS_MS) {
        b_long_fired = true;
        if (result == BTN_NONE) result = BTN_B_LONG;
    }
    if (!b && b_prev && !b_long_fired) {
        if (result == BTN_NONE) result = BTN_B_SHORT;
    }
    b_prev = b;

    return result;
}