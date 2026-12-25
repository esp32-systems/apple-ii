// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_machine.c
//      Purpose :   The Apple II : its switches, chips' addresses, reset, and a frame.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is run a line at a time, of 65 cycles : 25 with no picture, then a byte in each of the other 40. In a line, the CPU is
//      run up to the next time that the Mockingboard could interrupt. The picture is fetched as far as it has got whenever a
//      switch changes it, and at the end of the line.
//
//      A frame starts with the first line of the picture. There are 192, then 70 without.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "apple2_machine.h"

#define ACCESS          (3)                                                         // Cycles from the start of an instruction to when it uses a chip, usually
#define BLANK           (25)                                                        // Cycles at the start of a line
#define NO_DISK_FRAMES  (180)                                                       // From a restart. A IIc has looked for a disk by now.
#define FLASH_FRAMES    (16)
#define PADDLE_CYCLES   (11)                                                        // For each step of a joystick
#define PADDLE_FIRST    (8)
#define LOADING_CYCLES  (40000)                                                     // Since the disk was last read
#define TOP             (0x80)                                                      // The bit that a switch is read in
#define IS_IIC          (apple2.model == MODEL_IIC)

APPLE2 apple2;
static ROMFILE roms[APPLE2_ROMS];
static int64_t now = 0,sliceEnd = 0,lineStart = 0;
static bool running = false,drawing = false;
static int line = 0,drawn = 0;                                                      // Of the picture, and how many columns of it have been fetched
static uint32_t frame = 0;
static PICLINE picture;
static uint8_t paddles[4] = { 127,127,127,127 };
static bool buttons[3];

int64_t A2Clock(void) { return now; }
void A2SetPaddle(int n,int value) { paddles[n] = value; }
void A2SetButton(int n,bool isDown) { buttons[n] = isDown; }
bool KEEPINRAM(A2IsLoading)(void) { return D2IsTurning(&apple2.disk,now) && now - apple2.disk.lastRead < LOADING_CYCLES && apple2.disk.drive[apple2.disk.selected].data != NULL; }

// *******************************************************************************************
//
//                                          The picture
//
// *******************************************************************************************

static inline uint16_t _TextAddress(int y,int column) { return 0x400 + ((y & 0x38) << 4) + (y >> 6) * 40 + column; }
static inline uint16_t _HiresAddress(int y,int column) { return 0x2000 + ((y & 7) << 10) + ((y & 0x38) << 4) + (y >> 6) * 40 + column; }

/**
 * @return     PIC_xxx, for this line as the switches are now.
 */
static uint8_t KEEPINRAM(_Kind)(void) {
    const APPLE2MEMORY *m = &apple2Memory;
    const bool isWide = m->is80Columns;
    if (m->isText || (m->isMixed && line >= 160))
        return (isWide ? PIC_TEXT80 : PIC_TEXT40) | (m->isAlternate ? PIC_ALTERNATE : (frame & FLASH_FRAMES) ? PIC_FLASHED : 0);
    const bool isDouble = isWide && m->isDouble;
    return m->isHires ? (isDouble ? PIC_DHIRES : PIC_HIRES) : isDouble ? PIC_DLORES : PIC_LORES;
}

/**
 * @brief      Fetch this line's bytes up to a time.
 */
static void KEEPINRAM(_DrawTo)(int64_t time) {
    if (!drawing) return;
    int to = (int)(time - lineStart) - BLANK;
    if (to > PIC_COLUMNS) to = PIC_COLUMNS;
    if (drawn >= to) return;
    const APPLE2MEMORY *m = &apple2Memory;
    const uint8_t kind = _Kind();
    const bool isPage2 = m->isPage2 && !m->is80Store,isHires = (kind & PIC_KIND) >= PIC_HIRES;
    const uint16_t a = isHires ? _HiresAddress(line,0) + (isPage2 ? 0x2000 : 0) : _TextAddress(line,0) + (isPage2 ? 0x400 : 0);
    const uint8_t *from = m->ram + a;
    for (;drawn < to;drawn++) {
        picture.kind[drawn] = kind;
        picture.main[drawn] = from[drawn];picture.aux[drawn] = from[drawn + APPLE2_AUX];
    }
}

/**
 * @return     What the picture is fetching, which is what is on the bus when nothing else is.
 */
static uint8_t KEEPINRAM(_Floating)(int64_t time) {
    const APPLE2MEMORY *m = &apple2Memory;
    int cycle = (int)(time - lineStart),y = line;
    if (cycle >= APPLE2_LINE) { cycle -= APPLE2_LINE;y++; }
    const bool isPage2 = m->isPage2 && !m->is80Store;
    const int column = (cycle < BLANK) ? 0 : cycle - BLANK;
    if (m->isHires && !m->isText && !(m->isMixed && y >= 160)) return m->ram[_HiresAddress(y & 0xFF,column) + (isPage2 ? 0x2000 : 0)];
    return m->ram[_TextAddress(y & 0xFF,column) + (isPage2 ? 0x400 : 0)];
}

// *******************************************************************************************
//
//                                       The Mockingboard
//
// *******************************************************************************************

//
//      Two 6522s, at $C400 and $C480, each with a sound chip. Port A is its data. Port B's bottom two bits say what to do with
//      it, and the third resets it.
//
#define CARD_OF(a)      (((a) >> 7) & 1)
#define SELECT_READ     (1)
#define SELECT_WRITE    (2)
#define SELECT_REGISTER (3)

static bool isAsserted = false;

/**
 * @brief      While an interrupt is on, the CPU is run without looking for the next. So when it goes off, look again.
 */
static void KEEPINRAM(_CheckInterrupt)(int64_t t) {
    bool is = IS_IIC && apple2.isVBL && apple2.canVBL;
    if (!IS_IIC) for (int i = 0;i < APPLE2_CARDS;i++) is |= VIAInterrupt(&apple2.via[i],t);
    if (isAsserted && !is) CPUStop();
    isAsserted = is;
    CPUSetIRQ(is);
}

static void _ResetSound(int64_t t) {
    for (int i = 0;i < APPLE2_CARDS;i++) { VIAReset(&apple2.via[i],t);AYReset(&apple2.ay[i]);apple2.ayRegister[i] = 0; }
    AUDReset(t);
}

static void KEEPINRAM(_SoundOutputs)(int n,int64_t t) {
    VIA *v = &apple2.via[n];
    const uint8_t b = VIAGetPortOutputs(v,VIA_PORT_B,t),a = VIAGetPortOutputs(v,VIA_PORT_A,t);
    if (!(b & 4)) {
        for (int r = 0;r < 16;r++) { AYWrite(&apple2.ay[n],r,0);AUDWrite(n * 16 + r,0,t); }
        return;
    }
    const int reg = apple2.ayRegister[n];
    switch (b & 3) {
        case SELECT_REGISTER:   apple2.ayRegister[n] = a & 15;break;
        case SELECT_WRITE:      AYWrite(&apple2.ay[n],reg,a);AUDWrite(n * 16 + reg,a,t);break;
        case SELECT_READ:       VIASetPortInputs(v,VIA_PORT_A,apple2.ay[n].reg[reg] & AYMask(reg),t);break;
    }
}

// *******************************************************************************************
//
//                                         The switches
//
// *******************************************************************************************

/**
 * @brief      $C000 to $C00F, when they are written to.
 */
static void KEEPINRAM(_SetMemory)(int reg,int64_t t) {
    APPLE2MEMORY *m = &apple2Memory;
    bool *switches[8] = { &m->is80Store,&m->isAuxRead,&m->isAuxWrite,&m->isInternal,&m->isAuxZero,&m->isSlot3,&m->is80Columns,&m->isAlternate };
    bool *which = switches[reg >> 1];
    const bool is = reg & 1;
    if (*which == is) return;
    if (which == &m->is80Store || reg >= 12) _DrawTo(t);
    *which = is;
    if (reg < 12) MEMMapAll();
}

/**
 * @brief      $C050 to $C05F. Reading or writing does it.
 */
static void KEEPINRAM(_SetPicture)(int reg,int64_t t) {
    APPLE2MEMORY *m = &apple2Memory;
    const bool is = reg & 1;
    if (IS_IIC && !apple2.isIOUOff && reg >= 8) {                                   // The mouse's, and whether the picture can interrupt
        if ((reg >> 1) == 5) { apple2.canVBL = is;if (!is) apple2.isVBL = false;_CheckInterrupt(t); }
        return;
    }
    _DrawTo(t);
    switch (reg >> 1) {
        case 0:     m->isText = is;break;
        case 1:     m->isMixed = is;break;
        case 2:     m->isPage2 = is;if (m->is80Store) MEMMapScreen();break;
        case 3:     m->isHires = is;if (m->is80Store) MEMMapScreen();break;
        case 7:     if (IS_IIE(apple2.model)) m->isDouble = !is;break;
    }
}

/**
 * @return     $C011 to $C01F, a IIe's : how the switches are.
 */
static bool KEEPINRAM(_Switch)(int reg) {
    const APPLE2MEMORY *m = &apple2Memory;
    switch (reg) {
        case 1:     return m->isBank2;
        case 2:     return m->isCardRead;
        case 3:     return m->isAuxRead;
        case 4:     return m->isAuxWrite;
        case 5:     return IS_IIC ? false : m->isInternal;                          // (On a IIc, the mouse's)
        case 6:     return m->isAuxZero;
        case 7:     return IS_IIC ? false : m->isSlot3;
        case 8:     return m->is80Store;
        case 9:     return IS_IIC ? apple2.isVBL : line < PIC_LINES;
        case 10:    return m->isText;
        case 11:    return m->isMixed;
        case 12:    return m->isPage2;
        case 13:    return m->isHires;
        case 14:    return m->isAlternate;
        case 15:    return m->is80Columns;
    }
    return false;
}

static bool KEEPINRAM(_IsPaddleOn)(int n,int64_t t) { return t - apple2.paddlesAt < paddles[n & 3] * PADDLE_CYCLES + PADDLE_FIRST; }

/**
 * @return     $C060 to $C06F
 */
static bool KEEPINRAM(_Input)(int reg,int64_t t) {
    if (reg >= 1 && reg <= 3) return buttons[reg - 1];
    if (reg >= 4 && reg <= 7) return _IsPaddleOn(reg - 4,t);
    return false;
}

static int64_t _Time(int left) { return running ? sliceEnd - left + ACCESS : now; }

/**
 * @brief      What reading and writing both do.
 */
static void KEEPINRAM(_Touch)(uint8_t a,bool isWrite,int64_t t) {
    switch (a >> 4) {
        case 3:     AUDWrite(AUD_SPEAKER,0,t);break;
        case 5:     _SetPicture(a & 15,t);break;
        case 7:
            if (a == 0x70) { apple2.paddlesAt = t;if (IS_IIC) { apple2.isVBL = false;_CheckInterrupt(t); } }
            if (IS_IIC && isWrite && a >= 0x7E) apple2.isIOUOff = !(a & 1);
            break;
        case 8:     MEMSetCard(a & 15,isWrite);break;
    }
}

uint8_t KEEPINRAM(A2ReadChip)(uint16_t address,int left) {
    const int64_t t = _Time(left);
    if (address >= 0xC100) {                                                        // The Mockingboard
        const int n = CARD_OF(address);
        const uint8_t d = VIARead(&apple2.via[n],address & 15,t);
        _CheckInterrupt(t);
        return d;
    }
    const uint8_t a = address,key = apple2.key & ~TOP;
    const bool isIIe = IS_IIE(apple2.model);
    if (a < 0x10) return apple2.key;
    if (a < 0x20) {
        if (a == 0x10 || !isIIe) { apple2.key &= ~TOP;return key | (isIIe ? (apple2.isKeyDown ? TOP : 0) : 0); }
        return key | (_Switch(a & 15) ? TOP : 0);
    }
    if (a >= 0xE0 && a < 0xF0) return D2Access(&apple2.disk,a & 15,false,0,t);
    _Touch(a,false,t);
    if (IS_IIC && (a & 0xF7) >= 0x98 && (a & 0xF7) < 0xB0) return ((a & 3) == 1) ? 0x10 : 0; // Its serial chips : they can always send.
    if (a == 0x7F && isIIe) return (_Floating(t) & ~TOP) | (apple2Memory.isDouble ? 0 : TOP);
    if (a == 0x7E && IS_IIC) return apple2.isIOUOff ? 0 : TOP;
    const uint8_t bus = _Floating(t);
    return (a >= 0x60 && a < 0x70) ? (bus & ~TOP) | (_Input(a & 7,t) ? TOP : 0) : bus;
}

void KEEPINRAM(A2WriteChip)(uint16_t address,uint8_t d,int left) {
    const int64_t t = _Time(left);
    if (address >= 0xC100) {
        const int n = CARD_OF(address),reg = address & 15;
        VIAWrite(&apple2.via[n],reg,d,t);
        if (reg == VIA_ORB || reg == VIA_DDRB) _SoundOutputs(n,t);
        _CheckInterrupt(t);
        CPUStop();                                                                  // When it next interrupts may have changed.
        return;
    }
    const uint8_t a = address;
    if (a < 0x10) { if (IS_IIE(apple2.model)) _SetMemory(a,t);return; }
    if (a < 0x20) { apple2.key &= ~TOP;return; }
    if (a >= 0xE0 && a < 0xF0) { D2Access(&apple2.disk,a & 15,true,d,t);return; }
    _Touch(a,true,t);
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

static void KEEPINRAM(_RunTo)(int64_t end) {
    while (now < end) {
        _CheckInterrupt(now);
        int64_t next = end;
        if (!isAsserted && !IS_IIC) {
            for (int i = 0;i < APPLE2_CARDS;i++) {
                const int64_t first = now + VIACyclesToInterrupt(&apple2.via[i],now);
                if (first < next) next = (first <= now) ? now + 1 : first;
            }
        }
        sliceEnd = next;running = true;
        const int done = CPUExecute((int)(next - now));
        running = false;
        now += (done > 0) ? done : 1;
        A2GetStatistics()->cycles += done;
    }
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(A2RunFrame)(bool draw) {
    KEYUpdate();DSKUpdate();
    for (line = 0;line < APPLE2_LINES;line++) {
        drawing = draw && line < PIC_LINES;
        drawn = 0;
        if (line == PIC_LINES && IS_IIC && apple2.canVBL) apple2.isVBL = true;        // (Until it's allowed, $C019 stays off.)
        const int64_t end = lineStart + APPLE2_LINE;
        _RunTo(end);
        if (drawing) {
            _DrawTo(end);
            picture.line = line;
            VIDLine(&picture);
        }
        lineStart = end;
    }
    line = 0;drawing = false;
    if (++frame == NO_DISK_FRAMES && IS_IIC && DSKWhere(0)[0] == '\0') A2PressReset(); // It goes to BASIC.
    AUDAdvance(now);
}

/**
 * @brief      The RESET key. Memory is as it was, so what is in it can carry on.
 */
void A2PressReset(void) {
    if (IS_IIE(apple2.model)) MEMClear();
    else { apple2Memory.isCardRead = false;MEMMapAll(); }
    apple2.isIOUOff = true;apple2.canVBL = apple2.isVBL = false;
    D2Reset(&apple2.disk);
    _ResetSound(now);
    CPUReset();
}

// *******************************************************************************************
//
//                                         The models
//
// *******************************************************************************************

typedef struct {
    const char *name;
    int8_t low[2];                                                                  // 8K each, at $C000 and $E000, or 16K and -1
    int8_t parts[6];                                                                // or 2K each, at $D000 on
    int8_t characters;
} MODEL;

static const MODEL models[MODELS] = {
    { "II",{ -1,-1 },{ -1,-1,ROM_II_E0,ROM_II_E8,ROM_II_F0,ROM_II_F8 },ROM_II_CHARACTERS },
    { "II Plus",{ -1,-1 },{ ROM_PLUS_D0,ROM_PLUS_D8,ROM_PLUS_E0,ROM_PLUS_E8,ROM_PLUS_F0,ROM_PLUS_F8 },ROM_II_CHARACTERS },
    { "IIe",{ ROM_IIE_C0,ROM_IIE_E0 },{ -1,-1,-1,-1,-1,-1 },ROM_IIE_CHARACTERS },
    { "IIe Enhanced",{ ROM_ENHANCED_C0,ROM_ENHANCED_E0 },{ -1,-1,-1,-1,-1,-1 },ROM_ENHANCED_CHARACTERS },
    { "IIc",{ ROM_IIC,-1 },{ -1,-1,-1,-1,-1,-1 },ROM_IIC_CHARACTERS }
};

static int nextModel = MODEL_IIE_ENHANCED;

void A2SetModel(int model) { nextModel = model; }
int A2GetModel(void) { return nextModel; }
const char *A2ModelName(int model) { return models[model].name; }

const char *A2MissingROMs(int model) {
    static char names[160];
    const MODEL *m = &models[model];
    int8_t needs[10];
    int count = 0;
    for (int i = 0;i < 2;i++) needs[count++] = m->low[i];
    for (int i = 0;i < 6;i++) needs[count++] = m->parts[i];
    needs[count++] = m->characters;
    needs[count++] = (model == MODEL_IIC) ? -1 : ROM_DISK;                          // (It has its own.)
    names[0] = '\0';
    for (int i = 0;i < count;i++) {
        if (needs[i] < 0 || ROMTryAgain("apple2",&roms[needs[i]])) continue;
        const int n = strlen(names);
        snprintf(names + n,sizeof(names) - n,"%s%s",n ? ", " : "",roms[needs[i]].name);
    }
    return names;
}

/**
 * @brief      The disk's ROM isn't there until there has been a disk, so that without one it starts in BASIC. With it, it would
 *             wait for ever for a disk.
 */
void A2ShowDisk(bool on) { MEMSetDisk(on ? roms[ROM_DISK].data : NULL); }

void A2Reset(void) {
    apple2.model = nextModel;
    const MODEL *m = &models[apple2.model];
    const uint8_t *parts[8] = { NULL };
    for (int i = 0;i < 6;i++) if (m->parts[i] >= 0) parts[i + 2] = roms[m->parts[i]].data;
    if (m->low[0] >= 0) {
        const uint8_t *low = roms[m->low[0]].data,*high = (m->low[1] >= 0) ? roms[m->low[1]].data : low + 0x2000;
        for (int i = 0;i < 4;i++) { parts[i] = low + i * 0x800;parts[i + 4] = high + i * 0x800; }
    }
    DSKReset();
    PICSetCharacters(roms[m->characters].data,IS_IIE(apple2.model));
    MEMReset(apple2.model,parts,parts[0]);
    A2ShowDisk(DSKWhere(0)[0] != '\0');
    apple2.key = 0;frame = 0;
    A2PressReset();
    VIDRedraw();
}

void A2SetROMs(const ROMFILE *files) { memcpy(roms,files,sizeof(roms)); }
bool A2Initialise(void) { PICSetMonitor(PIC_COLOUR);return MEMInitialise() && VIDInitialise(); }
