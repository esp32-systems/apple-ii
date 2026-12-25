// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ay8912.c
//      Purpose :   AY-3-8912 : three voices, noise and an envelope.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From atariste's ym2149.c. That chip's envelope has 32 levels, and this one's has 16, each for twice as long.
//
//      It is counted in steps of 8 of its clocks : at the Oric's 1MHz, 125,000 a second. A voice turns over each time
//      its period has gone by, noise shifts each two of its period, and the envelope moves on 1 of 16 levels in each
//      two of its own.
//
//      The levels are about 3dB apart, and are those measured from chips by others, as the NABU's has them. The I/O
//      port is the machine's.
//

#include <string.h>
#include "common_module.h"
#include "ay8912_module.h"

static const float levels[16] = {                                                   // Of 1
    0.0f,0.0137f,0.0205f,0.0291f,0.0423f,0.0618f,0.0847f,0.1369f,0.1691f,0.2647f,0.3527f,0.4499f,0.5704f,0.6873f,0.8482f,1.0f
};

void AYReset(AY8912 *y) {
    memset(y,0,sizeof(*y));
    y->reg[7] = 0xFF;
    y->noise = 1;
}

uint8_t AYMask(int reg) {
    static const uint8_t masks[16] = { 0xFF,15,0xFF,15,0xFF,15,31,0xFF,31,31,31,0xFF,0xFF,15,0xFF,0xFF };
    return masks[reg & 15];
}

void AYWrite(AY8912 *y,int reg,uint8_t d) {
    y->reg[reg] = d & AYMask(reg);
    if (reg == 13) { y->step = 0;y->envelopeCount = 0; }                            // It starts again, even if it is the same.
}

/**
 * @brief      The envelope's level now, from its shape : bit 3 continue, 2 attack, 1 alternate, 0 hold.
 */
static int _Envelope(const AY8912 *y) {
    const int shape = y->reg[13],at = y->step & 31;
    bool up = (shape & 4) != 0;
    if (y->step >= 32) {
        if (!(shape & 8)) return 0;
        if (shape & 1) return (up != ((shape & 2) != 0)) ? 15 : 0;                  // Held
        if ((shape & 2) && (y->step & 32)) up = !up;
    }
    return (up ? at : 31 - at) >> 1;
}

float KEEPINRAM(AYRun)(AY8912 *y,int steps) {
    const uint8_t *r = y->reg;
    int period[3];
    for (int i = 0;i < 3;i++) { period[i] = r[i * 2] | (r[i * 2 + 1] << 8);if (period[i] == 0) period[i] = 1; }
    const int noisePeriod = r[6] ? r[6] : 1;
    const int envelopePeriod = (r[11] | r[12]) ? r[11] | (r[12] << 8) : 1;
    const bool usesEnvelope = ((r[8] | r[9] | r[10]) & 16) != 0;
    float fixed[3],total = 0.0f;
    for (int i = 0;i < 3;i++) fixed[i] = levels[r[8 + i] & 15];
    for (int n = 0;n < steps;n++) {
        for (int i = 0;i < 3;i++) if (++y->toneCount[i] >= period[i]) { y->toneCount[i] = 0;y->tone ^= 1 << i; }
        if (++y->noiseCount >= noisePeriod) {
            y->noiseCount = 0;y->noiseHalf = !y->noiseHalf;
            if (y->noiseHalf) y->noise = (y->noise >> 1) | (((y->noise ^ (y->noise >> 3)) & 1) << 16);
        }
        if (++y->envelopeCount >= envelopePeriod) {
            y->envelopeCount = 0;
            if (++y->step >= 128) y->step = 64;                                     // (Even, so it still alternates.)
        }
        const float envelope = usesEnvelope ? levels[_Envelope(y)] : 0.0f;
        const int on = (y->tone | r[7]) & (((y->noise & 1) ? 7 : 0) | (r[7] >> 3)) & 7;
        for (int i = 0;i < 3;i++) if (on & (1 << i)) total += (r[8 + i] & 16) ? envelope : fixed[i];
    }
    return (steps == 0) ? 0.0f : total / (3 * steps);                               // (There are three voices.)
}
