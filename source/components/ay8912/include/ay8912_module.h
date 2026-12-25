// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ay8912_module.h
//      Purpose :   AY-3-8912 : three voices, noise and an envelope.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define AY_STEP_CLOCKS  (8)                                                         // Of its clock, in a step

typedef struct {
    uint8_t reg[16];
    int toneCount[3],noiseCount,envelopeCount;
    uint8_t tone;                                                                   // A bit for each voice, high or low
    bool noiseHalf;
    uint32_t noise;                                                                 // 17 bits
    int step;                                                                       // Of the envelope, 0 to 31, then 32 to 63 again and again
} AY8912;

void AYReset(AY8912 *y);
uint8_t AYMask(int reg);                                                            // The bits that a register has
void AYWrite(AY8912 *y,int reg,uint8_t d);
float AYRun(AY8912 *y,int steps);                                                   // The average level in some steps, 0 to 1
