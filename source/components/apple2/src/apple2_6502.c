// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_6502.c
//      Purpose :   The 6502 of the II, II+ and first IIe.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "apple2_machine.h"
#include "apple2_memory_local.h"

M65STATE cpu6502;

#define AFTER           (4)                                                         // A2ReadChip() wants what was left before the instruction, and thinks that it is used 3 cycles into it.

static __attribute__((noinline)) uint8_t KEEPINRAM(_ReadChip)(uint16_t a,int left) { return A2ReadChip(a,left + AFTER); }
static __attribute__((noinline)) void KEEPINRAM(_WriteChip)(uint16_t a,uint8_t d,int left) { A2WriteChip(a,d,left + AFTER); }

#define M65_PLACE(f)            f                                                   // Not in internal RAM : the other CPU fills it.
#define M65_CPU                 cpu6502
#define M65_NAME(n)             CPU##n##6502
#define M65_FETCH(a)            (apple2FetchPage[((uint16_t)(a)) >> 8][(a) & 0xFF])
#define M65_READ(a,left)        ({ const uint16_t _a = (a);const uint8_t *_p = apple2ReadPage[_a >> 8]; \
                                   __builtin_expect(_p == NULL,0) ? _ReadChip(_a,left) : _p[_a & 0xFF]; })
#define M65_WRITE(a,d,left)     ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = apple2WritePage[_a >> 8]; \
                                   if (__builtin_expect(_p == NULL,0)) _WriteChip(_a,_d,left); else _p[_a & 0xFF] = _d; })
#include "m65_execute.h"
