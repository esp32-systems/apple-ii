// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disk2test.c
//      Purpose :   Tests the Disk II, with no Apple.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "disk2_module.h"

static int wrong = 0;
static void _Check(const char *what,int is,int should) {
    printf("%-60s %5d, should be %5d  %s\n",what,is,should,(is == should) ? "ok" : "WRONG");
    if (is != should) wrong++;
}

static DISK2 d;
static int64_t now = 0;

static uint8_t _Next(void) {                                                        // As a program does : LDA $C0EC, BPL
    uint8_t v;
    do { v = D2Access(&d,12,false,0,now);now += 7; } while (!(v & 0x80));
    now += 12;
    return v;
}

static void _Seek(int track) {                                                      // From wherever it is, as DOS does
    int at = d.drive[0].halfTrack;
    while (at != track * 2) {
        at += (track * 2 > at) ? 1 : -1;
        D2Access(&d,(at & 3) * 2 + 1,false,0,now);now += 20000;
        D2Access(&d,(at & 3) * 2,false,0,now);now += 100;
    }
}

//
//      A .woz file, of tracks made of the same bytes. Those that synchronise have two more bits, which are 0.
//
static uint8_t woz[1536 + D2_TRACKS * 13 * 512];

static void _Put(uint8_t *p,uint32_t v,int bytes) { while (bytes-- > 0) { *p++ = v;v >>= 8; } }

static int _MakeWoz(const uint8_t *tracks) {
    memset(woz,0,sizeof(woz));
    memcpy(woz,"WOZ2\xFF\n\r\n",8);
    memcpy(woz + 12,"INFO",4);_Put(woz + 16,60,4);woz[20] = 2;woz[21] = 1;woz[20 + 39] = 32;
    memcpy(woz + 80,"TMAP",4);_Put(woz + 84,160,4);memset(woz + 88,0xFF,160);
    memcpy(woz + 248,"TRKS",4);_Put(woz + 252,1280 + D2_TRACKS * 13 * 512,4);
    for (int t = 0;t < D2_TRACKS;t++) {
        uint8_t *to = woz + 1536 + t * 13 * 512;
        const uint8_t *from = tracks + t * D2_TRACK_SIZE;
        int bits = 0;
        for (int i = 0;i < D2_BUILT_SIZE;i++) {
            const int run = (i > 0 && from[i - 1] == 0xFF) + (i > 1 && from[i - 2] == 0xFF) + (from[i + 1] == 0xFF) + (from[i + 2] == 0xFF);
            for (int b = 7;b >= 0;b--,bits++) if (from[i] & (1 << b)) to[bits >> 3] |= 0x80 >> (bits & 7);
            if (from[i] == 0xFF && run >= 2) bits += 2;
        }
        for (int q = t * 4 - 1;q <= t * 4 + 1;q++) if (q >= 0) woz[88 + q] = t;
        _Put(woz + 256 + t * 8,3 + t * 13,2);_Put(woz + 258 + t * 8,13,2);_Put(woz + 260 + t * 8,bits,4);
    }
    return sizeof(woz);
}

int main(void) {
    static uint8_t sectors[D2_TRACKS][D2_TRACK_DATA],back[D2_TRACK_DATA],read[D2_TRACK_SIZE * 2];
    for (int t = 0;t < D2_TRACKS;t++) for (int i = 0;i < D2_TRACK_DATA;i++) sectors[t][i] = rand();
    d.drive[0].data = calloc(D2_TRACKS,D2_TRACK_SIZE);d.drive[0].trackSize = D2_BUILT_SIZE;
    int same = 0,legal = 0;
    for (int t = 0;t < D2_TRACKS;t++) {
        uint8_t *track = d.drive[0].data + t * D2_TRACK_SIZE;
        D2MakeTrack(track,sectors[t],254,t);
        if (D2TakeTrack(back,track,D2_BUILT_SIZE,t) && memcmp(back,sectors[t],sizeof(back)) == 0) same++;
        for (int i = 0;i < D2_BUILT_SIZE;i++) legal += track[i] >> 7;
    }
    _Check("Tracks that are the same when they are taken back",same,D2_TRACKS);
    _Check("Bytes with the top bit set",legal,D2_TRACKS * D2_BUILT_SIZE);

    D2Reset(&d);d.drive[0].halfTrack = 40;
    D2Access(&d,9,false,0,now);
    _Seek(0);
    _Check("The head gets to track 0",d.drive[0].halfTrack,0);
    _Seek(17);
    _Check("and to track 17",d.drive[0].halfTrack,34);
    D2Access(&d,14,false,0,now);D2Access(&d,12,false,0,now);
    const int64_t from = now;
    for (int i = 0;i < D2_BUILT_SIZE;i++) read[i] = _Next();
    const double revolution = (double)(now - from) / 1020484 * 1000;
    memcpy(read + D2_BUILT_SIZE,read,D2_BUILT_SIZE);
    _Check("A whole track read as a program does",D2TakeTrack(back,read,D2_BUILT_SIZE,17) && memcmp(back,sectors[17],sizeof(back)) == 0,1);
    _Check("in milliseconds",(int)(revolution + 0.5),199);

    _Check("Not protected",D2Access(&d,13,false,0,now) == 0xFF && (D2Access(&d,14,false,0,now) & 0x80) == 0,1);
    d.drive[0].isProtected = true;
    _Check("Protected",D2Access(&d,14,false,0,now) >> 7,1);
    d.drive[0].isProtected = false;
    D2Access(&d,12,false,0,now);

    static uint8_t new[D2_TRACK_DATA],track[D2_TRACK_SIZE];                         // Write a whole track.
    for (int i = 0;i < D2_TRACK_DATA;i++) new[i] = rand();
    D2MakeTrack(track,new,254,17);
    D2Access(&d,13,false,0,now);
    D2Access(&d,15,true,track[0],now);D2Access(&d,12,false,0,now);now += 32;
    for (int i = 1;i < D2_BUILT_SIZE;i++) { D2Access(&d,13,true,track[i],now);now += 4;D2Access(&d,12,false,0,now);now += 28; }
    D2Access(&d,14,false,0,now);D2Access(&d,12,false,0,now);
    _Check("A whole track written, then taken",D2TakeTrack(back,d.drive[0].data + 17 * D2_TRACK_SIZE,D2_BUILT_SIZE,17) && memcmp(back,new,sizeof(back)) == 0,1);
    _Check("It says that it was changed",d.drive[0].isChanged[17] && !d.drive[0].isChanged[16],1);
    D2Access(&d,8,false,0,now);
    _Check("It still turns when it is turned off",D2IsTurning(&d,now + 500000),1);
    _Check("but not for long",D2IsTurning(&d,now + 1100000),0);

    static D2BITS bits;
    uint8_t *tracks = d.drive[0].data;
    for (int t = 0;t < D2_TRACKS;t++) D2MakeTrack(tracks + t * D2_TRACK_SIZE,sectors[t],254,t);
    const int size = _MakeWoz(tracks);
    _Check("It isn't a .woz",D2ReadWoz(&bits,tracks,D2_TRACK_SIZE),0);
    _Check("A .woz",D2ReadWoz(&bits,woz,size),1);
    d.drive[0].data = woz;d.drive[0].bits = &bits;d.drive[0].isProtected = true;
    D2Access(&d,9,false,0,now);
    int right = 0;
    for (int t = 0;t < D2_TRACKS;t++) {
        _Seek(t);
        D2Access(&d,14,false,0,now);D2Access(&d,12,false,0,now);
        for (int i = 0;i < D2_TRACK_SIZE;i++) read[i] = _Next();
        right += D2TakeTrack(back,read,D2_TRACK_SIZE,t) && memcmp(back,sectors[t],sizeof(back)) == 0;
    }
    _Check("Its tracks, read as a program does",right,D2_TRACKS);
    d.drive[0].data = tracks;d.drive[0].bits = NULL;
    printf("%d wrong\n",wrong);
    return wrong != 0;
}
