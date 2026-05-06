/*
MatrixDisplay23x8.h - Display Matrix 23x8 with 2 TM1640 chips

This class manages a 23x8 LED matrix display using two TM1640 chips.
Configuration: Two TM1640 chips controlling a combined matrix display.

Made for ESP-CAM-F3 project
*/

#ifndef MATRIXDISPLAY23X8_H
#define MATRIXDISPLAY23X8_H

#include "TM1640.h"
#include "TM16xxMatrix.h"
#include <stdint.h>

// Font data is defined in the implementation file and supports variable widths.
class MatrixDisplay23x8 {
public:
    MatrixDisplay23x8(uint8_t dataPin1, uint8_t clockPin1, uint8_t dataPin2, uint8_t clockPin2);
    ~MatrixDisplay23x8();
    
    void begin(bool activateDisplay = true, uint8_t intensity = 4);
    void clear();
    void setBrightness(uint8_t intensity); // 0-7
    
    // Display functions
    void showNumber(int num);  // Show a number (0-9999)
    void showText(const char* text, int scrollDelay = 0); // Show text, optional scroll
    void showTextCentered(const char* text); // Show text centered on the 23-col display
    void showLives(int lives, int maxLives);  // Show filled/empty hearts for lives
    void showCharAt(char c, int x); // Show character at position x
    
    // Rotation
    void setRotation180(bool rotate); // Rotate display 180 degrees

    // Low level functions
    void setPixel(int x, int y, bool on);
    bool getPixel(int x, int y);
    void setColumn(int x, uint8_t pixels);
    void update(); // Write buffer to display
    
    // Animation helpers
    void scrollText(const char* text, int delayMs = 100);
    // Like scrollText but calls pollFn() between frames; returns first non-zero result (button press)
    // Register the poll function once with setFramePollFn() before calling scrollTextPoll()
    typedef int (*frame_poll_fn_t)();
    void setFramePollFn(frame_poll_fn_t fn);
    int  scrollTextPoll(const char* text, int delayMs = 100); // returns polled value or 0
    void knightRider(uint64_t now); // Knight rider animation
    void progressiveColumns(uint64_t now); // Progressive columns animation for standby
    
private:
    TM1640 *module1;
    TM1640 *module2;
    TM16xxMatrix *matrix1;
    TM16xxMatrix *matrix2;
    
    uint8_t _dataPin1, _clockPin1;
    uint8_t _dataPin2, _clockPin2;
    uint8_t _intensity;
    bool _rotate180;
    frame_poll_fn_t _framePollFn;
    
    // Buffer for the entire display
    uint8_t displayBuffer[23];
    
    void drawChar5x7(char c, int x);
    int getCharWidth(char c);
};

#endif // MATRIXDISPLAY23X8_H
