#ifndef MESSAGES_H
#define MESSAGES_H
#include "MatrixDisplay23x8.h"

void ShowNumber(int num);
void show_messagge(const char* message);
void show_knight_rider(MatrixDisplay23x8 &display, uint64_t now);
void show_progressive_columns(MatrixDisplay23x8 &display, uint64_t now);

// Mensájes de estado del juego
extern const char* msg_boot;       // "DFND"
extern const char* msg_ready;      // "READY"
extern const char* msg_solo;       // "SOLO"
extern const char* msg_p2;         // "P2"
extern const char* msg_p3;         // "P3"
extern const char* msg_go;         // "GO"
extern const char* msg_start;      // "START"
extern const char* msg_srch;       // "SRCH"
extern const char* msg_hit;        // "HIT"
extern const char* msg_blok;       // "BLOK"
extern const char* msg_end;        // "END"
extern const char* msg_final;      // "FINAL"
extern const char* msg_winner;     // "WIN"
extern const char* msg_loser;      // "LOSE"
extern const char* msg_hiscore;    // "HI SCR"
extern const char* msg_newrecord;  // "RECORD"
extern const char* msg_settings;   // "SET"
extern const char* msg_sound;      // "SOUN"
extern const char* msg_floor;      // "FLOR"
extern const char* msg_carpet;     // "CARP"
extern const char* msg_normal;     // "NORM"
extern const char* msg_hard;       // "HARD"
extern const char* msg_clr;        // "CLR?"
extern const char* msg_pwrup;      // "PWRUP"
extern const char* msg_zzz;        // "ZZZ"
extern const char* msg_delete;     // "DELETE"
extern const char* msg_void;       // "VOID"
extern const char* hello;
extern const char* bye;

#endif
