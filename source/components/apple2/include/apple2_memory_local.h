// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_memory_local.h
//      Purpose :   What the memory and the 6502 share.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>

extern const uint8_t *apple2ReadPage[256];                                          // NULL is the chips.
extern uint8_t *apple2WritePage[256];
extern const uint8_t *apple2FetchPage[256];
void CPUReset6502(void);
int CPUExecute6502(int cycles);
