// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_disk.c
//      Purpose :   The files that are the disks.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//          .do .dsk        35 tracks of 16 sectors of 256 bytes, in DOS 3.3's order
//          .po             The same, in ProDOS's
//          .nib            35 tracks of 6656 bytes, as they are on the disk
//
//      Many have the wrong name. If there is a ProDOS directory, where it is says which it really is.
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "common_module.h"
#include "storage_module.h"
#include "apple2_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define SECTORS_SIZE    (D2_TRACKS * D2_TRACK_DATA)                                 // 140K
#define NIBBLES_SIZE    (D2_TRACKS * D2_TRACK_SIZE)
#define SAVE_AFTER      (APPLE2_CLOCK)
#define USUAL_VOLUME    (254)
#define HEADER_SIZE     (128)                                                       // Some that have been on a Mac start with their name.
#define HEADER_NAME     (64)
#define DOS_DIRECTORY   (17)
#define PRODOS_IN_ITS_OWN (0x400)                                                   // Where a ProDOS directory is, in each order
#define PRODOS_IN_DOS   (0xB00)

enum { IN_DOS_ORDER,IN_PRODOS_ORDER,IN_BYTES };

static const uint8_t orders[2][D2_SECTORS] = {                                      // Which of the file's each sector of the disk is
    { 0,7,14,6,13,5,12,4,11,3,10,2,9,1,8,15 },{ 0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15 }
};
static char where[D2_DRIVES][FS_MAXFILENAMESIZE+1];
static int kinds[D2_DRIVES];
static int64_t lastUsed = 0;

const char *DSKWhere(int drive) { return where[drive]; }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

/**
 * @brief      Save the tracks that have been written to.
 */
static void _Save(int drive) {
    D2DRIVE *d = &apple2.disk.drive[drive];
    static uint8_t sectors[D2_TRACK_DATA],inOrder[D2_TRACK_DATA];
    bool ok = true;
    int32_t h = -1;
    for (int t = 0;t < D2_TRACKS && d->data != NULL && ok;t++) {
        if (!d->isChanged[t]) continue;
        d->isChanged[t] = false;
        if (h < 0) h = FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE);
        if (h < 0) { ok = false;break; }
        uint8_t *track = d->data + t * D2_TRACK_SIZE;
        if (kinds[drive] == IN_BYTES) { ok = FSSeek(h,t * D2_TRACK_SIZE) >= 0 && FSWrite(h,track,D2_TRACK_SIZE) == D2_TRACK_SIZE;continue; }
        FSSeek(h,t * D2_TRACK_DATA);
        if (FSRead(h,inOrder,D2_TRACK_DATA) != D2_TRACK_DATA) { ok = false;break; }
        for (int s = 0;s < D2_SECTORS;s++) memcpy(sectors + s * 256,inOrder + orders[kinds[drive]][s] * 256,256);
        if (!D2TakeTrack(sectors,track,d->trackSize,t)) LOG("Track %d has sectors that can't be saved",t);
        for (int s = 0;s < D2_SECTORS;s++) memcpy(inOrder + orders[kinds[drive]][s] * 256,sectors + s * 256,256);
        ok = FSSeek(h,t * D2_TRACK_DATA) >= 0 && FSWrite(h,inOrder,D2_TRACK_DATA) == D2_TRACK_DATA;
    }
    if (h >= 0 && FSClose(h) < 0) ok = false;
    if (!ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
}

static bool _HasProDOS(const uint8_t *directory) {                                  // A volume's first block : none before, the next is 3, and its name
    return directory[0] == 0 && directory[1] == 0 && directory[2] == 3 && directory[3] == 0 && (directory[4] & 0xF0) == 0xF0;
}

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    D2DRIVE *d = &apple2.disk.drive[drive];
    uint8_t *tracks = NULL;
    int kind = IN_DOS_ORDER;
    bool hasHeader = false;
    if (name[0] != '\0') {
        const char *type = strrchr(name,'.');
        if (type == NULL) return false;
        if (strcasecmp(type,".nib") == 0) kind = IN_BYTES;
        else if (strcasecmp(type,".po") == 0) kind = IN_PRODOS_ORDER;
        else if (strcasecmp(type,".do") != 0 && strcasecmp(type,".dsk") != 0) return false;
        if (kind != IN_BYTES && size == NIBBLES_SIZE) kind = IN_BYTES;
        const int extra = size - SECTORS_SIZE;
        if ((extra == HEADER_SIZE || extra == HEADER_SIZE * 2) && data[0] == 0 && data[1] < HEADER_NAME) { data += HEADER_SIZE;size -= HEADER_SIZE;hasHeader = true; }
        if (size < ((kind == IN_BYTES) ? NIBBLES_SIZE : SECTORS_SIZE)) return false;
        if (kind != IN_BYTES && _HasProDOS(data + PRODOS_IN_ITS_OWN)) kind = IN_PRODOS_ORDER;
        else if (kind != IN_BYTES && _HasProDOS(data + PRODOS_IN_DOS)) kind = IN_DOS_ORDER;
        tracks = _Allocate(NIBBLES_SIZE);
        if (tracks == NULL) return false;
        if (kind == IN_BYTES) memcpy(tracks,data,NIBBLES_SIZE);
        else {
            static uint8_t sectors[D2_TRACK_DATA];
            const uint8_t *dos = data + DOS_DIRECTORY * D2_TRACK_DATA;              // Its first catalog sector, its version, and its volume's number
            const bool isDOS = kind == IN_DOS_ORDER && dos[1] == DOS_DIRECTORY && dos[2] < D2_SECTORS && dos[3] == 3;
            for (int t = 0;t < D2_TRACKS;t++) {
                for (int s = 0;s < D2_SECTORS;s++) memcpy(sectors + s * 256,data + t * D2_TRACK_DATA + orders[kind][s] * 256,256);
                D2MakeTrack(tracks + t * D2_TRACK_SIZE,sectors,(isDOS && dos[6] != 0) ? dos[6] : USUAL_VOLUME,t);
            }
        }
    }
    _Save(drive);
    free(d->data);
    const int halfTrack = d->halfTrack;
    memset(d,0,sizeof(*d));
    d->halfTrack = halfTrack;d->data = tracks;
    d->isProtected = hasHeader;                                                     // (It would be saved in the wrong place.)
    d->trackSize = (kind == IN_BYTES) ? D2_TRACK_SIZE : D2_BUILT_SIZE;
    kinds[drive] = kind;
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    if (tracks != NULL) A2ShowDisk(true);
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= NIBBLES_SIZE * 2) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) apple2.disk.drive[drive].isProtected = true;
    return isIn;
}

void DSKUpdate(void) {
    if (D2IsTurning(&apple2.disk,A2Clock())) lastUsed = A2Clock();
    if (lastUsed == 0 || A2Clock() - lastUsed < SAVE_AFTER) return;
    lastUsed = 0;
    for (int i = 0;i < D2_DRIVES;i++) _Save(i);
}

void DSKReset(void) { for (int i = 0;i < D2_DRIVES;i++) _Save(i); }
