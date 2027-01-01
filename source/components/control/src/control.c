// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the Apple from the PC, over the serial link.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the Apple's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK APPLE2CONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      REGS                        OK then the CPU's A X Y S P PC
//      SETREG <reg> <value>        One of them
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, as the 6502 sees them now, but not the chips
//      POKE <address> <data>
//      SWITCHES                    OK <data> : 80STORE, RAMRD, RAMWRT, INTCXROM, ALTZP, SLOTC3ROM, 80COL, ALTCHAR, TEXT, MIXED,
//                                  PAGE2, HIRES, DHIRES, and the language card's read, write and bank 2 ; then the drive that is
//                                  chosen, if it turns, and each one's half track
//      BREAK                       Press RESET
//      RESET [<n> [<model>]]       OK <model> : turn it off and on. n isn't used. The model is 0 a II, 1 a II+, 2 a IIe, 3 an
//                                  enhanced IIe, 4 a IIc
//      JOYSTICK <n> <bits>         Hold a joystick, 1 or 2 : 1 up, 2 down, 4 left, 8 right, 10 and 20 its buttons ; 0 lets go
//      TYPE <text>                 Type it
//      DISK <drive> [<name>]       OK <name> : what is in a drive (0 or 1), or put one in, or - for none.
//                                  2 and 3 are the hard disks
//      PAUSE, RESUME               Stop and start the Apple
//      RUN <frames>                Run that many frames, then pause
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      TURBO [n]                   OK <n> : 1 if the CPU runs as fast as it will go
//      MOUSE <x> <y> <button>      Move the IIc's mouse, by numbers of 16 bits with a sign. The button is 1 if it is down
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      NETWORK [<in>]              OK <state> <address> : 0 off, 1 broken, 2 no cable, 3 no address,
//                                  4 ready. <in> 0 pretends that the cable is out, 1 in
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <cycles> <us busy> <frames> <drawn> <free memory>
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "apple2_machine.h"
#include "network_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

static bool waiting = false;                                                        // For the ROMs : there is no machine
#include "control_shared.h"

// *******************************************************************************************
//
//                                      Apple commands
//
// *******************************************************************************************

static void _Registers(void) {
    const CPUREGISTERS *r = CPUGetRegisters();
    const uint8_t values[] = { *r->a,*r->x,*r->y,*r->s,*r->p };
    _Reply("OK");
    for (int i = 0;i < 5;i++) _AddText(" %02X",values[i]);
    _AddText(" %04X",*r->pc);
}

static void _SetRegister(void) {
    const CPUREGISTERS *now = CPUGetRegisters();
    const struct { const char *name;uint8_t *value; } bytes[] = {
        { "A",now->a },{ "X",now->x },{ "Y",now->y },{ "S",now->s },{ "P",now->p }
    };
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    char *r = arguments[1];
    for (char *p = r;*p != '\0';p++) *p = toupper(*p);
    bool found = false;
    for (int i = 0;i < 5;i++) if (strcmp(r,bytes[i].name) == 0) { *bytes[i].value = value;found = true; }
    if (strcmp(r,"PC") == 0) { *now->pc = value;found = true; }
    if (found) _Reply("OK"); else _Error("register",0);
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = MEMPeek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) MEMPoke(address + i,data[i]);
    _Reply("OK");
}

static void _Type(void) {
    int count = _Bytes(1,data,MAX_DATA - 1);
    if (count < 0) { _Error("arguments",0);return; }
    data[count] = '\0';
    KEYType((char *)data);
    _Reply("OK");
}

static void _Mouse(void) {
    uint32_t dx,dy,isDown;
    if (!_Number(1,&dx) || !_Number(2,&dy) || !_Number(3,&isDown)) { _Error("numbers",0);return; }
    A2MoveMouse((int16_t)dx,(int16_t)dy);A2SetMouseButton(isDown != 0);
    _Reply("OK");
}

static void _Turbo(void) {
    uint32_t on;
    if (_Number(1,&on)) A2SetTurbo(on != 0);
    _Reply("OK");_AddText(" %X",A2GetTurbo());
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > APPLE2_MAX_SPEED) { _Error("arguments",0);return; }
        A2SetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",A2GetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    A2RunFrames(frames);
    A2DrawNextFrame();                                                            // (So a picture is of now.)
    _Reply("OK");
}

static void _Reset(void) {
    uint32_t model;
    if (_Number(2,&model)) {
        if (model >= MODELS || A2MissingROMs(model)[0] != '\0') { _Error("it has no ROMs",0);return; }
        A2SetModel(model);
    }
    A2Reset();
    _Reply("OK");_AddText(" %X",A2GetModel());
}

static void _Joystick(void) {
    uint32_t n,bits;
    if (!_Number(1,&n) || !_Number(2,&bits) || n < 1 || n > 2 || bits > 0x3F) { _Error("arguments",0);return; }
    KEYHoldStick(n - 1,bits);
    _Reply("OK");
}

static void _Disk(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t drive;
    if (!_Number(1,&drive) || drive >= D2_DRIVES + HRD_DRIVES) { _Error("drive",0);return; }
    const bool isHard = drive >= D2_DRIVES;
    if (isHard) drive -= D2_DRIVES;
    if (argumentCount > 2) {
        if (!_Name(2,name)) { _Error("name",0);return; }
        if (strcmp(name,"-") == 0) name[0] = '\0';
        if (!(isHard ? HRDInsert(drive,name) : DSKInsert(drive,name))) { _Error("open",0);return; }
    }
    const char *is = isHard ? HRDWhere(drive) : DSKWhere(drive);
    _Reply("OK ");
    _AddHex((const uint8_t *)is,strlen(is));
}

static void _Switches(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    const DISK2 *d = &apple2.disk;
    const uint8_t values[] = { m->is80Store,m->isAuxRead,m->isAuxWrite,m->isInternal,m->isAuxZero,m->isSlot3,m->is80Columns,m->isAlternate,m->isText,m->isMixed,
                               m->isPage2,m->isHires,m->isDouble,m->isCardRead,m->isCardWrite,m->isBank2,
                               d->selected,D2IsTurning(d,A2Clock()),d->drive[0].halfTrack,d->drive[1].halfTrack };
    _Reply("OK ");
    _AddHex(values,sizeof(values));
}

static void _Statistics(void) {
    const APPLE2STATISTICS *s = A2GetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->cycles,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory());
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK APPLE2CONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (waiting && strcmp(word,"STATUS") == 0) { _Reply("OK 1 0 0");         // Paused
    } else if (waiting && !_IsForFiles(word)) { _Error("it is waiting for its ROMs",0);
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",A2IsPaused());_AddText(" %X",A2FramesLeft());_AddText(" %X",A2GetStatistics()->frames); }
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"BREAK") == 0) { A2PressReset();_Reply("OK"); }
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"JOYSTICK") == 0) _Joystick();
    else if (strcmp(word,"DISK") == 0) _Disk();
    else if (strcmp(word,"SWITCHES") == 0) _Switches();
    else if (strcmp(word,"PAUSE") == 0) { A2Pause(true);A2DrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { A2Pause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"TURBO") == 0) _Turbo();
    else if (strcmp(word,"MOUSE") == 0) _Mouse();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
