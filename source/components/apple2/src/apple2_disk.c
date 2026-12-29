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
//          .2mg            Any of those, after a header
//          .woz            The bits that are on the disk, which protected ones need. It can't be written to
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
#define SHORT_BY        256                                                         // A copy can lack less than this, a sector
#define NIBBLES_SIZE    (D2_TRACKS * D2_TRACK_SIZE)
#define MOST_FILE       (1024 * 1024)                                               // A .woz has the most
#define SAVE_AFTER      (APPLE2_CLOCK)
#define USUAL_VOLUME    (254)
#define HEADER_SIZE     (128)                                                       // Some that have been on a Mac start with their name.
#define HEADER_NAME     (64)
#define DOS_DIRECTORY   (17)
#define CATALOG_SURE    (4)                                                         // Sectors of DOS's catalog that must agree
#define PRODOS_IN_ITS_OWN (0x400)                                                   // Where a ProDOS directory is, in each order
#define PRODOS_IN_DOS   (0xB00)

enum { IN_DOS_ORDER = A2FILE_DOS,IN_PRODOS_ORDER = A2FILE_PRODOS,IN_BYTES = A2FILE_NIBBLES };

static const uint8_t orders[2][D2_SECTORS] = {                                      // Which of the file's each sector of the disk is
    { 0,7,14,6,13,5,12,4,11,3,10,2,9,1,8,15 },{ 0,8,1,9,2,10,3,11,4,12,5,13,6,14,7,15 }
};
static char where[D2_DRIVES][FS_MAXFILENAMESIZE+1];
static int kinds[D2_DRIVES],starts[D2_DRIVES];                                      // starts : after any header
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
    for (int t = 0;t < D2_TRACKS && d->data != NULL && d->bits == NULL && ok;t++) {
        if (!d->isChanged[t]) continue;
        d->isChanged[t] = false;
        if (h < 0) h = FSOpenMode(where[drive],FSMODE_READ | FSMODE_WRITE);
        if (h < 0) { ok = false;break; }
        uint8_t *track = d->data + t * D2_TRACK_SIZE;
        if (kinds[drive] == IN_BYTES) { ok = FSSeek(h,starts[drive] + t * D2_TRACK_SIZE) >= 0 && FSWrite(h,track,D2_TRACK_SIZE) == D2_TRACK_SIZE;continue; }
        FSSeek(h,starts[drive] + t * D2_TRACK_DATA);
        memset(inOrder,0,D2_TRACK_DATA);
        if (FSRead(h,inOrder,D2_TRACK_DATA) <= D2_TRACK_DATA - SHORT_BY) { ok = false;break; }
        for (int s = 0;s < D2_SECTORS;s++) memcpy(sectors + s * 256,inOrder + orders[kinds[drive]][s] * 256,256);
        if (!D2TakeTrack(sectors,track,d->trackSize,t)) LOG("Track %d has sectors that can't be saved",t);
        for (int s = 0;s < D2_SECTORS;s++) memcpy(inOrder + orders[kinds[drive]][s] * 256,sectors + s * 256,256);
        ok = FSSeek(h,starts[drive] + t * D2_TRACK_DATA) >= 0 && FSWrite(h,inOrder,D2_TRACK_DATA) == D2_TRACK_DATA;
    }
    if (h >= 0 && FSClose(h) < 0) ok = false;
    if (!ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
}

static bool _HasProDOS(const uint8_t *directory) {                                  // A volume's first block : none before, the next is 3, and its name
    return directory[0] == 0 && directory[1] == 0 && directory[2] == 3 && directory[3] == 0 && (directory[4] & 0xF0) == 0xF0;
}

/**
 * @brief      The name of a file can say the wrong order. A DOS 3.3 disk shows which it is : each sector of its catalog says that the one
 *             before it is next, from 15 down to 1, and that is only so when they are read in the right order.
 *
 * @return     The order that the file is in, or the one that was given if the catalog doesn't say
 */
static int _OrderOfDOS(const uint8_t *data,int kind) {
    const uint8_t *track = data + DOS_DIRECTORY * D2_TRACK_DATA;
    int right[2] = { 0,0 };
    if (track[1] != DOS_DIRECTORY || track[3] != 3) return kind;
    for (int s = 2;s < D2_SECTORS - 1;s++) for (int i = 0;i < 2;i++) {              // (15 is in the same place in both.)
        const uint8_t *in = track + ((i == IN_DOS_ORDER) ? s : D2_SECTORS - 1 - s) * 256;
        if (in[1] == DOS_DIRECTORY && in[2] == s - 1) right[i]++;
    }
    if (right[IN_DOS_ORDER] >= CATALOG_SURE && right[IN_PRODOS_ORDER] == 0) return IN_DOS_ORDER;
    if (right[IN_PRODOS_ORDER] >= CATALOG_SURE && right[IN_DOS_ORDER] == 0) return IN_PRODOS_ORDER;
    return kind;
}

static uint32_t _Long(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

/**
 * @brief      Look for a header. A .2mg file has one, and some that have been on a Mac start with their name.
 */
bool A2ReadHeader(A2FILE *f,const uint8_t *data,int size) {
    enum { IMAGE_HEADER = 64,KIND = 0x0C,FLAGS = 0x10,AT = 0x18,LENGTH = 0x1C };
    if (size >= IMAGE_HEADER && memcmp(data,"2IMG",4) == 0) {
        const uint32_t kind = _Long(data + KIND),at = _Long(data + AT),length = _Long(data + LENGTH);
        if (kind > A2FILE_NIBBLES || at < IMAGE_HEADER || at >= (uint32_t)size) return false;
        f->kind = kind;f->at = at;f->size = (length == 0 || length > size - at) ? size - at : length;
        f->isProtected = data[FLAGS + 3] & 0x80;
        return true;
    }
    const int extra = size - SECTORS_SIZE;
    if ((extra != HEADER_SIZE && extra != HEADER_SIZE * 2) || data[0] != 0 || data[1] >= HEADER_NAME) return false;
    f->kind = A2FILE_UNKNOWN;f->at = HEADER_SIZE;f->size = size - HEADER_SIZE;f->isProtected = false;
    return true;
}

/**
 * @brief      Make an empty disk's file : DOS 3.3's list of what is free, and its catalog. It can't start.
 */
bool DSKCreate(const char *name) {
    enum { FREE_AT = 0x38,VOLUME_AT = 6,PAIRS_AT = 0x27,LAST_AT = 0x30,SIZE_AT = 0x34 };
    uint8_t *track = calloc(1,D2_TRACK_DATA);
    int32_t h = (STGIsAvailable() && track != NULL) ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0;
    for (int t = 0;t < D2_TRACKS && ok;t++) {
        memset(track,0,D2_TRACK_DATA);
        if (t == DOS_DIRECTORY) {
            track[1] = DOS_DIRECTORY;track[2] = D2_SECTORS - 1;track[3] = 3;track[VOLUME_AT] = USUAL_VOLUME;track[PAIRS_AT] = 122;
            track[LAST_AT] = DOS_DIRECTORY;track[LAST_AT + 1] = 1;track[SIZE_AT] = D2_TRACKS;track[SIZE_AT + 1] = D2_SECTORS;track[SIZE_AT + 3] = 1;
            for (int i = 1;i < D2_TRACKS;i++) if (i != DOS_DIRECTORY) track[FREE_AT + i * 4] = track[FREE_AT + i * 4 + 1] = 0xFF;
            for (int s = 2;s < D2_SECTORS;s++) { track[s * 256 + 1] = DOS_DIRECTORY;track[s * 256 + 2] = s - 1; }
        }
        ok = FSWrite(h,track,D2_TRACK_DATA) == D2_TRACK_DATA;
    }
    free(track);
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    return ok;
}

/**
 * @return     The volume that each sector says it is of. DOS starts by reading the rest of itself, and asks for the volume that it was put
 *             on. Its catalog can say another, if it was changed or copied from elsewhere.
 */
static int _Volume(const uint8_t *data,bool isDOS,int kind) {
    enum { TABLE_AT = 0xE8 };                                                       // In what DOS has at $B700, which is sector 1 : what it asks RWTS for
    const uint8_t *start = data + ((kind == IN_DOS_ORDER) ? 1 : D2_SECTORS - 2) * 256,*table = start + TABLE_AT;
    if (!isDOS) return USUAL_VOLUME;
    if (start[0] == 0x8E && start[1] == 0xE9 && table[0] == 1 && table[1] == 0x60 && table[3] != 0) return table[3];
    const int volume = data[DOS_DIRECTORY * D2_TRACK_DATA + 6];
    return (volume != 0) ? volume : USUAL_VOLUME;
}

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    D2DRIVE *d = &apple2.disk.drive[drive];
    uint8_t *tracks = NULL;
    D2BITS *bits = NULL;
    A2FILE image = { IN_DOS_ORDER,0,size,false };
    int kind = IN_DOS_ORDER;
    if (name[0] != '\0' && size < SECTORS_SIZE && size > SECTORS_SIZE - SHORT_BY) { // A copy that lost its last few bytes : they are 0.
        uint8_t *whole = _Allocate(SECTORS_SIZE);
        if (whole == NULL) return false;
        memcpy(whole,data,size);
        const bool ok = DSKInsertData(drive,name,whole,SECTORS_SIZE);
        free(whole);
        return ok;
    }
    if (name[0] != '\0') {
        const char *type = strrchr(name,'.');
        if (type == NULL) return false;
        if (strcasecmp(type,".nib") == 0) kind = IN_BYTES;
        else if (strcasecmp(type,".po") == 0) kind = IN_PRODOS_ORDER;
        else if (strcasecmp(type,".woz") == 0) {
            bits = _Allocate(sizeof(*bits));tracks = _Allocate(size);
            if (bits == NULL || tracks == NULL || !D2ReadWoz(bits,data,size)) { free(bits);free(tracks);return false; }
            memcpy(tracks,data,size);
            image.isProtected = true;
        }
        else if (strcasecmp(type,".do") != 0 && strcasecmp(type,".dsk") != 0 && strcasecmp(type,".2mg") != 0) return false;
        if (bits == NULL && A2ReadHeader(&image,data,size)) {
            data += image.at;size = image.size;
            if (image.kind != A2FILE_UNKNOWN) kind = image.kind;
        } else if (strcasecmp(type,".2mg") == 0) return false;
        if (kind != IN_BYTES && size == NIBBLES_SIZE) kind = IN_BYTES;
    }
    if (name[0] != '\0' && bits == NULL) {
        if (size != SECTORS_SIZE && size > NIBBLES_SIZE * 2) return false;          // (It is for a hard disk.)
        if (size < ((kind == IN_BYTES) ? NIBBLES_SIZE : SECTORS_SIZE)) return false;
        if (kind != IN_BYTES && _HasProDOS(data + PRODOS_IN_ITS_OWN)) kind = IN_PRODOS_ORDER;
        else if (kind != IN_BYTES && _HasProDOS(data + PRODOS_IN_DOS)) kind = IN_DOS_ORDER;
        else if (kind != IN_BYTES) kind = _OrderOfDOS(data,kind);
        tracks = _Allocate(NIBBLES_SIZE);
        if (tracks == NULL) return false;
        if (kind == IN_BYTES) memcpy(tracks,data,NIBBLES_SIZE);
        else {
            static uint8_t sectors[D2_TRACK_DATA];
            const uint8_t *dos = data + DOS_DIRECTORY * D2_TRACK_DATA;              // Where its catalog starts, and its version (the same place in both orders)
            const bool isDOS = dos[1] == DOS_DIRECTORY && dos[2] < D2_SECTORS && dos[3] == 3;
            const int volume = _Volume(data,isDOS,kind);
            for (int t = 0;t < D2_TRACKS;t++) {
                for (int s = 0;s < D2_SECTORS;s++) memcpy(sectors + s * 256,data + t * D2_TRACK_DATA + orders[kind][s] * 256,256);
                D2MakeTrack(tracks + t * D2_TRACK_SIZE,sectors,volume,t);
            }
        }
    }
    _Save(drive);
    free(d->data);free(d->bits);
    const int halfTrack = d->halfTrack;
    memset(d,0,sizeof(*d));
    d->halfTrack = halfTrack;d->data = tracks;
    d->bits = bits;d->isProtected = image.isProtected;
    d->trackSize = (kind == IN_BYTES) ? D2_TRACK_SIZE : D2_BUILT_SIZE;
    kinds[drive] = kind;starts[drive] = image.at;
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    if (tracks != NULL) A2ShowDisk(true);
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_FILE) ? _Allocate(size) : NULL;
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
