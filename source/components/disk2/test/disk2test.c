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
    printf("%d wrong\n",wrong);
    return wrong != 0;
}
