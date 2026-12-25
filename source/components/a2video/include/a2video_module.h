// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      a2video_module.h
//      Purpose :   An Apple II's picture, made from what a line fetches.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "common_module.h"

#define PIC_COLUMNS     (40)
#define PIC_LINES       (192)
#define PIC_DOTS        (560)                                                       // Across, at 14MHz

enum { PIC_TEXT40,PIC_TEXT80,PIC_LORES,PIC_DLORES,PIC_HIRES,PIC_DHIRES };           // What a column is
#define PIC_KIND        (0x07)
#define PIC_ALTERNATE   (0x08)                                                      // The other characters, so none flash
#define PIC_FLASHED     (0x10)                                                      // Those that flash are the other way now

typedef struct {
    uint16_t line;                                                                  // 0 to 191
    uint8_t kind[PIC_COLUMNS];                                                      // PIC_xxx
    uint8_t main[PIC_COLUMNS],aux[PIC_COLUMNS];                                     // What was in memory. aux is for the last three
} PICLINE;

enum { PIC_COLOUR,PIC_WHITE,PIC_GREEN,PIC_AMBER,PIC_MONITORS };

void PICSetCharacters(const uint8_t *rom,bool isIIe);                               // 2K, or a IIe's 4K
void PICSetMonitor(int monitor);
int PICGetMonitor(void);
void PICMake(uint32_t *to,const PICLINE *l);                                        // PIC_DOTS colours, $RRGGBB
