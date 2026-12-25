// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      apple2_keyboard.c
//      Purpose :   The Apple's keyboard, and its joysticks.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A key gives its character to $C000, and it stays there until it has been read. So a PC's keys give what is on them, and :
//
//          Left Alt        Open Apple, which is the first button       F12     RESET
//          Right Alt       Closed Apple, the second                    Backspace   DELETE, or left on a II or II+
//
//      A II and II+ have no small letters, and no up and down. A IIe starts with CAPS LOCK on, as most programs want it.
//

#include <string.h>
#include "common_module.h"
#include "apple2_machine.h"
#include "keyboard_module.h"
#include "hid_module.h"
#include "usb_keycodes.h"

#define MOD_CTRL        (0x11)
#define MOD_SHIFT       (0x22)
#define QUEUE           (16)                                                        // A power of 2
#define REPEAT_AFTER    (32)                                                        // Frames
#define REPEAT_EACH     (4)
#define TYPE_WAIT       (3)                                                         // Frames between the last one being read and the next
#define STROBE          (0x80)
#define STICKS          (2)
#define MIDDLE          (127)
#define DEAD            (12)                                                        // Of a stick's 127

static const struct { uint8_t key,normal,shifted[2]; } keyMap[] = {                 // shifted on a US keyboard, and a UK one
    { KEY_1,'1',{ '!','!' } },{ KEY_2,'2',{ '@','"' } },{ KEY_3,'3',{ '#','#' } },{ KEY_4,'4',{ '$','$' } },{ KEY_5,'5',{ '%','%' } },
    { KEY_6,'6',{ '^','^' } },{ KEY_7,'7',{ '&','&' } },{ KEY_8,'8',{ '*','*' } },{ KEY_9,'9',{ '(','(' } },{ KEY_0,'0',{ ')',')' } },
    { KEY_MINUS,'-',{ '_','_' } },{ KEY_EQUAL,'=',{ '+','+' } },{ KEY_LEFTBRACE,'[',{ '{','{' } },{ KEY_RIGHTBRACE,']',{ '}','}' } },
    { KEY_SEMICOLON,';',{ ':',':' } },{ KEY_APOSTROPHE,'\'',{ '"','@' } },{ KEY_GRAVE,'`',{ '~','~' } },{ KEY_BACKSLASH,'\\',{ '|','|' } },
    { KEY_HASHTILDE,'#',{ '~','~' } },{ KEY_102ND,'\\',{ '|','|' } },{ KEY_COMMA,',',{ '<','<' } },{ KEY_DOT,'.',{ '>','>' } },
    { KEY_SLASH,'/',{ '?','?' } },{ KEY_SPACE,' ',{ ' ',' ' } },{ KEY_ENTER,13,{ 13,13 } },{ KEY_KPENTER,13,{ 13,13 } },{ KEY_ESC,27,{ 27,27 } },
    { KEY_TAB,9,{ 9,9 } },{ KEY_BACKSPACE,127,{ 127,127 } },{ KEY_DELETE,127,{ 127,127 } },
    { KEY_LEFT,8,{ 8,8 } },{ KEY_RIGHT,21,{ 21,21 } },{ KEY_UP,11,{ 11,11 } },{ KEY_DOWN,10,{ 10,10 } }
};
#define KEYS            ((int)(sizeof(keyMap) / sizeof(keyMap[0])))

static struct { uint8_t code,modifiers; } queue[QUEUE];                             // From the keyboard's task
static uint32_t in = 0,out = 0;
static bool isCaps = true;
static int isUK = true,isArrowStick = false;

int KEYGetUK(void) { return isUK; }
void KEYSetUK(int on) { isUK = on; }
int KEYGetArrowStick(void) { return isArrowStick; }
void KEYSetArrowStick(int on) { isArrowStick = on; }

void KEYPressed(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || in - __atomic_load_n(&out,__ATOMIC_ACQUIRE) >= QUEUE) return;
    queue[in % QUEUE].code = code;queue[in % QUEUE].modifiers = modifiers;
    __atomic_store_n(&in,in + 1,__ATOMIC_RELEASE);
}

static bool _IsArrow(uint8_t code) { return code == KEY_LEFT || code == KEY_RIGHT || code == KEY_UP || code == KEY_DOWN; }

/**
 * @return     The character that a key gives, or -1.
 */
static int _Character(uint8_t code,uint8_t modifiers) {
    const bool isIIe = IS_IIE(apple2.model),isShift = modifiers & MOD_SHIFT;
    int c = -1;
    if (isArrowStick && _IsArrow(code)) return -1;
    if (code >= KEY_A && code <= KEY_Z) c = code - KEY_A + ((isShift || isCaps || !isIIe) ? 'A' : 'a');
    else for (int i = 0;i < KEYS;i++) if (keyMap[i].key == code) c = isShift ? keyMap[i].shifted[isUK] : keyMap[i].normal;
    if (c < 0) return -1;
    if (!isIIe && c == 127) c = 8;
    if (!isIIe && c >= '`' && c < 127) return -1;                                   // Those it doesn't have
    if ((modifiers & MOD_CTRL) && c >= '@' && c < 127) c &= 0x1F;
    return c;
}

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) { strncpy(typing,text,sizeof(typing) - 1);typeAt = typeFrame = 0; }
bool KEYIsTyping(void) { return typeAt >= 0; }

/**
 * @brief      Give it the next, when it has had the last. So a slow program loses none.
 */
static void _Type(void) {
    if (typeAt < 0 || (apple2.key & STROBE) || ++typeFrame < TYPE_WAIT) return;
    uint8_t c = typing[typeAt++];
    typeFrame = 0;
    if (c == '\0') { typeAt = -1;return; }
    if (c == '\n') c = 13;
    if (!IS_IIE(apple2.model) && c >= 'a' && c <= 'z') c -= 32;
    apple2.key = c | STROBE;
}

// *******************************************************************************************
//
//                                         Joysticks
//
// *******************************************************************************************

static uint8_t held[STICKS];                                                        // control.py's

void KEYHoldStick(int n,int bits) { held[n] = bits; }

static int _Position(int stick,int way) {
    if (way != 0) return (way > 0) ? 255 : 0;
    return (stick > DEAD || stick < -DEAD) ? stick + 128 : MIDDLE;
}

static void _Sticks(void) {
    bool buttons[3] = { KBDIsUSBKeyDown(KEY_LEFTALT),KBDIsUSBKeyDown(KEY_RIGHTALT),false };
    for (int n = 0;n < STICKS;n++) {
        const HIDGAMEPAD *p = HIDReadGamepad(n);
        const bool isIn = p != NULL && p->connected;
        int x = isIn ? p->dx : 0,y = isIn ? p->dy : 0;
        if (n == 0 && isArrowStick) {
            x += KBDIsUSBKeyDown(KEY_RIGHT) - KBDIsUSBKeyDown(KEY_LEFT);
            y += KBDIsUSBKeyDown(KEY_DOWN) - KBDIsUSBKeyDown(KEY_UP);
        }
        const uint8_t h = held[n];
        x += ((h >> 3) & 1) - ((h >> 2) & 1);y += ((h >> 1) & 1) - (h & 1);
        A2SetPaddle(n * 2,_Position(isIn ? p->lx : 0,x));A2SetPaddle(n * 2 + 1,_Position(isIn ? p->ly : 0,y));
        if (n == 0) {
            if ((h & 16) || (isIn && (p->buttons & (HIDPAD_A | HIDPAD_X)))) buttons[0] = true;
            if ((h & 32) || (isIn && (p->buttons & (HIDPAD_B | HIDPAD_Y)))) buttons[1] = true;
        } else if ((h & 48) || (isIn && (p->buttons & (HIDPAD_A | HIDPAD_B | HIDPAD_X | HIDPAD_Y)))) buttons[2] = true;
    }
    for (int i = 0;i < 3;i++) A2SetButton(i,buttons[i]);
}

/**
 * @brief      Use what has been pressed. A key that is held repeats.
 */
void KEYUpdate(void) {
    static uint8_t last = 0,lastModifiers = 0;
    static int frames = 0;
    while (out != __atomic_load_n(&in,__ATOMIC_ACQUIRE)) {
        const uint8_t code = queue[out % QUEUE].code,modifiers = queue[out % QUEUE].modifiers;
        const int c = _Character(code,modifiers);
        if (c < 0) {
            __atomic_store_n(&out,out + 1,__ATOMIC_RELEASE);
            if (code == KEY_CAPSLOCK) isCaps = !isCaps;
            if (code == KEY_F12) A2PressReset();
            continue;
        }
        if (frames < 2 && last != 0 && (apple2.key & STROBE)) break;                // Two at once : it hasn't had the first.
        __atomic_store_n(&out,out + 1,__ATOMIC_RELEASE);
        apple2.key = c | STROBE;last = code;lastModifiers = modifiers;frames = 0;
        break;
    }
    frames++;
    apple2.isKeyDown = last != 0 && KBDIsUSBKeyDown(last);
    if (!apple2.isKeyDown) last = 0;
    else if (frames >= REPEAT_AFTER && (frames - REPEAT_AFTER) % REPEAT_EACH == 0) {
        const int c = _Character(last,lastModifiers);
        if (c >= 0) apple2.key = c | STROBE;
    }
    _Type();
    _Sticks();
}
