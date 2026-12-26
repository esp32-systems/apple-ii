// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_hard.c
//      Purpose :   Two hard disks, on a card in slot 7.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It isn't any card that was made. Its ROM is below, and is what ProDOS needs of one : it starts the disk, and it reads or
//      writes a block. That asks for it by writing to $C0F0, and the block is moved to or from memory at once.
//
//          $42 what to do, $43 the drive (the top bit), $44-5 where in memory, $46-7 the block
//          $C0F0 the mistake, or 0             $C0F1-2 how many blocks there are
//
//          .hdv .po        Blocks of 512 bytes, up to 32M of them
//          .2mg            The same, after a header
//
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "apple2_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define BLOCK           (512)
#define MOST_BLOCKS     (65535)
#define NEW_BLOCKS      (8192)                                                      // 4M, of a new one
#define ENTRY_SIZE      (39)                                                        // In a ProDOS directory
#define DIRECTORY_BLOCK (2)
#define DIRECTORY_END   (5)
#define MAP_BLOCK       (6)
#define SAVE_AFTER      (APPLE2_CLOCK)

enum { DO_STATUS,DO_READ,DO_WRITE,DO_FORMAT };
enum { ERR_NONE = 0,ERR_CALL = 0x01,ERR_IO = 0x27,ERR_NO_DEVICE = 0x28,ERR_PROTECTED = 0x2B };

typedef struct {
    char where[FS_MAXFILENAMESIZE+1];
    int32_t file;                                                                   // It stays open,
    uint8_t *data;                                                                  // or it was read already (-load)
    int first,blocks;                                                               // Where its blocks start
    bool isIn,isProtected;
} HARD;

static HARD hard[HRD_DRIVES] = { { .file = -1 },{ .file = -1 } };
static uint8_t error = 0;
static int counted = 0;
static int64_t writtenAt = 0;

const uint8_t hrdROM[256] = {
    0xA2,0x20,0xA2,0x00,0xA2,0x03,0xA2,0x3C,                                        // LDX # : what the monitor and ProDOS know one by
    0xA9,0x01,0x85,0x42,0xA9,0x70,0x85,0x43,                                        // Read block 0 of the first to $0800
    0xA9,0x00,0x85,0x44,0x85,0x46,0x85,0x47,0xA9,0x08,0x85,0x45,
    0x20,0x40,0xC7,0xB0,0x0F,                                                       // JSR $C740 : BCS $C730
    0xAD,0x00,0x08,0xC9,0x01,0xD0,0x08,                                             // It should start with 1.
    0xA2,0x70,0x4C,0x01,0x08,0x00,0x00,0x00,                                        // LDX #$70 : JMP $0801
    0xA5,0x00,0xD0,0x09,0xA5,0x01,0xC9,0xC7,0xD0,0x03,0x4C,0xBA,0xFA,               // It can't : if the monitor is looking, on to the next slot,
    0x4C,0x00,0xE0,                                                                 // or to BASIC
    0xD8,0x8D,0xF0,0xC0,                                                            // $C740 : CLD : STA $C0F0
    0xAE,0xF1,0xC0,0xAC,0xF2,0xC0,0xAD,0xF0,0xC0,0xC9,0x01,0x60,                    // LDX $C0F1 : LDY $C0F2 : LDA $C0F0 : CMP #1 : RTS
    [0xFE] = 0x97,0x40                                                              // Two, which can be read, written and changed. Where to call
};

const char *HRDWhere(int drive) { return hard[drive].where; }
bool HRDIsIn(void) { return hard[0].isIn || hard[1].isIn; }

static void _Eject(HARD *h) {
    if (h->file >= 0) FSClose(h->file);
    free(h->data);
    memset(h,0,sizeof(*h));
    h->file = -1;
}

/**
 * @brief      Work out what it is from its start and size.
 */
static bool _Measure(HARD *h,const char *name,const uint8_t *start,int size) {
    A2FILE image;
    const char *type = strrchr(name,'.');
    if (type == NULL) return false;
    if (A2ReadHeader(&image,start,size)) {
        if (image.kind != A2FILE_PRODOS) return false;
        h->first = image.at;size = image.size;h->isProtected = image.isProtected;
    } else if (strcasecmp(type,".hdv") != 0 && strcasecmp(type,".po") != 0) return false;
    h->blocks = size / BLOCK;
    if (h->blocks > MOST_BLOCKS) h->blocks = MOST_BLOCKS;
    return h->blocks > MAP_BLOCK;
}

static bool _Insert(int drive,const char *name,HARD *new) {
    _Eject(&hard[drive]);
    hard[drive] = *new;
    hard[drive].isIn = name[0] != '\0';
    snprintf(hard[drive].where,sizeof(hard[drive].where),"%s",name);
    MEMSetHard(HRDIsIn() ? hrdROM : NULL);
    return true;
}

bool HRDInsertData(int drive,const char *name,const uint8_t *data,int size) {
    HARD new = { .file = -1 };
    if (!_Measure(&new,name,data,size)) return false;
    #ifdef RUNTIME
    new.data = malloc(size);
    #else
    new.data = heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
    if (new.data == NULL) return false;
    memcpy(new.data,data,size);
    return _Insert(drive,name,&new);
}

bool HRDInsert(int drive,const char *name) {
    HARD new = { .file = -1 };
    if (name[0] == '\0') return _Insert(drive,name,&new);
    if (!STGIsAvailable() || strcmp(name,hard[drive ^ 1].where) == 0) return false; // (Not in both.)
    if (strcmp(name,hard[drive].where) == 0) _Eject(&hard[drive]);
    FSOBJECTINFO info;
    const bool isLocked = FSStatus((char *)name,&info) == 0 && info.isProtected;
    new.file = FSOpenMode((char *)name,isLocked ? FSMODE_READ : FSMODE_READ | FSMODE_WRITE);
    if (new.file < 0) return false;
    uint8_t start[A2_HEADER] = { 0 };
    if (FSRead(new.file,start,sizeof(start)) <= 0 || !_Measure(&new,name,start,FSSize(new.file))) { FSClose(new.file);return false; }
    new.isProtected |= isLocked;
    return _Insert(drive,name,&new);
}

/**
 * @brief      Make an empty one's file : a ProDOS volume, that doesn't start.
 */
bool HRDCreate(const char *name) {
    static uint8_t block[BLOCK];
    int32_t file = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = file >= 0;
    const int maps = (NEW_BLOCKS + BLOCK * 8 - 1) / (BLOCK * 8),used = MAP_BLOCK + maps;
    for (int b = 0;b < NEW_BLOCKS && ok;b++) {
        memset(block,0,sizeof(block));
        if (b >= DIRECTORY_BLOCK && b <= DIRECTORY_END) {
            block[0] = (b == DIRECTORY_BLOCK) ? 0 : b - 1;block[2] = (b == DIRECTORY_END) ? 0 : b + 1;
        }
        if (b == DIRECTORY_BLOCK) {                                                 // Its header : the name, who can do what, and how big
            memcpy(block + 4,"\xF4HARD",5);
            block[0x22] = 0xC3;block[0x23] = ENTRY_SIZE;block[0x24] = (BLOCK - 4) / ENTRY_SIZE;
            block[0x27] = MAP_BLOCK;block[0x29] = NEW_BLOCKS & 0xFF;block[0x2A] = NEW_BLOCKS >> 8;
        }
        if (b >= MAP_BLOCK && b < used) {                                           // A bit for each block, 1 if it's free
            memset(block,0xFF,sizeof(block));
            for (int i = 0;i < used && b == MAP_BLOCK;i++) block[i >> 3] &= ~(0x80 >> (i & 7));
        }
        ok = FSWrite(file,block,BLOCK) == BLOCK;
    }
    if (file >= 0) ok = FSClose(file) >= 0 && ok;
    return ok;
}

/**
 * @return     ERR_xxx
 */
static uint8_t _Do(void) {
    static uint8_t block[BLOCK];
    HARD *h = &hard[MEMPeek(0x43) >> 7];
    const int number = MEMPeek(0x46) | (MEMPeek(0x47) << 8);
    const uint16_t memory = MEMPeek(0x44) | (MEMPeek(0x45) << 8);
    const uint8_t what = MEMPeek(0x42);
    counted = h->blocks;
    if (!h->isIn) return ERR_NO_DEVICE;
    if (what > DO_FORMAT) return ERR_CALL;
    if (what >= DO_WRITE && h->isProtected) return ERR_PROTECTED;
    if (what == DO_STATUS || what == DO_FORMAT) return ERR_NONE;                    // (There is nothing to format. ProDOS writes its blocks after.)
    if (number >= h->blocks) return ERR_IO;
    const int at = h->first + number * BLOCK;
    if (h->file >= 0 && FSSeek(h->file,at) < 0) return ERR_IO;
    if (what == DO_READ) {
        if (h->file < 0) memcpy(block,h->data + at,BLOCK); else if (FSRead(h->file,block,BLOCK) != BLOCK) return ERR_IO;
        for (int i = 0;i < BLOCK;i++) MEMPoke(memory + i,block[i]);
        return ERR_NONE;
    }
    for (int i = 0;i < BLOCK;i++) block[i] = MEMPeek(memory + i);
    if (h->file < 0) memcpy(h->data + at,block,BLOCK); else if (FSWrite(h->file,block,BLOCK) != BLOCK) return ERR_IO;
    if (h->file >= 0) writtenAt = A2Clock();
    return ERR_NONE;
}

uint8_t HRDRead(int reg) { return (reg == 0) ? error : (reg == 1) ? counted & 0xFF : (reg == 2) ? counted >> 8 : 0xFF; }
void HRDWrite(int reg) { if (reg == 0) error = _Do(); }

/**
 * @brief      Close and open what was written to, so that it is on the storage.
 */
static void _Save(void) {
    writtenAt = 0;
    for (int i = 0;i < HRD_DRIVES;i++) {
        HARD *h = &hard[i];
        if (h->file < 0 || h->isProtected) continue;
        FSClose(h->file);
        h->file = FSOpenMode(h->where,FSMODE_READ | FSMODE_WRITE);
        if (h->file < 0) { LOG("%s has gone",h->where);h->isIn = false; }
    }
}

void HRDUpdate(void) { if (writtenAt != 0 && A2Clock() - writtenAt > SAVE_AFTER) _Save(); }
void HRDFlush(void) { if (writtenAt != 0) _Save(); }
