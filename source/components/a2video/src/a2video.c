// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      a2video.c
//      Purpose :   An Apple II's picture, made from what a line fetches.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A line is 560 dots, each on or off. A television makes colours of them : four dots are one turn of its colour signal,
//      so which of each four are on is the colour, and there are 16.
//
//      A dot's colour is that of the four round it. If it is in a run of four that are on it is white, and in a run that are
//      off, black. So edges are sharp, and a thin line still has its colour. That is all in a table, by the seven dots round it
//      and where it is in the turn.
//
//      The double modes start 7 dots sooner on a real one, so their colours are a dot round from the others'. Here all start
//      in the same place, but have the right colours.
//
//      Text is never coloured, though a real one's is when there are graphics above it.
//

#include <string.h>
#include "a2video_module.h"

#define ROUND           (3)                                                         // Dots each side that can change a dot's colour

static const uint32_t colours[16] = {                                               // The four dots from the left are bits 0 to 3.
    0x000000,0xE31E60,0x604EBD,0xFF44FD,0x00A360,0x9C9C9C,0x14CFFD,0xD0C3FF,0x607203,0xFF6A3C,0x9C9C9C,0xFFA0D0,0x14F53C,0xD0DD8D,0x72FFD0,0xFFFFFF
};
static const uint32_t phosphors[PIC_MONITORS] = { 0xFFFFFF,0xFFFFFF,0x33FF55,0xFFB000 };

static uint32_t table[4][128];
static uint8_t glyphs[256][2][8];                                                   // [1] for the alternate ones. Bit 0 on the left
static int monitor = PIC_COLOUR;
static uint32_t ink = 0xFFFFFF;

int PICGetMonitor(void) { return monitor; }

void PICSetMonitor(int which) {
    monitor = which;ink = phosphors[which];
    for (int turn = 0;turn < 4;turn++) {
        for (int dots = 0;dots < 128;dots++) {
            int colour = 0;
            for (int i = 0;i < 4;i++) if ((dots >> (i + ROUND - 1)) & 1) colour |= 1 << ((turn + i - 1) & 3);
            for (int i = 0;i < 4;i++) {
                const int run = (dots >> i) & 15;
                if (run == 0 || run == 15) colour = run;
            }
            table[turn][dots] = (monitor == PIC_COLOUR) ? colours[colour] : ((dots >> ROUND) & 1) ? ink : 0;
        }
    }
}

static uint8_t _Reverse(uint8_t d) {                                                // Seven bits
    uint8_t r = 0;
    for (int i = 0;i < 7;i++) if (d & (1 << i)) r |= 0x40 >> i;
    return r;
}

/**
 * @brief      Work out all the characters. A II has 64, and the top two bits say if they are inverse or flash. A IIe's ROM has
 *             them all as they are shown, but those that flash.
 */
void PICSetCharacters(const uint8_t *rom,bool isIIe) {
    if (rom == NULL) return;
    for (int c = 0;c < 256;c++) {
        for (int row = 0;row < 8;row++) {
            for (int set = 0;set < 2;set++) {
                const bool flashes = c >= 0x40 && c < 0x80 && (set == 0 || !isIIe);
                uint8_t d;
                if (isIIe) d = ~rom[(flashes ? c - 0x40 : c) * 8 + row] & 0x7F;
                else d = _Reverse(rom[((c & 0x3F) | 0x40) * 8 + row]) ^ ((c < 0x80) ? 0x7F : 0);
                glyphs[c][set][row] = d;
            }
        }
    }
}

static inline uint8_t _Glyph(uint8_t c,int row,uint8_t kind) {
    const uint8_t d = glyphs[c][(kind & PIC_ALTERNATE) != 0][row];
    return ((kind & PIC_FLASHED) && (c & 0xC0) == 0x40 && !(kind & PIC_ALTERNATE)) ? d ^ 0x7F : d;
}

static inline uint32_t _Double(uint32_t d) {                                        // Seven bits to fourteen
    d = (d | (d << 4)) & 0x070F;d = (d | (d << 2)) & 0x1333;d = (d | (d << 1)) & 0x1555;
    return d | (d << 1);
}

void KEEPINRAM(PICMake)(uint32_t *to,const PICLINE *l) {
    uint8_t dots[ROUND + PIC_DOTS + ROUND + 1];                                     // On or off, with nothing each side
    memset(dots,0,ROUND);memset(dots + ROUND + PIC_DOTS,0,ROUND + 1);
    uint8_t *p = dots + ROUND;
    const int row = l->line & 7;
    uint32_t held = 0;                                                              // The last dot of the one before
    for (int c = 0;c < PIC_COLUMNS;c++) {
        const uint8_t m = l->main[c],a = l->aux[c],kind = l->kind[c];
        uint32_t bits;
        switch (kind & PIC_KIND) {
            case PIC_TEXT40:    bits = _Double(_Glyph(m,row,kind));break;
            case PIC_TEXT80:    bits = _Glyph(a,row,kind) | (_Glyph(m,row,kind) << 7);break;
            case PIC_HIRES:
                bits = _Double(m & 0x7F);
                if (m & 0x80) bits = ((bits << 1) | held) & 0x3FFF;                 // Half a pixel later
                break;
            case PIC_DHIRES:    bits = (a & 0x7F) | ((m & 0x7F) << 7);break;
            default: {                                                              // Blocks. The colour is repeated, in step with the turn.
                const int up = (row & 4) ? 4 : 0,turn = (c & 1) * 2;
                const uint32_t n = ((m >> up) & 15) * 0x11111;
                bits = (n >> turn) & 0x3FFF;
                if ((kind & PIC_KIND) == PIC_DLORES) {
                    uint32_t x = (a >> up) & 15;
                    x = (((x << 1) | (x >> 3)) & 15) * 0x11111;                     // The other memory's are a dot round.
                    bits = (bits & 0x3F80) | ((x >> turn) & 0x7F);
                }
            }
        }
        held = bits >> 13;
        for (int i = 0;i < 14;i++) *p++ = (bits >> i) & 1;
    }
    p = dots + ROUND;
    uint32_t round = p[0] << (ROUND + 1) | p[1] << (ROUND + 2) | p[2] << (ROUND + 3);
    for (int c = 0,x = 0;c < PIC_COLUMNS;c++) {
        const uint8_t kind = l->kind[c] & PIC_KIND;
        const int turn = (kind == PIC_DHIRES) ? 1 : 0;
        for (int i = 0;i < 14;i++,x++) {
            round = (round >> 1) | (p[x + ROUND] << 6);
            *to++ = (kind <= PIC_TEXT80) ? (p[x] ? ink : 0) : table[(x + turn) & 3][round & 127];
        }
    }
}
