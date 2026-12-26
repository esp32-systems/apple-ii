// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_memory.c
//      Purpose :   Memory, and the 65C02, which is built into it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      There is a pointer for each page of 256 bytes, to read and to write. NULL is the chips, at $C000, and the Mockingboard.
//
//      The language card, or a IIe's own memory above $D000, has two banks at $D000. The first is kept at $C000 to $CFFF of RAM,
//      which nothing else uses.
//
//      A IIe's ROM at $C800 goes in when $C300 is used, and out when $CFFF is. Here it is always in, as none of the cards that
//      there are have their own.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "apple2_machine.h"
#include "apple2_memory_local.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PAGES           (256)
#define TEXT_PAGE       (0x04)
#define TEXT_END        (0x08)
#define HIRES_PAGE      (0x20)
#define HIRES_END       (0x40)
#define CHIPS           (0xC0)
#define SLOTS           (0xC1)
#define VIDEO_SLOT      (0xC3)
#define SOUND_SLOT      (0xC4)
#define DISK_SLOT       (0xC6)
#define HARD_SLOT       (0xC7)
#define SLOTS_END       (0xC8)
#define CARD            (0xD0)
#define CARD_BANK_END   (0xE0)

APPLE2MEMORY apple2Memory;
const uint8_t *apple2ReadPage[PAGES];
uint8_t *apple2WritePage[PAGES];
const uint8_t *apple2FetchPage[PAGES];
static uint8_t nowhere[PAGES],nothing[PAGES];
static const uint8_t *rom[8],*internal,*diskROM,*hardROM;                                    // At $C000 on, each 2K ; $C000 of a IIe's ; and the disk's 256 bytes
static int model;

bool MEMInitialise(void) {
    memset(nothing,0xFF,sizeof(nothing));
    #ifdef RUNTIME
    apple2Memory.ram = calloc(1,APPLE2_RAM);
    #else
    apple2Memory.ram = heap_caps_calloc(1,APPLE2_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (apple2Memory.ram == NULL) apple2Memory.ram = heap_caps_calloc(1,APPLE2_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    return apple2Memory.ram != NULL;
}

static inline void _Set(int page,const uint8_t *read,uint8_t *write) { apple2ReadPage[page] = apple2FetchPage[page] = read;apple2WritePage[page] = write; }

static void KEEPINRAM(_MapPages)(int from,int to,bool isAuxRead,bool isAuxWrite) {
    uint8_t *read = apple2Memory.ram + (isAuxRead ? APPLE2_AUX : 0),*write = apple2Memory.ram + (isAuxWrite ? APPLE2_AUX : 0);
    for (int p = from;p < to;p++) _Set(p,read + p * 256,write + p * 256);
}

void KEEPINRAM(MEMMapScreen)(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    if (m->is80Store) _MapPages(TEXT_PAGE,TEXT_END,m->isPage2,m->isPage2); else _MapPages(TEXT_PAGE,TEXT_END,m->isAuxRead,m->isAuxWrite);
    if (m->is80Store && m->isHires) _MapPages(HIRES_PAGE,HIRES_END,m->isPage2,m->isPage2); else _MapPages(HIRES_PAGE,HIRES_END,m->isAuxRead,m->isAuxWrite);
}

static void KEEPINRAM(_MapCard)(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    uint8_t *ram = m->ram + (m->isAuxZero ? APPLE2_AUX : 0);
    for (int p = CARD;p < PAGES;p++) {
        uint8_t *at = ram + (p - ((p < CARD_BANK_END && !m->isBank2) ? 0x10 : 0)) * 256;
        const uint8_t *r = rom[(p - CHIPS) >> 3];
        _Set(p,m->isCardRead ? at : (r != NULL) ? r + (p & 7) * 256 : nothing,m->isCardWrite ? at : nowhere);
    }
}

static void _MapSlots(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    const bool isIIc = model == MODEL_IIC;
    _Set(CHIPS,nothing,nowhere);
    for (int p = SLOTS;p < CARD;p++) {
        const uint8_t *r = nothing;
        if (internal != NULL && (isIIc || m->isInternal || p >= SLOTS_END || (p == VIDEO_SLOT && !m->isSlot3))) r = internal + (p - CHIPS) * 256;
        else if (p == DISK_SLOT && diskROM != NULL) r = diskROM;
        else if (p == HARD_SLOT && hardROM != NULL) r = hardROM;
        _Set(p,r,nowhere);
    }
    apple2ReadPage[CHIPS] = NULL;apple2WritePage[CHIPS] = NULL;
    if (!isIIc && !m->isInternal) apple2ReadPage[SOUND_SLOT] = NULL;
    if (!isIIc) apple2WritePage[SOUND_SLOT] = NULL;
}

void KEEPINRAM(MEMMapAll)(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    _MapPages(0,2,m->isAuxZero,m->isAuxZero);
    _MapPages(2,CHIPS,m->isAuxRead,m->isAuxWrite);
    MEMMapScreen();_MapSlots();_MapCard();
}

/**
 * @brief      The language card's switches. It takes two reads of an odd one to be able to write to it.
 */
void KEEPINRAM(MEMSetCard)(int reg,bool isWrite) {
    APPLE2MEMORY *m = &apple2Memory;
    const bool isOdd = reg & 1,was = m->isCardWrite,wasRead = m->isCardRead,wasBank2 = m->isBank2;
    m->isBank2 = !(reg & 8);
    m->isCardRead = (reg & 3) == 0 || (reg & 3) == 3;
    if (!isOdd) m->isCardWrite = false; else if (m->wasOdd && !isWrite) m->isCardWrite = true;
    m->wasOdd = isOdd && !isWrite;
    if (was != m->isCardWrite || wasRead != m->isCardRead || wasBank2 != m->isBank2) _MapCard();
}

void MEMSetDisk(const uint8_t *from) { diskROM = from;_MapSlots(); }
void MEMSetHard(const uint8_t *from) { hardROM = from;_MapSlots(); }

/**
 * @brief      What a reset does to the switches.
 */
void MEMClear(void) {
    uint8_t *ram = apple2Memory.ram;
    memset(&apple2Memory,0,sizeof(apple2Memory));
    apple2Memory.ram = ram;
    apple2Memory.isText = true;apple2Memory.isBank2 = apple2Memory.isCardWrite = true;
    MEMMapAll();
}

void MEMReset(int which,const uint8_t *const theROM[8],const uint8_t *slots) {
    model = which;internal = slots;
    memcpy(rom,theROM,sizeof(rom));
    for (int i = 0;i < APPLE2_RAM;i++) apple2Memory.ram[i] = (i & 2) ? 0xFF : 0;    // Most have a pattern like this in them.
    MEMClear();
}

uint8_t MEMPeek(uint16_t a) { return apple2FetchPage[a >> 8][a & 0xFF]; }
void MEMPoke(uint16_t a,uint8_t d) { uint8_t *p = apple2WritePage[a >> 8];if (p != NULL) p[a & 0xFF] = d; }

// *******************************************************************************************
//
//                                         The 65C02
//
// *******************************************************************************************

#define C02_READ(a)             MEMPeek(a)
#define C02_WRITE(a,d)          { }
#define C02_FETCH(a)            (apple2FetchPage[((uint16_t)(a)) >> 8][(a) & 0xFF])
#define C02_READ_AT(a,left)     ({ const uint16_t _a = (a);const uint8_t *_p = apple2ReadPage[_a >> 8]; \
                                   __builtin_expect(_p == NULL,0) ? A2ReadChip(_a,left) : _p[_a & 0xFF]; })
#define C02_WRITE_AT(a,d,left)  ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = apple2WritePage[_a >> 8]; \
                                   if (__builtin_expect(_p == NULL,0)) A2WriteChip(_a,_d,left); else _p[_a & 0xFF] = _d; })
#include "c02_execute.h"

// *******************************************************************************************
//
//                                      Which processor
//
// *******************************************************************************************

#ifdef CPU_DEBUGGER
static const DBGCPU forLater = {
    .a = &c02.a,.x = &c02.x,.y = &c02.y,.s = &c02.s,.p = &c02.p,.pc = &c02.pc,.lines = &c02.lines,.breakAddress = c02.breakAddress,
    .breakHit = &c02.breakHit,.held = &c02.held,.isStopped = &c02.stopped,.lineBreak = C02_LINE_BREAK,.lineIRQ = C02_LINE_IRQ,
    .execute = C02Execute,.disassemble = C02Disassemble
},forFirst = {
    .a = &cpu6502.a,.x = &cpu6502.x,.y = &cpu6502.y,.s = &cpu6502.s,.p = &cpu6502.p,.pc = &cpu6502.pc,.lines = &cpu6502.lines,
    .breakAddress = cpu6502.breakAddress,.breakHit = &cpu6502.breakHit,.held = &cpu6502.held,.isStopped = &cpu6502.jammed,
    .lineBreak = M65_LINE_BREAK,.lineIRQ = M65_LINE_IRQ,.execute = CPUExecute6502,.disassemble = M65Disassemble
};
int KEEPINRAM(CPUExecute)(int cycles) { return DBGExecute(cycles); }
#else
int KEEPINRAM(CPUExecute)(int cycles) { return IS_65C02(model) ? C02Execute(cycles) : CPUExecute6502(cycles); }
#endif

void CPUReset(void) {
    if (IS_65C02(model)) C02Reset(); else CPUReset6502();
    #ifdef CPU_DEBUGGER
    DBGSetCPU(IS_65C02(model) ? &forLater : &forFirst);
    #endif
}
void KEEPINRAM(CPUSetIRQ)(bool asserted) { if (IS_65C02(model)) C02SetIRQ(asserted); else M65SetIRQ(&cpu6502,asserted); }
void KEEPINRAM(CPUStop)(void) { if (IS_65C02(model)) C02StopExecution(); else M65Stop(&cpu6502); }

const CPUREGISTERS *CPUGetRegisters(void) {
    static const CPUREGISTERS cmos = { &c02.a,&c02.x,&c02.y,&c02.s,&c02.p,&c02.pc },nmos = { &cpu6502.a,&cpu6502.x,&cpu6502.y,&cpu6502.s,&cpu6502.p,&cpu6502.pc };
    return IS_65C02(model) ? &cmos : &nmos;
}
