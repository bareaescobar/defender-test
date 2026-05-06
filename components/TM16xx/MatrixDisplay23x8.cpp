/*
MatrixDisplay23x8.cpp - Implementation for 23x8 LED Matrix Display

This manages two TM1640 chips controlling a combined display
*/

#include "MatrixDisplay23x8.h"
#include "esp_log.h"
#include <string.h>
#include <algorithm>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "MatrixDisplay";

struct MatrixFontChar {
    uint8_t width;
    uint8_t cols[5];
};

static const MatrixFontChar font[] = {
    { 3, { 0x7E, 0x81, 0x7E, 0x00, 0x00 } }, // 0
    { 3, { 0x80, 0xFF, 0x82, 0x00, 0x00 } }, // 1
    { 3, { 0x8E, 0x91, 0xE2, 0x00, 0x00 } }, // 2
    { 3, { 0x77, 0x89, 0x41, 0x00, 0x00 } }, // 3
    { 3, { 0xFE, 0x08, 0x0F, 0x00, 0x00 } }, // 4
    { 3, { 0xF1, 0x89, 0xCF, 0x00, 0x00 } }, // 5
    { 3, { 0x72, 0x89, 0x7E, 0x00, 0x00 } }, // 6
    { 3, { 0x0F, 0xF1, 0x01, 0x00, 0x00 } }, // 7
    { 3, { 0x76, 0x89, 0x76, 0x00, 0x00 } }, // 8
    { 3, { 0x7E, 0x89, 0x46, 0x00, 0x00 } }, // 9
    { 3, { 0x00, 0x00, 0x00, 0x00, 0x00 } }, // space
    { 3, { 0xFE, 0x09, 0xFE, 0x00, 0x00 } }, // A
    { 3, { 0x76, 0x89, 0xFF, 0x00, 0x00 } }, // B
    { 3, { 0x81, 0x81, 0x7E, 0x00, 0x00 } }, // C
    { 3, { 0x7E, 0x81, 0xFF, 0x00, 0x00 } }, // D
    { 3, { 0x81, 0x89, 0xFF, 0x00, 0x00 } }, // E
    { 3, { 0x01, 0x09, 0xFF, 0x00, 0x00 } }, // F
    { 4, { 0x7A, 0x89, 0x81, 0x7E, 0x00 } }, // G
    { 3, { 0xFF, 0x08, 0xFF, 0x00, 0x00 } }, // H
    { 3, { 0x81, 0xFF, 0x81, 0x00, 0x00 } }, // I
    { 3, { 0xFF, 0x80, 0xE0, 0x00, 0x00 } }, // J
    { 3, { 0xF7, 0x08, 0xFF, 0x00, 0x00 } }, // K
    { 3, { 0x80, 0x80, 0xFF, 0x00, 0x00 } }, // L
    { 5, { 0xFF, 0x02, 0x04, 0x02, 0xFF } }, // M
    { 4, { 0xFF, 0x08, 0x04, 0xFF, 0x00 } }, // N
    { 3, { 0x7E, 0x81, 0x7E, 0x00, 0x00 } }, // O
    { 3, { 0x06, 0x09, 0xFF, 0x00, 0x00 } }, // P
    { 5, { 0x80, 0x7E, 0xA1, 0x81, 0x7E } }, // Q
    { 3, { 0xF6, 0x09, 0xFF, 0x00, 0x00 } }, // R
    { 4, { 0x62, 0x91, 0x89, 0x46, 0x00 } }, // S
    { 3, { 0x01, 0xFF, 0x01, 0x00, 0x00 } }, // T
    { 3, { 0xFF, 0x80, 0xFF, 0x00, 0x00 } }, // U
    { 3, { 0x7F, 0x80, 0x7F, 0x00, 0x00 } }, // V
    { 5, { 0xFF, 0x40, 0x20, 0x40, 0xFF } }, // W
    { 3, { 0xE7, 0x18, 0xE7, 0x00, 0x00 } }, // X
    { 3, { 0x07, 0xF8, 0x07, 0x00, 0x00 } }, // Y
    { 3, { 0x87, 0x89, 0xF1, 0x00, 0x00 } }, // Z
    { 2, { 0x00, 0x80, 0x00, 0x00, 0x00 } }, // .
    { 2, { 0x00, 0x24, 0x00, 0x00, 0x00 } }, // :
    { 3, { 0x10, 0x38, 0x10, 0x00, 0x00 } }, // +
    { 3, { 0x10, 0x10, 0x10, 0x00, 0x00 } }, // -
    { 4, { 0x06, 0x09, 0xB1, 0x02, 0x00 } }, // ?
    { 3, { 0x28, 0x28, 0x28, 0x00, 0x00 } }, // =
    { 4, { 0x06, 0x08, 0x10, 0x60, 0x00 } }, // /
};

MatrixDisplay23x8::MatrixDisplay23x8(uint8_t dataPin1, uint8_t clockPin1, 
                                     uint8_t dataPin2, uint8_t clockPin2) {
    _dataPin1 = dataPin1;
    _clockPin1 = clockPin1;
    _dataPin2 = dataPin2;
    _clockPin2 = clockPin2;
    _intensity = 4;
    
    // Create TM1640 modules
    // Each TM1640 can handle up to 16 columns (grids) x 8 rows (segments)
    // Initialize both with max capacity (16) for proper chip initialization
    // module1 will use columns 0-11 (12 used), module2 will use columns 0-10 (11 used)
    module1 = new TM1640(_dataPin1, _clockPin1, 16);
    module2 = new TM1640(_dataPin2, _clockPin2, 16);
    
    // Create matrix wrappers with actual columns used
    matrix1 = new TM16xxMatrix(module1, 12, 8);
    matrix2 = new TM16xxMatrix(module2, 11, 8);
    
    memset(displayBuffer, 0, sizeof(displayBuffer));
    _rotate180 = false;
    _framePollFn = nullptr;
}

MatrixDisplay23x8::~MatrixDisplay23x8() {
    delete matrix1;
    delete matrix2;
    // Note: Not deleting module1/module2 to avoid virtual destructor warning
    // delete module1;
    // delete module2;
}

void MatrixDisplay23x8::begin(bool activateDisplay, uint8_t intensity) {
    _intensity = intensity;
    
    module1->setupDisplay(activateDisplay, intensity);
    module2->setupDisplay(activateDisplay, intensity);
    
    clear();
    ESP_LOGI(TAG, "MatrixDisplay23x8 initialized (2x TM1640)");
}

static uint8_t reverseBits(uint8_t b) {
    b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
    b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
    b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
    return b;
}

void MatrixDisplay23x8::setRotation180(bool rotate) {
    _rotate180 = rotate;
    ESP_LOGI(TAG, "Rotation180 set to: %d", rotate);
}

void MatrixDisplay23x8::clear() {
    memset(displayBuffer, 0, sizeof(displayBuffer));
    update();
}

void MatrixDisplay23x8::setBrightness(uint8_t intensity) {
    _intensity = intensity;
    module1->setupDisplay(true, intensity);
    module2->setupDisplay(true, intensity);
}

void MatrixDisplay23x8::setPixel(int x, int y, bool on) {
    if (x < 0 || x >= 23 || y < 0 || y >= 8) return;
    
    if (on) {
        displayBuffer[x] |= (1 << y);
    } else {
        displayBuffer[x] &= ~(1 << y);
    }
}

bool MatrixDisplay23x8::getPixel(int x, int y) {
    if (x < 0 || x >= 23 || y < 0 || y >= 8) return false;
    return (displayBuffer[x] & (1 << y)) != 0;
}

void MatrixDisplay23x8::setColumn(int x, uint8_t pixels) {
    if (x < 0 || x >= 23) return;
    
    displayBuffer[x] = pixels;
}

void MatrixDisplay23x8::update() {
    for (int x = 0; x < 23; x++) {
        // Only invert bits vertically when rotated 180; keep column order unchanged
        uint8_t hw_pixels = _rotate180 ? reverseBits(displayBuffer[x]) : displayBuffer[x];
        if (x < 12) {
            matrix1->setColumn(x, hw_pixels);
        } else {
            matrix2->setColumn(x - 12, hw_pixels);
        }
    }
}

// Helper function to get character index in font array
static int getCharIndex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c == ' ') return 10;
    if (c >= 'A' && c <= 'Z') return 11 + (c - 'A');
    if (c >= 'a' && c <= 'z') return 11 + (c - 'a'); // Treat lowercase as uppercase
    if (c == '.') return 37;
    if (c == ':') return 38;
    if (c == '+') return 39;
    if (c == '-') return 40;
    if (c == '?') return 41;
    if (c == '=') return 42;
    if (c == '/') return 43;
    return 10; // Default to space
}

void MatrixDisplay23x8::drawChar5x7(char c, int x) {
    int idx = getCharIndex(c);
    int width = font[idx].width;
    for (int col = 0; col < width && (x + col) < 23; col++) {
        setColumn(x + col, font[idx].cols[col]);
    }
}

int MatrixDisplay23x8::getCharWidth(char c) {
    int idx = getCharIndex(c);
    return font[idx].width;
}

void MatrixDisplay23x8::showNumber(int num) {
    clear();
    
    if (num < 0) num = 0;
    if (num > 9999) num = 9999;
    
    // Convert to string
    char buffer[5];
    snprintf(buffer, sizeof(buffer), "%4d", num);
    
    // Calculate total width
    int totalnum = 1;
    if (num > 9) totalnum+=1;
    if (num > 99) totalnum+=1;
    if (num > 999) totalnum+=1;
    
    // Calculate centered position
    int totalWidth = 0;
    for (int i = 0; i < totalnum; i++) {
        totalWidth += getCharWidth(buffer[i]);
    }
    int startX = (23 - totalWidth) / 2;
    if (startX < 0) startX = 0;
    
    // Draw from left to right
    int x = startX;
    for (int i = 3; i >= 0; i--) {
        if (buffer[i] != ' ') {
            drawChar5x7(buffer[i], x);
        }
        x += getCharWidth(buffer[i]);
    }
    update();
}

void MatrixDisplay23x8::showCharAt(char c, int x) {
    drawChar5x7(c, x);
    update();
}

void MatrixDisplay23x8::showText(const char* text, int scrollDelay) {
    if (scrollDelay > 0) {
        scrollText(text, scrollDelay);
    } else {
        clear();
        int x = 0;
        for (int i = 0; text[i] != '\0' && x < 23; i++) {
            drawChar5x7(text[i], x);
            x += getCharWidth(text[i]);
        }
        update();
    }
}

void MatrixDisplay23x8::showLives(int lives, int maxLives) {
    // Filled heart (5 cols x 7 rows, bit0 = top row)
    // Row pattern:
    //  . X . X .   row 0
    //  X X X X X   rows 1-3
    //  . X X X .   row 4
    //  . . X . .   row 5
    static const uint8_t heart_full[5]  = {0x0E, 0x1F, 0x3E, 0x1F, 0x0E};
    // Empty heart outline
    //  . X . X .   row 0
    //  X . X . X   row 1
    //  X . . . X   rows 2-3
    //  . X . X .   row 4
    //  . . X . .   row 5
    static const uint8_t heart_empty[5] = {0x0E, 0x11, 0x22, 0x11, 0x0E};

    // Each heart: 5 cols + 1 col spacing; last heart has no trailing space
    int totalWidth = maxLives * 5 + (maxLives - 1) * 1;
    int startX = (23 - totalWidth) / 2;
    if (startX < 0) startX = 0;

    clear();
    for (int h = 0; h < maxLives; h++) {
        int x = startX + h * 6;
        const uint8_t *pattern = (h < lives) ? heart_full : heart_empty;
        for (int col = 0; col < 5 && (x + col) < 23; col++) {
            setColumn(x + col, pattern[col]);
        }
    }
    update();
}

void MatrixDisplay23x8::showTextCentered(const char* text) {
    int totalWidth = 0;
    for (int i = 0; text[i] != '\0'; i++) {
        totalWidth += getCharWidth(text[i]);
    }
    
    int startX = (23 - totalWidth) / 2;
    if (startX < 0) startX = 0;
    clear();
    
    int x = startX + totalWidth;
    // Draw characters from left to right
    for (int i = 0; text[i] != '\0'; i++) {
        x -= getCharWidth(text[i]);
        drawChar5x7(text[i], x);
    }
    update();
}

void MatrixDisplay23x8::setFramePollFn(frame_poll_fn_t fn) {
    _framePollFn = fn;
}

int MatrixDisplay23x8::scrollTextPoll(const char* text, int delayMs) {
    int textWidth = 0;
    int textLen = 0;
    for (int i = 0; text[i] != '\0'; i++) {
        textWidth += getCharWidth(text[i]);
        textLen++;
    }

    for (int offset = -textWidth; offset < 23; offset++) {
        clear();
        int x = offset;
        for (int i = textLen - 1; i >= 0; i--) {
            if (x < 23 && x + getCharWidth(text[i]) > 0) {
                drawChar5x7(text[i], x);
            }
            x += getCharWidth(text[i]);
        }
        update();
        vTaskDelay(pdMS_TO_TICKS(delayMs));
        if (_framePollFn) {
            int res = _framePollFn();
            if (res != 0) return res;
        }
    }
    return 0;
}

void MatrixDisplay23x8::scrollText(const char* text, int delayMs) {
    // Calculate text width
    int textWidth = 0;
    int textlen = 0;
    for (int i = 0; text[i] != '\0'; i++) {
        textWidth += getCharWidth(text[i]);
        textlen++;
    }

    // Scroll from left to right
    for (int offset = -textWidth; offset < 23; offset++) {
        clear();
        int x = offset;
        for (int i = textlen - 1; i >= 0; i--) {
            if (x < 23 && x + getCharWidth(text[i]) > 0) {
                drawChar5x7(text[i], x);
            }
            x += getCharWidth(text[i]);
        }
        update();
        vTaskDelay(pdMS_TO_TICKS(delayMs));
    }
}

// Knight Rider animation
static int knight_pos = 0;
static int knight_dir = 1;
static uint64_t last_knight_time = 0;

void MatrixDisplay23x8::knightRider(uint64_t now) {
    if (now - last_knight_time > 80) {
        last_knight_time = now;
        
        clear();
        
        // Draw moving dot with trail
        for (int i = -2; i <= 2; i++) {
            int pos = knight_pos + i;
            if (pos >= 0 && pos < 23) {
                // uint8_t brightness = (2 - abs(i)) * 40; // Currently unused
                setColumn(pos, 0xFF >> (5 - (2 - abs(i))));
            }
        }
        update();
        
        knight_pos += knight_dir;
        
        if (knight_pos >= 22) {
            knight_pos = 22;
            knight_dir = -1;
        } else if (knight_pos <= 0) {
            knight_pos = 0;
            knight_dir = 1;
        }
    }
}

// Progressive columns animation
static int prog_col = 0;
static bool prog_on = false;
static uint64_t last_prog_time = 0;

void MatrixDisplay23x8::progressiveColumns(uint64_t now) {
    if (now - last_prog_time > 150) {  // 150ms delay
        last_prog_time = now;
        
        if (prog_on) {
            // Apagar la columna actual
            clear();
            prog_on = false;
        } else {
            // Encender la columna con N LEDs (cíclico: 1-8 LEDs)
            clear();
            int num_leds = (prog_col % 8) + 1;  // Cicla de 1 a 8 LEDs
            
            // Crear patrón: encender desde abajo hacia arriba
            uint8_t pattern = 0;
            for (int i = 0; i < num_leds; i++) {
                pattern |= (1 << i);
            }
            
            setColumn(prog_col, pattern);
            prog_on = true;
            
            // Avanzar a la siguiente columna
            prog_col++;
            if (prog_col >= 23) {  // Recorrer todas las 23 columnas
                prog_col = 0;
            }
        }
        update();
    }
}
