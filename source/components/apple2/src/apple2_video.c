// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_video.c
//      Purpose :   The Apple's picture, on the display.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//      Core 0 queues what each line fetched. Core 1 makes the picture from it. The PC does it at once. A line that fetched the
//      same as it did in the last frame isn't drawn. (The queue is from bbc-master's bbc_video.c.)
//
//      Each dot is two of the display's across, and four lines are fifteen. So it is 1120 x 720.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "apple2_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define WIDTH           (PIC_DOTS * 2)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)

static volatile bool redraw = true;                                                 // The next frame, all of it
static struct { uint32_t a,b; } seen[PIC_LINES];                                    // A checksum of each line that is there

#define TURN(x,n)       (((x) << (n)) | ((x) >> (32 - (n))))                        // A multiply only changes the bits above it

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      Is it to be drawn ? Not if it is what is there already. It is known by a checksum, in memory on the chip.
 */
static bool KEEPINRAM(_IsWanted)(const PICLINE *l) {
    static bool all = false;
    if (l->line == 0) { all = redraw;redraw = false; }
    uint32_t a = 0,b = 1,w;
    const uint8_t *p = l->kind;                                                     // and main, and aux
    for (int i = 0;i < PIC_COLUMNS * 3;i += 4) { memcpy(&w,p + i,4);a = TURN(a ^ w,13) * 0x9E3779B1u;b = TURN(b ^ w,17) * 0x85EBCA6Bu; }
    if (!all && seen[l->line].a == a && seen[l->line].b == b) return false;
    seen[l->line].a = a;seen[l->line].b = b;
    return true;
}

/**
 * @brief      Draw a line. Two dots are four pixels of the display, which are three words.
 */
static void KEEPINRAM(_Do)(const PICLINE *l) {
    static uint32_t dots[PIC_DOTS];
    PICMake(dots,l);
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    for (int x = 0;x < PIC_DOTS;x += 2) {
        const uint32_t a = dots[x],b = dots[x + 1];
        *to++ = a | (a << 24);*to++ = (a >> 8) | (b << 16);*to++ = (b >> 16) | (b << 8);
    }
    const int top = l->line * DSP_HEIGHT / PIC_LINES;
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,top,(l->line + 1) * DSP_HEIGHT / PIC_LINES - top);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(const PICLINE *l) {
    if (_IsWanted(l)) _Do(l);
}
bool VIDReady(void) { return true; }
void VIDFlush(void) { }
void VIDFrame(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (64)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static PICLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(const PICLINE *l) {
    if (!_IsWanted(l)) return;
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (added - GET(taken) >= WAKE_AT) _Wake();
}

/**
 * @brief      The end of a frame : draw what is left. One that is cut short has no last line to wake the task.
 */
void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }

/**
 * @return     true if another frame can be drawn, as nearly all of the last one is.
 */
bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(PICLINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) { return _QueueInitialise(); }

void VIDRedraw(void) { redraw = true; }
