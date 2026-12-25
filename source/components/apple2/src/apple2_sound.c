// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_sound.c
//      Purpose :   The speaker, and the Mockingboard's two sound chips.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//      Core 0 queues each write to them, and each time the speaker moves, with the cycle that it was at. Core 1 makes the sound a little behind the
//      machine, so each is done at its own time. A sample is the average of where the speaker was in it, which is what
//      makes speech and tunes played with it work. (From amstrad-cpc's cpc_sound.c.)
//
//      The first sound chip is on the left, and the other on the right. The speaker is in the middle.
//
//      The sound's clock and the machine's are not quite the same, so the cycles in each sample are changed by
//      up to 1 in 200 to stay the same time behind.
//

#include <stdlib.h>
#include "common_module.h"
#include "apple2_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define EVENTS          (8192)                                                      // A power of 2
#define PLAY_BEHIND     (APPLE2_CLOCK / 1000 * 36)                                    // Cycles. More than a frame and a block
#define PLAY_MOST       (APPLE2_CLOCK / 1000 * 120)                                   // Any more, and miss some out
#define LEVEL           (13000.0f)
#define SPEAKER_LEVEL   (12000.0f)
#define RESET           (0xFF)                                                      // Not a register

typedef struct { uint32_t time;uint8_t reg,d; } EVENT;

static EVENT *events;
static uint32_t in = 0,out = 0;
static bool lost = false;                                                           // The queue was full
static uint32_t machineTime = 0;                                                    // Which core 1 looks at

static AY8912 ay[APPLE2_CARDS];                                                                  // Core 1's
static uint32_t cyclesPerSample,playTime = 0,playPart = 0,stepPart = 0;             // cyclesPerSample is x 65536
static float steady[2];
static bool isOut = false;                                                          // The speaker
static void (*tap)(int16_t sample) = NULL;

void AUDSetTap(void (*to)(int16_t sample)) { tap = to; }

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

bool AUDInitialise(int sampleRate) {
    #ifdef RUNTIME
    events = malloc(sizeof(EVENT) * EVENTS);
    #else
    events = heap_caps_malloc(sizeof(EVENT) * EVENTS,MALLOC_CAP_SPIRAM);
    #endif
    cyclesPerSample = (uint32_t)(65536.0 * APPLE2_CLOCK / sampleRate + 0.5);
    for (int i = 0;i < APPLE2_CARDS;i++) AYReset(&ay[i]);
    return events != NULL;
}

void KEEPINRAM(AUDWrite)(int reg,uint8_t d,int64_t now) {
    if (events == NULL) return;
    if (in - GET(out) >= EVENTS) { SET(lost,true);return; }
    events[in % EVENTS] = (EVENT){ (uint32_t)now,reg,d };
    SET(in,in + 1);
}

void AUDReset(int64_t now) { AUDWrite(RESET,0,now);SET(machineTime,(uint32_t)now); }
void AUDAdvance(int64_t now) { SET(machineTime,(uint32_t)now); }

// *******************************************************************************************
//
//                                      Core 1 : the sound
//
// *******************************************************************************************

static void KEEPINRAM(_Event)(const EVENT *e) {
    if (e->reg == AUD_SPEAKER) isOut = !isOut;
    else if (e->reg == RESET) for (int i = 0;i < APPLE2_CARDS;i++) AYReset(&ay[i]);
    else AYWrite(&ay[(e->reg >> 4) & 1],e->reg & 15,e->d);
}

/**
 * @brief      Do the events up to a time.
 *
 * @return     How much of the time since the last that the speaker was out, 0 to 1
 */
static float KEEPINRAM(_Events)(uint32_t from,uint32_t until) {
    uint32_t at = from,out1 = 0;
    while (out != GET(in) && (int32_t)(events[out % EVENTS].time - until) <= 0) {
        const EVENT *e = &events[out % EVENTS];
        if ((int32_t)(e->time - at) > 0) { if (isOut) out1 += e->time - at;at = e->time; }
        _Event(e);
        SET(out,out + 1);
    }
    if (isOut) out1 += until - at;
    return (until == from) ? isOut : (float)out1 / (float)(until - from);
}

static void KEEPINRAM(_Make)(int16_t *stereo,int frames,uint32_t step,uint32_t until) {
    static float speaker = 0.0f;
    for (;frames > 0;frames--) {
        playPart += step;
        const uint32_t cycles = playPart >> 16,from = playTime;
        playPart &= 0xFFFF;
        if ((int32_t)(until - playTime) > (int32_t)cycles) playTime += cycles;      // (Stopped : the same sound goes on.)
        speaker += (_Events(from,playTime) - speaker) * 0.6f;                       // It can't move at once.
        stepPart += cycles;
        int16_t x[2];
        for (int i = 0;i < 2;i++) {
            const float y = AYRun(&ay[i],stepPart / AY_STEP_CLOCKS) * LEVEL + speaker * SPEAKER_LEVEL;
            steady[i] += (y - steady[i]) * 0.0005f;                                 // Nothing below about 4Hz
            x[i] = (int16_t)(y - steady[i]);
        }
        stepPart %= AY_STEP_CLOCKS;
        if (tap != NULL) tap((x[0] + x[1]) / 2);
        *stereo++ = x[0];*stereo++ = x[1];
    }
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = PLAY_BEHIND;
    const uint32_t now = GET(machineTime);
    int32_t behind = (int32_t)(now - playTime);
    if (GET(lost)) {                                                                // Start again, from what was written.
        SET(lost,false);
        SET(out,GET(in));
        for (int i = 0;i < 26;i++) AYWrite(&ay[i / 13],i % 13,apple2.ay[i / 13].reg[i % 13]); // (13 would start its envelope again.)
    }
    if (behind > PLAY_MOST || behind < 0) {                                         // Faster than real, or restarted
        playTime = now - PLAY_BEHIND;
        _Events(playTime,playTime);
        behind = PLAY_BEHIND;average = PLAY_BEHIND;
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - PLAY_BEHIND) * (0.005f / (PLAY_BEHIND / 2));
    change = (change > 0.005f) ? 0.005f : (change < -0.005f) ? -0.005f : change;
    _Make(stereo,frames,(uint32_t)((float)cyclesPerSample * (1.0f + change)),now);
}
