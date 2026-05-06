#include "messages.h"
#include "MatrixDisplay23x8.h"
#include "config.h"

extern MatrixDisplay23x8 display;

void show_messagge(const char* message) {
    display.scrollText(message, 100);
}

void ShowNumber(int num) {
    display.showNumber(num);
}

void show_knight_rider(MatrixDisplay23x8 &display, uint64_t now) {
    display.knightRider(now);
}

void show_progressive_columns(MatrixDisplay23x8 &display, uint64_t now) {
    display.progressiveColumns(now);
}

// Mensajes del juego
const char* msg_boot      = "DFNR";
const char* msg_ready     = "READY";
const char* msg_solo      = "SOLO";
const char* msg_p2        = "P2";
const char* msg_p3        = "P3";
const char* msg_go        = "GO";
const char* msg_start     = "START";
const char* msg_srch      = "SRCH";
const char* msg_hit       = "HIT";
const char* msg_blok      = "BLOK";
const char* msg_end       = "END";
const char* msg_final     = "FINAL";
const char* msg_winner    = "WIN";
const char* msg_loser     = "LOSE";
const char* msg_hiscore   = "HI SCR";
const char* msg_newrecord = "RECORD";
const char* msg_settings  = "SET";
const char* msg_sound     = "SOUND";
const char* msg_floor     = "FLOOR";
const char* msg_carpet    = "CARPET";
const char* msg_normal    = "NORM";
const char* msg_hard      = "HARD";
const char* msg_clr       = "CLR HI";
const char* msg_pwrup     = "PWRUP";
const char* msg_zzz       = "ZZZ";
const char* msg_delete    = "DELETE";
const char* msg_void      = "VOID";
const char* hello         = "HELLO";
const char* bye           = "BYE";
