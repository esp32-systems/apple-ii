// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_memory.h
//      Purpose :   Memory, and whichever processor the model has.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "cpu65c02.h"
#include "cpu6502.h"

#define APPLE2_RAM      (0x20000)                                                   // 64K, then a IIe's other 64K. Bank 1 of $D000 is at $C000.
#define APPLE2_AUX      (0x10000)

typedef struct {
    uint8_t *ram;
    bool is80Store,isAuxRead,isAuxWrite,isAuxZero;                                  // A IIe's switches, $C000 to $C00F
    bool isInternal,isSlot3,is80Columns,isAlternate;
    bool isText,isMixed,isPage2,isHires,isDouble;                                   // $C050 on
    bool isCardRead,isCardWrite,wasOdd,isBank2;                                     // The language card, $C080 to $C08F
} APPLE2MEMORY;
extern APPLE2MEMORY apple2Memory;

bool MEMInitialise(void);
void MEMReset(int model,const uint8_t *const rom[8],const uint8_t *slots); // rom is what is at $C000 to $FFFF, each 2K, or NULL
void MEMSetDisk(const uint8_t *rom);                                                // The disk controller's, or NULL
void MEMSetHard(const uint8_t *from);                                               // and the hard disk card's
void MEMClear(void);
void MEMMapAll(void);                                                               // The switches have been changed
void MEMMapScreen(void);                                                            // Only isPage2 or isHires has
void MEMSetCard(int reg,bool isWrite);                                              // $C080 to $C08F has been used
uint8_t MEMPeek(uint16_t address);                                                  // As the CPU sees it, but not the chips
void MEMPoke(uint16_t address,uint8_t d);                                           // Only RAM

extern M65STATE cpu6502;                                                            // The II's, II+'s and first IIe's. The others have c02.
void CPUReset(void);
int CPUExecute(int cycles);
void CPUSetIRQ(bool asserted);
void CPUStop(void);                                                                 // End CPUExecute() after this instruction
typedef struct { uint8_t *a,*x,*y,*s,*p;uint16_t *pc; } CPUREGISTERS;
const CPUREGISTERS *CPUGetRegisters(void);
