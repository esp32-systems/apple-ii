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
static PICLINE *seen;                                                               // The last frame's

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      Draw a line, if it isn't what is there already. Two dots are four pixels of the display, which are three words.
 */
static void KEEPINRAM(_Do)(const PICLINE *l) {
    static bool all = false;
    static uint32_t dots[PIC_DOTS];
    if (l->line == 0) { all = redraw;redraw = false; }
    PICLINE *was = &seen[l->line];
    if (!all && memcmp(was,l,sizeof(*l)) == 0) return;
    *was = *l;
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
    _Do(l);
}
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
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
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (l->line == PIC_LINES - 1 || added - GET(taken) >= WAKE_AT) _Wake();
}

/**
 * @return     true if all of it is drawn. If not, make sure that it is being : a few lines that are left
 *             would have nothing else to wake the task.
 */
bool KEEPINRAM(VIDReady)(void) {
    if (GET(taken) == GET(added)) return true;
    _Wake();
    return false;
}

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (!VIDReady()) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(PICLINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) {
    seen = _Allocate(PIC_LINES * sizeof(PICLINE),false);
    return seen != NULL && _QueueInitialise();
}

void VIDRedraw(void) { redraw = true; }
