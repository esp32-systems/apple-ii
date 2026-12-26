// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_run.c
//      Purpose :   Running the Apple in real time, or faster.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "storage_module.h"
#include "common_module.h"
#include "apple2_machine.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define LATE_US         (40000)                                                     // and when late, this often
#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define FRAME_US        ((int64_t)APPLE2_FRAME * 1000000 / APPLE2_CLOCK)

static int speed = 1;
static bool paused = false,drawNext = false;
static bool isFastDisk = true,wasFlatOut = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0;                                                      // The next is due at the start,
static int64_t startClock = 0;                                                      // and as long after as the Apple's clock is after this
static APPLE2STATISTICS statistics;

static void _StartAgain(void) { startTime = COMClockMicroseconds();startClock = A2Clock(); }

void A2SetSpeed(int times) { speed = (times < 0) ? 0 : (times > APPLE2_MAX_SPEED) ? APPLE2_MAX_SPEED : times;_StartAgain(); }
int A2GetSpeed(void) { return speed; }
void A2Pause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool A2IsPaused(void) { return paused; }
void A2RunFrames(uint32_t frames) { A2Pause(true);framesLeft = frames; }
uint32_t A2FramesLeft(void) { return framesLeft; }
void A2DrawNextFrame(void) { drawNext = true;VIDRedraw(); }
APPLE2STATISTICS *KEEPINRAM(A2GetStatistics)(void) { return &statistics; }

void A2SetFastDisk(int on) { isFastDisk = on;_StartAgain(); }
int A2GetFastDisk(void) { return isFastDisk; }
bool A2IsFlatOut(void) { return speed == 0 || (isFastDisk && A2IsLoading()); }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool A2Update(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    const bool isFlatOut = A2IsFlatOut();
    if (wasFlatOut && !isFlatOut) _StartAgain();
    wasFlatOut = isFlatOut;
    if (!isFlatOut) {
        uint64_t due = startTime + (A2Clock() - startClock) * 1000000 / APPLE2_CLOCK / speed;
        if (now < due) return false;
        if (now - due > FRAME_US * 10) { _StartAgain();due = now; }                 // Far too late : start again from here.
        draw = now - due < FRAME_US || now - lastDrawn >= LATE_US;
    }
    if (isFlatOut || speed != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                                                  // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    A2RunFrame(draw);
    if (D2IsTurning(&apple2.disk,A2Clock())) STGLoading();                          // Flash the LED
    statistics.frames++;
    if (framesLeft != 0) framesLeft--;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (!isFlatOut) A2AdjustTurbo(taken,FRAME_US / speed * TURBO_PERCENT / 100);
    return true;
}
