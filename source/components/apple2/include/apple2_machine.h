// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_machine.h
//      Purpose :   The Apple II.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "a2video_module.h"
#include "disk2_module.h"
#include "ay8912_module.h"
#include "via_module.h"
#include "roms_module.h"
#include "storage_module.h"
#include "apple2_memory.h"

#define APPLE2_CLOCK    (1020484)                                                   // Each second. One cycle in 65 is longer.
#define APPLE2_LINE     (65)                                                        // Cycles
#define APPLE2_LINES    (262)                                                       // 59.92 frames a second
#define APPLE2_FRAME    (APPLE2_LINE * APPLE2_LINES)
#define APPLE2_MAX_SPEED (16)
#define APPLE2_CARDS    (2)                                                         // Sound chips on the Mockingboard

enum { MODEL_II,MODEL_IIPLUS,MODEL_IIE,MODEL_IIE_ENHANCED,MODEL_IIC,MODELS };
#define IS_IIE(m)       ((m) >= MODEL_IIE)                                          // or a IIc : 128K, 80 columns and small letters
#define IS_65C02(m)     ((m) >= MODEL_IIE_ENHANCED)

enum {                                                                              // In main.c's order
    ROM_II_E0,ROM_II_E8,ROM_II_F0,ROM_II_F8,
    ROM_PLUS_D0,ROM_PLUS_D8,ROM_PLUS_E0,ROM_PLUS_E8,ROM_PLUS_F0,ROM_PLUS_F8,ROM_II_CHARACTERS,
    ROM_IIE_C0,ROM_IIE_E0,ROM_IIE_CHARACTERS,ROM_ENHANCED_C0,ROM_ENHANCED_E0,ROM_ENHANCED_CHARACTERS,
    ROM_IIC,ROM_IIC_CHARACTERS,ROM_DISK,APPLE2_ROMS
};

typedef struct {
    int model;                                                                      // What it is now. A2GetModel() is what it will be
    DISK2 disk;
    VIA via[APPLE2_CARDS];                                                          // The Mockingboard, in slot 4
    AY8912 ay[APPLE2_CARDS];                                                        // Only their registers. apple2_sound.c has those that make the sound
    uint8_t ayRegister[APPLE2_CARDS];
    uint8_t key;                                                                    // $C000 : the top bit is set until it has been read
    bool isKeyDown;
    int64_t paddlesAt;                                                              // When $C070 was last used
    bool isVBL,canVBL,isIOUOff;                                                     // The IIc's : its interrupt
    struct {                                                                        // and its mouse's, for each way
        bool isOn,isRising,isForward;                                               // It has moved, on which edge that is, and which way
        int left;                                                                   // How much further it is to go
    } mouse[2];
    bool canMouse,isMouseDown;                                                      // It can interrupt ; its button
} APPLE2;
extern APPLE2 apple2;

typedef struct { uint64_t cycles,busy;uint32_t frames,drawn; } APPLE2STATISTICS;

bool A2Initialise(void);
void A2SetROMs(const ROMFILE *roms);
void A2SetModel(int model);                                                         // From the next reset
int A2GetModel(void);
const char *A2ModelName(int model);
const char *A2MissingROMs(int model);                                               // The files that it can't start without, or ""
void A2SetPaddle(int n,int value);                                                  // 0 to 255. 0 and 1 are the first joystick
void A2MoveMouse(int dx,int dy);                                                    // The IIc's. Right and down are more
void A2SetMouseButton(bool isDown);
void A2SetTurbo(bool on);                                                           // The CPU as fast as it will go, but when a disk is turning
bool A2GetTurbo(void);
void A2AdjustTurbo(int taken,int most);
void A2SetButton(int n,bool isDown);                                                // 0 to 2
void A2Reset(void);                                                                 // Turn it off and on
void A2PressReset(void);                                                            // The RESET key, with CTRL
void A2RunFrame(bool draw);
int64_t A2Clock(void);
bool A2IsLoading(void);                                                             // The disk is being read
void A2ShowDisk(bool on);                                                            // The disk controller's ROM
uint8_t A2ReadChip(uint16_t a,int left);
void A2WriteChip(uint16_t a,uint8_t d,int left);
//      apple2_run.c
bool A2Update(void);                                                                // Run a frame, if it is time for one
void A2SetSpeed(int times);                                                         // 0 is flat out
int A2GetSpeed(void);
void A2SetFastDisk(int on);                                                         // Flat out while the disk is read
int A2GetFastDisk(void);
bool A2IsFlatOut(void);                                                             // Now
void A2Pause(bool on);
bool A2IsPaused(void);
void A2RunFrames(uint32_t frames);                                                  // then pause
uint32_t A2FramesLeft(void);
void A2DrawNextFrame(void);                                                         // All of it, whatever else is going on
APPLE2STATISTICS *A2GetStatistics(void);
//      apple2_video.c
bool VIDInitialise(void);
bool VIDReady(void);
void VIDFrame(void);                                                                // One has ended
void VIDFlush(void);
void VIDRedraw(void);
void VIDLine(const PICLINE *l);
//      apple2_keyboard.c
void KEYPressed(uint8_t code,uint8_t modifiers,bool isDown);                        // From the keyboard's task
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
int KEYGetUK(void);                                                                 // Whose keyboard the PC has : what SHIFT and 2 gives
void KEYSetUK(int on);
int KEYGetArrowStick(void);                                                         // The arrow keys are the first joystick
void KEYSetArrowStick(int on);
void KEYHoldStick(int n,int bits);                                                  // control.py : 1 up, 2 down, 4 left, 8 right, 16 and 32 the buttons
//      apple2_disk.c
bool DSKInsert(int drive,const char *name);                                         // .dsk, .do, .po, .nib, .2mg or .woz on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read. It is saved there, if it is written to
bool DSKCreate(const char *name);                                                   // Make an empty one's file : .dsk, for DOS 3.3
const char *DSKWhere(int drive);
void DSKReset(void);
void DSKUpdate(void);                                                               // Save what was written, when it is quiet. Call it each frame
//      What a .2mg file's header says, and those of some that have been on a Mac.
enum { A2FILE_DOS,A2FILE_PRODOS,A2FILE_NIBBLES,A2FILE_UNKNOWN };
#define A2_HEADER       (256)                                                       // How much of it A2ReadHeader() needs
typedef struct { int kind,at,size;bool isProtected; } A2FILE;
bool A2ReadHeader(A2FILE *f,const uint8_t *data,int size);                          // false if it hasn't one
//      apple2_hard.c
#define HRD_DRIVES      (2)
bool HRDInsert(int drive,const char *name);                                         // .hdv, .po or .2mg on the storage, or "" for none
bool HRDInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read. It isn't saved
bool HRDCreate(const char *name);                                                   // Make an empty one's file : .hdv, 4M
const char *HRDWhere(int drive);
bool HRDIsIn(void);                                                                 // Either
uint8_t HRDRead(int reg);                                                           // $C0F0 on
void HRDWrite(int reg);
void HRDUpdate(void);                                                               // Each frame
void HRDFlush(void);                                                                // Make sure that it is all saved
//      apple2_sound.c
#define AUD_SPEAKER     (0x40)                                                      // Not a chip's register, but the speaker moving
bool AUDInitialise(int sampleRate);
void AUDSetTap(void (*to)(int16_t sample));                                         // Each sample goes there too, the two sides together
void AUDWrite(int reg,uint8_t d,int64_t now);                                       // A register. The second chip's are 16 on.
void AUDReset(int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
