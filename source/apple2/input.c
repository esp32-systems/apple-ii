// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The keys that are the emulator's, and typing.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen    The menu
//      Ctrl-Escape     Restart
//      Ctrl-F12        Turbo, on or off
//

#include <stdlib.h>
#include <string.h>
#include "apple2.h"
#include "apple2_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define READY_FRAMES    (240)                                                       // It is at the prompt by now.

static volatile bool turboWanted = false,resetWanted = false;
static char *toType = NULL;
static int waitFrames = 0;

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (isDown && MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    if (isDown) DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) { resetWanted |= isDown;return; }
    if (code == KEY_F12 && (modifiers & CTRL)) { turboWanted |= isDown;return; }
    KEYPressed(code,modifiers,isDown);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    waitFrames = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) { free(toType);toType = NULL;A2Reset(); }

void INPFrame(void) {
    if (toType == NULL || ++waitFrames < READY_FRAMES) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

/**
 * @brief      What the mouse has done, for the IIc. A step of it is half of one of the PC's.
 */
static void _Mouse(void) {
    static int32_t lastX = 0,lastY = 0;
    static bool wasMouse = false;
    int32_t x,y,buttons = 0;
    if (!HIDGetMouseMovement(&x,&y)) return;
    if (!wasMouse) { wasMouse = true;lastX = x;lastY = y; }
    A2MoveMouse((x - lastX) / 2,(y - lastY) / 2);
    lastX += (x - lastX) / 2 * 2;lastY += (y - lastY) / 2 * 2;
    HIDGetMouseStatus(NULL,NULL,&buttons);
    A2SetMouseButton(buttons & 1);
}

void INPUpdate(void) {
    _Mouse();
    if (turboWanted) { turboWanted = false;A2SetTurbo(!A2GetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
