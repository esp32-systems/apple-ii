// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disk2.c
//      Purpose :   The Disk II controller, with its two drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A track is a ring of bytes, as they are on the disk, each with its top bit set. One goes past every 32
//      microseconds, which isn't a whole number of cycles. (If it was, a program that missed one would miss it every time round.)
//      The controller shifts bits into a latch, and when the top bit gets to the top it is held for a while. So a program looks
//      again and again until the top bit is set.
//
//      Those for synchronising, $FF, have two more bits, which are 0. So they take 40, and are held for longer. Without
//      that some loaders are always out of step, and never find a sector. (Moon Patrol's.) A file doesn't say which are, so it is
//      any that are in a run of four. (A header can have two that aren't, and its reader is quick enough to read a long one twice.)
//
//      A byte that no program has had stays for longer than it does on a real one. Some loaders do so much between two bytes
//      that whether they are in time for the second is chance, and they only try for a second. (Moon Patrol's and Sherwood
//      Forest's.) One that has been had goes when it should, so none is had twice.
//
//      Writing puts one byte after another, however long each took.
//

#include <string.h>
#include "disk2_module.h"

#define PART            (64)                                                        // Of a cycle. The disk's times are in these.
#define BIT_TIME        (261)                                                       // 4 microseconds
#define BYTE_TIME       (BIT_TIME * 8)
#define SYNC_TIME       (BIT_TIME * 2)                                              // More, for one that synchronises
#define HELD_TIME       (BIT_TIME * 2)                                                        // A byte stays in the latch until this much of the next. (From the state machine's ROM)
#define LATE_TIME       (PART * 14)                                                 // Longer, if no program has had it. (See above.)
#define SYNC_RUN        (4)
#define LONG_AGO        (BYTE_TIME * D2_TRACK_SIZE)
#define SYNC            (0xFF)
#define SPIN_CYCLES     (1020484)
#define MOST_HALF       (D2_TRACKS * 2 - 1)

void D2Reset(DISK2 *d) {
    d->phases = 0;d->isOn = d->q6 = d->q7 = false;d->selected = 0;d->offAt = d->base = 0;d->start = 0;d->latch = 0;
    d->lastRead = INT64_MIN / 2;
}

bool KEEPINRAM(D2IsTurning)(const DISK2 *d,int64_t now) { return d->isOn || now < d->offAt; }

/**
 * @brief      A magnet has changed, with the drive on. The head goes towards the one that is on, if it is next to where it is.
 */
static void _Step(DISK2 *d) {
    D2DRIVE *v = &d->drive[d->selected];
    const int at = v->halfTrack & 3;
    int way = 0;
    if (d->phases & (1 << ((at + 1) & 3))) way++;
    if (d->phases & (1 << ((at + 3) & 3))) way--;
    v->halfTrack += way;
    if (v->halfTrack < 0) v->halfTrack = 0;
    if (v->halfTrack > MOST_HALF) v->halfTrack = MOST_HALF;
}

/**
 * @return     How long one of a track's bytes takes to go past.
 */
static inline int _Length(const uint8_t *track,int size,int at) {
    if (track[at] != SYNC) return BYTE_TIME;
    int run = 1;
    for (int i = at,n = 1;n < SYNC_RUN;n++) { i = (i == 0) ? size - 1 : i - 1;if (track[i] != SYNC) break;run++; }
    for (int i = at,n = 1;n < SYNC_RUN;n++) { i = (i == size - 1) ? 0 : i + 1;if (track[i] != SYNC) break;run++; }
    return (run >= SYNC_RUN) ? BYTE_TIME + SYNC_TIME : BYTE_TIME;
}

/**
 * @brief      Bring the position up to date, so that start is the byte coming in, and base is when it began.
 */
static void _Turn(DISK2 *d,const D2DRIVE *v,int64_t now) {
    now *= PART;
    if (now < d->base) d->base = now;
    const uint8_t *track = v->data + (v->halfTrack >> 1) * D2_TRACK_SIZE;
    int64_t left = now - d->base;
    if (left > LONG_AGO) left = left % LONG_AGO + BYTE_TIME;                      // Nobody can tell just where it is.
    for (int n = _Length(track,v->trackSize,d->start);left >= n;n = _Length(track,v->trackSize,d->start)) {
        left -= n;
        if (++d->start >= v->trackSize) d->start = 0;
    }
    d->base = now - left;
}

static uint8_t KEEPINRAM(_Read)(DISK2 *d,int64_t now) {
    static uint32_t noise = 1;
    const D2DRIVE *v = &d->drive[d->selected];
    d->lastRead = now;
    if (!D2IsTurning(d,now)) return d->latch;
    if (v->data == NULL) { noise = noise * 1103515245 + 12345;return noise >> 16; } // No disk : anything
    _Turn(d,v,now);
    const uint8_t *track = v->data + (v->halfTrack >> 1) * D2_TRACK_SIZE;
    const int in = (int)(now * PART - d->base),last = (d->start == 0) ? v->trackSize - 1 : d->start - 1;
    if (in < ((d->seen == last) ? HELD_TIME : LATE_TIME)) { d->latch = track[last];d->seen = last; }
    else if (in < BYTE_TIME) d->latch = track[d->start] >> (8 - in / BIT_TIME);
    else { d->latch = track[d->start];d->seen = d->start; }
    return d->latch;
}

static void _Write(DISK2 *d,uint8_t data,int64_t now) {
    D2DRIVE *v = &d->drive[d->selected];
    if (v->data == NULL || v->isProtected || !D2IsTurning(d,now)) return;
    const int track = v->halfTrack >> 1;
    v->data[track * D2_TRACK_SIZE + d->start] = data;
    v->isChanged[track] = true;
    d->start = (d->start + 1) % v->trackSize;d->base = now * PART;
}

uint8_t KEEPINRAM(D2Access)(DISK2 *d,int reg,bool isWrite,uint8_t data,int64_t now) {
    const D2DRIVE *v = &d->drive[d->selected];
    switch (reg & 15) {
        case 0: case 2: case 4: case 6:
            d->phases &= ~(1 << ((reg >> 1) & 3));if (D2IsTurning(d,now)) _Step(d);break;
        case 1: case 3: case 5: case 7:
            d->phases |= 1 << ((reg >> 1) & 3);if (D2IsTurning(d,now)) _Step(d);break;
        case 8:     if (d->isOn) d->offAt = now + SPIN_CYCLES;d->isOn = false;break;
        case 9:     if (!D2IsTurning(d,now)) d->base = now * PART;d->isOn = true;break;
        case 10:    d->selected = 0;break;
        case 11:    d->selected = 1;break;
        case 12:    d->q6 = false;break;
        case 13:    d->q6 = true;break;
        case 14:    d->q7 = false;break;
        case 15:
            if (!d->q7 && v->data != NULL) _Turn(d,v,now);                          // Writing starts here.
            d->q7 = true;break;
    }
    if (d->q7) {
        if (isWrite && d->q6) _Write(d,data,now);
        return data;
    }
    if (reg & 1) return 0xFF;                                                       // Only even ones show the latch.
    if (d->q6) return (v->isProtected || v->data == NULL) ? 0x80 : 0;
    return (reg == 12) ? _Read(d,now) : d->latch;
}

// *******************************************************************************************
//
//                                          Tracks
//
// *******************************************************************************************

static const uint8_t codes[64] = {                                                  // The bytes that can be on a disk, for each 6 bits
    0x96,0x97,0x9A,0x9B,0x9D,0x9E,0x9F,0xA6,0xA7,0xAB,0xAC,0xAD,0xAE,0xAF,0xB2,0xB3,0xB4,0xB5,0xB6,0xB7,0xB9,0xBA,0xBB,0xBC,
    0xBD,0xBE,0xBF,0xCB,0xCD,0xCE,0xCF,0xD3,0xD6,0xD7,0xD9,0xDA,0xDB,0xDC,0xDD,0xDE,0xDF,0xE5,0xE6,0xE7,0xE9,0xEA,0xEB,0xEC,
    0xED,0xEE,0xEF,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF9,0xFA,0xFB,0xFC,0xFD,0xFE,0xFF
};

#define TWOS            (86)                                                        // Of a sector's 342 : the bottom two bits of three bytes, in each

static uint8_t *_Fill(uint8_t *p,int count) { memset(p,SYNC,count);return p + count; }
static uint8_t *_Four(uint8_t *p,uint8_t d) { *p++ = (d >> 1) | 0xAA;*p++ = d | 0xAA;return p; }
static uint8_t *_Mark(uint8_t *p,uint8_t a,uint8_t b,uint8_t c) { *p++ = a;*p++ = b;*p++ = c;return p; }
static int _Swap(int two) { return ((two & 1) << 1) | (two >> 1); }

void D2MakeTrack(uint8_t *to,const uint8_t *sectors,int volume,int track) {
    uint8_t *p = _Fill(to,D2_BUILT_SIZE - D2_SECTORS * 381);
    for (int s = 0;s < D2_SECTORS;s++) {
        const uint8_t *from = sectors + s * 256;
        p = _Mark(p,0xD5,0xAA,0x96);
        p = _Four(_Four(_Four(_Four(p,volume),track),s),volume ^ track ^ s);
        p = _Fill(_Mark(p,0xDE,0xAA,0xEB),4);
        p = _Mark(p,0xD5,0xAA,0xAD);
        uint8_t all[TWOS + 256];
        memset(all,0,TWOS);
        for (int i = 0;i < 256;i++) {
            all[TWOS + i] = from[i] >> 2;
            all[i % TWOS] |= _Swap(from[i] & 3) << (i / TWOS * 2);
        }
        uint8_t last = 0;
        for (int i = 0;i < TWOS + 256;i++) { *p++ = codes[all[i] ^ last];last = all[i]; }
        *p++ = codes[last];
        p = _Fill(_Mark(p,0xDE,0xAA,0xEB),14);
    }
}

bool D2TakeTrack(uint8_t *sectors,const uint8_t *from,int size,int track) {
    static uint8_t back[256];
    if (back[0x96] == 0 && back[0x97] == 0) for (int i = 0;i < 64;i++) back[codes[i]] = i;
    #define AT(n)   (from[(n) % size])
    uint16_t found = 0;
    int sector = -1;
    for (int i = 0;i < size * 2 && found != 0xFFFF;i++) {                          // Twice round : one can be across the join.
        if (AT(i) != 0xD5 || AT(i + 1) != 0xAA) continue;
        if (AT(i + 2) == 0x96) {
            const int isTrack = ((AT(i + 5) << 1) | 1) & AT(i + 6);
            sector = ((AT(i + 7) << 1) | 1) & AT(i + 8);
            if (isTrack != track || sector >= D2_SECTORS) sector = -1;
        } else if (AT(i + 2) == 0xAD && sector >= 0) {
            uint8_t all[TWOS + 256],last = 0;
            for (int n = 0;n < TWOS + 256;n++) all[n] = last ^= back[AT(i + 3 + n)];
            if (last != back[AT(i + 3 + TWOS + 256)]) continue;                     // It has a mistake in it.
            for (int n = 0;n < 256;n++) sectors[sector * 256 + n] = (all[TWOS + n] << 2) | _Swap((all[n % TWOS] >> (n / TWOS * 2)) & 3);
            found |= 1 << sector;sector = -1;
        }
    }
    return found == 0xFFFF;
}
