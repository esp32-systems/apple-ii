// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disk2_module.h
//      Purpose :   The Disk II controller, with its two drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "common_module.h"

#define D2_TRACKS       (35)
#define D2_TRACK_SIZE   (6656)                                                      // The most bytes in one. A .nib file's all have this many.
//
//      One that is made from sectors. A turn shouldn't take a whole number of 7 cycles, as programs look every 7 : one
//      that was just too late for a sector would be, every time.
//
#define D2_BUILT_SIZE   (6152)
#define D2_DRIVES       (2)
#define D2_SECTORS      (16)
#define D2_TRACK_DATA   (D2_SECTORS * 256)

typedef struct {
    uint8_t *data;                                                                  // D2_TRACK_SIZE for each track, or NULL for no disk
    int trackSize;                                                                  // How much of that is used
    bool isProtected;
    bool isChanged[D2_TRACKS];                                                      // Written to since it was last saved
    int halfTrack;                                                                  // Where the head is : 0 to 69
} D2DRIVE;

typedef struct {
    D2DRIVE drive[D2_DRIVES];
    int selected;
    uint8_t phases;                                                                 // The stepper motor's four magnets
    bool isOn,q6,q7;
    int64_t offAt;                                                                  // It turns for a second after it is turned off.
    int start;                                                                      // The byte that is coming in,
    int64_t base;                                                                   // and when it began to, in parts of a cycle
    uint8_t latch;
    int seen;                                                                       // The last byte that a program got
    int64_t lastRead;                                                               // When a byte was last looked for
} DISK2;

void D2Reset(DISK2 *d);
uint8_t D2Access(DISK2 *d,int reg,bool isWrite,uint8_t data,int64_t now);           // $C0E0 to $C0EF. now is in cycles of 1.02MHz
bool D2IsTurning(const DISK2 *d,int64_t now);
//
//      Making a track from 16 sectors, and getting them back. sectors is in the order they are in on the disk.
//
void D2MakeTrack(uint8_t *to,const uint8_t *sectors,int volume,int track);
bool D2TakeTrack(uint8_t *sectors,const uint8_t *from,int size,int track);          // false if any isn't there
