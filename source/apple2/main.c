// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Apple II emulator, on the board and on the PC.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -model <name>       ii, ii+, iie, enhanced or iic
//          -load <file>        A disk from the PC : .dsk, .do, .po, .nib, .2mg, .woz or .hdv. It starts
//          -1 -2 <path>        A disk on the storage, in drive 1 or 2
//          -h1 -h2 <path>      A hard disk on the storage
//          -turbo              The CPU as fast as it will go
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save all 128K of RAM when it closes
//          -samples <file>     Save the sound : 16 bit samples, one channel
//          -type <text>        Type this once it is ready. \n is RETURN
//

#include "apple2.h"
#include "apple2_machine.h"
#include "control_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define MOST_LOADED     (33 * 1024 * 1024)

static ROMFILE roms[APPLE2_ROMS + 1] = {                                            // In apple2_machine.h's order, with MAME's names. Which are needed depends on the model
    { "341-0001-00.e0",0x800,true },{ "341-0002-00.e8",0x800,true },{ "341-0003-00.f0",0x800,true },{ "341-0004-00.f8",0x800,true },
    { "341-0011.d0",0x800,true },{ "341-0012.d8",0x800,true },{ "341-0013.e0",0x800,true },{ "341-0014.e8",0x800,true },
    { "341-0015.f0",0x800,true },{ "341-0020-00.f8",0x800,true },{ "341-0036.chr",0x800,true },
    { "342-0135-b.64",0x2000,true },{ "342-0134-a.64",0x2000,true },{ "342-0133-a.chr",0x1000,true },
    { "342-0304-a.e10",0x2000,true },{ "342-0303-a.e8",0x2000,true },{ "342-0265-a.chr",0x1000,true },
    { "a2c.128",0x4000,true },{ "341-0265-a.chr",0x1000,true },{ "341-0027-a.p5",0x100,true },{ NULL }
};
static bool isModelAsked = false;                                                   // With -model

static bool _SavePicture(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) { LOG("Can't write %s",name);return false; }
    VIDRedraw();A2RunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static FILE *samples = NULL;
static void _SaveSample(int16_t s) { if (samples != NULL) fwrite(&s,sizeof(s),1,samples); }

static bool _Load(const char *file) {
    FILE *f = fopen(file,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(file,'/');
    char where[FS_MAXFILENAMESIZE+1];
    name = (name == NULL) ? file : name + 1;
    const char *type = strrchr(name,'.');
    if (type == NULL) type = "";
    int stem = strlen(name) - strlen(type);                                         // A long name is cut short, but not its type, which says what it is.
    const int most = FS_MAXFILENAMESIZE - 1 - (int)strlen(type);
    if (stem > most) stem = (most < 0) ? 0 : most;
    snprintf(where,sizeof(where),"/%.*s%s",stem,name,type);
    const bool ok = size > 0 && (DSKInsertData(0,where,data,size) || HRDInsertData(0,where,data,size));
    free(data);
    return ok;
}

/**
 * @brief      Only the ROMs of the model that is chosen have to be there. If they aren't, use a model that has its own, unless this
 *             one was asked for. If there is none, wait for them.
 *
 * @return     false : they aren't coming.
 */
static bool _CheckROMs(void) {
    const char *missing = A2MissingROMs(A2GetModel());
    if (missing[0] == '\0') return true;
    for (int i = MODELS - 1;i >= 0 && !isModelAsked;i--) {
        if (A2MissingROMs(i)[0] != '\0') continue;
        LOG("There are no ROMs for the %s, so it is the %s",A2ModelName(A2GetModel()),A2ModelName(i));
        A2SetModel(i);
        return true;
    }
    missing = A2MissingROMs(A2GetModel());
    for (int i = 0;i < APPLE2_ROMS;i++) if (strstr(missing,roms[i].name) != NULL) roms[i].isOptional = false;
    CTLSetWaiting(true);
    if (!ROMLoad("apple-ii",roms,CTLUpdate)) return false;
    A2SetROMs(roms);
    CTLSetWaiting(false);
    return true;
}

static void _SetModel(const char *name) {
    static const char *names[MODELS] = { "ii","ii+","iie","enhanced","iic" };
    for (int i = 0;i < MODELS;i++) if (strcasecmp(name,names[i]) == 0) { A2SetModel(i);isModelAsked = true;return; }
    LOG("There is no %s : it can be ii, ii+, iie, enhanced or iic",name);
}

int MAINPROGRAM(void) {
    uint32_t wanted = 0;
    const char *picture = NULL,*dump = NULL,*text = NULL;
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!A2Initialise()) { LOG("Not enough memory");return 1; }
    if (!ROMLoad("apple-ii",roms,CTLUpdate)) return 1;
    A2SetROMs(roms);
    if (!AUDInitialise(SNDGetSampleFrequency())) return 1;
    SNDSetSource(AUDFill);
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    for (int i = 0;i < COMArgumentCount();i++) if (strcmp(COMArgument(i),"-turbo") == 0) A2SetTurbo(true);
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-model") == 0) _SetModel(value);
        if (strcmp(option,"-speed") == 0) A2SetSpeed(atoi(value));
        if (strcmp(option,"-frames") == 0) wanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) picture = value;
        if (strcmp(option,"-dump") == 0) dump = value;
        if (strcmp(option,"-type") == 0) text = value;
        if ((strcmp(option,"-1") == 0 || strcmp(option,"-2") == 0) && !DSKInsert(option[1] - '1',value)) LOG("%s can't be used as a disk",value);
        if ((strcmp(option,"-h1") == 0 || strcmp(option,"-h2") == 0) && !HRDInsert(option[2] - '1',value)) LOG("%s can't be used as a hard disk",value);
        if (strcmp(option,"-load") == 0) { if (!_Load(value)) { LOG("%s can't be loaded",value);return 1; } }
        if (strcmp(option,"-samples") == 0) { samples = fopen(value,"wb");AUDSetTap(_SaveSample); }
    }
    if (!_CheckROMs()) return 1;
    INPRestart();
    if (text != NULL) INPTypeWhenReady(text);
    const APPLE2STATISTICS *s = A2GetStatistics();
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (A2Update()) {
            INPFrame();
            if (wanted != 0 && s->frames >= wanted) goto done;
            if (!A2IsFlatOut() || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        COMUpdate();
    }
done:
    HRDFlush();
    DSKReset();                                                                     // (It saves what was written.)
    if (samples != NULL) fclose(samples);
    if (dump != NULL) { FILE *f = fopen(dump,"wb");if (f != NULL) { fwrite(apple2Memory.ram,1,APPLE2_RAM,f);fclose(f); } }
    return (picture == NULL || _SavePicture(picture)) ? 0 : 1;
}
