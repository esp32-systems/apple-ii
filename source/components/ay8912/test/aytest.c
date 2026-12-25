// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      aytest.c
//      Purpose :   Tests the AY-3-8912 : frequencies, levels and envelopes.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <math.h>
#include <stdio.h>
#include "ay8912_module.h"

#define SECOND          (1000000 / AY_STEP_CLOCKS)                                  // Steps, at 1MHz

static int failed = 0;
static void _Check(const char *what,double got,double wanted,double within) {
    const bool ok = fabs(got - wanted) <= within;
    printf("%-50s %8.2f, should be %8.2f  %s\n",what,got,wanted,ok ? "ok" : "WRONG");
    if (!ok) failed++;
}

static AY8912 y;

/**
 * @return     How many times a second the level goes up past a half of its most.
 */
static double _Frequency(float middle) {
    int ups = 0;
    float last = AYRun(&y,1);
    for (int i = 0;i < SECOND * 4;i++) { const float l = AYRun(&y,1);if (last < middle && l >= middle) ups++;last = l; }
    return ups / 4.0;
}

int main(void) {
    AYReset(&y);
    AYWrite(&y,7,0x3E);AYWrite(&y,8,15);
    AYWrite(&y,0,71);
    _Check("Period 71 : A",_Frequency(0.1f),1000000.0 / 16 / 71,1);
    AYWrite(&y,0,0);AYWrite(&y,1,1);
    _Check("Period 256",_Frequency(0.1f),1000000.0 / 16 / 256,1);
    AYWrite(&y,1,0xF1);
    _Check("A period has 12 bits",y.reg[1],1,0);
    AYWrite(&y,7,0x3F);
    float level = AYRun(&y,100);
    _Check("No tone or noise : steady, a third of all three",level,1.0 / 3,0.001);
    AYWrite(&y,8,14);
    _Check("A level is about 0.85 of the next one",AYRun(&y,100) / level,0.85,0.03);
    AYWrite(&y,8,16);AYWrite(&y,11,100);AYWrite(&y,12,0);AYWrite(&y,13,8);
    _Check("Envelope 8 (falling), period 100",_Frequency(0.1f),1000000.0 / 256 / 100,0.5);
    AYWrite(&y,13,14);
    _Check("Envelope 14 (up and down) is half that",_Frequency(0.1f),1000000.0 / 512 / 100,0.5);
    AYWrite(&y,13,13);AYRun(&y,SECOND);
    _Check("Envelope 13 stays high",AYRun(&y,10),1.0 / 3,0.001);
    AYWrite(&y,13,0);AYRun(&y,SECOND);
    _Check("Envelope 0 stays off",AYRun(&y,10),0,0.0001);
    AYWrite(&y,8,15);AYWrite(&y,7,0x37);AYWrite(&y,6,31);
    _Check("Noise is on half the time",AYRun(&y,SECOND * 4) * 3,0.5,0.03);
    printf("AY-3-8912 %s\n",failed ? "FAILED" : "passed");
    return failed != 0;
}
