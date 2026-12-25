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
//

#include <stdlib.h>
#include <string.h>
#include "apple2.h"
#include "apple2_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define NO_DISK_FRAMES  (180)                                                       // A IIc has looked for a disk by now.
#define READY_FRAMES    (240)                                                       // It is at the prompt by now.

static volatile bool resetWanted = false;
static char *toType = NULL;
static int waitFrames = 0,sinceRestart = 0;

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (isDown && MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) { resetWanted |= isDown;return; }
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

void INPRestart(void) { free(toType);toType = NULL;sinceRestart = 0;A2Reset(); }

void INPFrame(void) {
    if (++sinceRestart == NO_DISK_FRAMES && apple2.model == MODEL_IIC && DSKWhere(0)[0] == '\0') A2PressReset(); // It goes to BASIC.
    if (toType == NULL || ++waitFrames < READY_FRAMES) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
