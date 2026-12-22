#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void boardInit(void);
void displayInit(void);
void boardAudioCodecInit(void);
void boardBacklight(bool);
bool touchOverlayVisible(void);
void touchDrawOverlay(uint16_t*,int);
void padStart(void);
uint16_t readPad(bool menu);
void cabinet_frame_done(void);
#ifdef __cplusplus
}
#endif
