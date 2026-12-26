// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   6502 debugger screen, as a grid of characters.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (5 x 7 font in 6 x 8 cells), which
//      platform.c shows. Columns are from 0, after a blank column on the left :
//
//          Rows 0-15, columns 0-20     Disassembly from the code address
//          Rows 0-7, columns 22-30     Registers
//          Rows 0-7, columns 32-36     Flags N V - B D I Z C
//          Rows 9-14, columns 22-39    The machine's own, with the breakpoint, interrupt and halted
//          Row 16                      The page the memory is, if it isn't what the CPU sees
//          Rows 17-24                  Memory from the data address
//
//      Beside the disassembly there are two columns, each of names in one colour and values in another.
//

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (16)
#define MEMORY_LINES    (8)
#define LEFT_MARGIN     (1)
#define COLUMN1         (22)                                                        // Names, with their values
#define COLUMN2         (32)                                                        // this far after them
#define VALUE           (4)
#define MACHINE_ROW     (9)

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];
static uint8_t workShift[GRID_HEIGHT];
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };

static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

static void _Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

//
//      A name, and its value.
//
static void _Named(int column,int row,const char *name,const char *value) {
    _Text(column,row,name,DBG_ADDRESS,DBG_BACKGROUND);
    _Text(column + VALUE,row,value,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Make an instruction lower case, but not its hexadecimal numbers.
 */
static void _LowerCase(char *s) {
    bool isNumber = false;
    for (;*s != '\0';s++) {
        if (*s == '$') isNumber = true;
        else if (!isxdigit((uint8_t)*s)) isNumber = false;
        if (!isNumber) *s = tolower((uint8_t)*s);
    }
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }
    char buffer[48];
    uint16_t a = dbg.codeAddress;                                                   // Disassembly
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == DBGGetPC());
        _Hex(0,row,a,4,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,(a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        int size = dbgCPU->disassemble(a,dbgPeek,buffer);
        _LowerCase(buffer);
        buffer[16] = '\0';
        _Text(5,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a += size;
    }

    struct { const char *name;int value,digits; } regs[] = {                        // Registers
        { "A",*dbgCPU->a,2 },{ "X",*dbgCPU->x,2 },{ "Y",*dbgCPU->y,2 },{ "SP",0x100 + *dbgCPU->s,4 },{ "PC",*dbgCPU->pc,4 },
        { "NMI",dbgPeek(0xFFFA) + dbgPeek(0xFFFB) * 256,4 },{ "RES",dbgPeek(0xFFFC) + dbgPeek(0xFFFD) * 256,4 },
        { "VEC",dbgPeek(0xFFFE) + dbgPeek(0xFFFF) * 256,4 }
    };
    for (int i = 0;i < 8;i++) {
        snprintf(buffer,sizeof(buffer),"%0*X",regs[i].digits,(unsigned)regs[i].value);
        _Named(COLUMN1,i,regs[i].name,buffer);
    }

    const char *flags = "NV-BDIZC";                                                  // Flags, 0 or 1
    const uint8_t p = *dbgCPU->p;
    for (int i = 0;i < 8;i++) {
        const char name[2] = { flags[i],'\0' };
        _Named(COLUMN2,i,name,(p & (0x80 >> i)) ? "1" : "0");
    }

    if (dbgInfo != NULL) {                                                          // The machine's own
        static const uint8_t rows[9] = { 0,1,2,3,4,5,0,4,5 };
        for (int i = 0;i < 9;i++) {
            const char *name = "";
            buffer[0] = '\0';
            dbgInfo(i,&name,buffer);
            _Named(i < 6 ? COLUMN1 : COLUMN2,MACHINE_ROW + rows[i],name,buffer);
        }
    }
    if (dbg.breakpoint >= 0) snprintf(buffer,sizeof(buffer),"%04X",dbg.breakpoint); else strcpy(buffer,"----");
    _Named(COLUMN2,MACHINE_ROW + 1,"BP",buffer);
    _Named(COLUMN2,MACHINE_ROW + 2,"IRQ",((*dbgCPU->lines & dbgCPU->lineIRQ) || *dbgCPU->held) ? "1" : "0");
    _Named(COLUMN2,MACHINE_ROW + 3,"JAM",*dbgCPU->isStopped ? "1" : "0");

    if (dbg.page >= 0) {                                                            // Which page the memory is
        snprintf(buffer,sizeof(buffer),"RAM %05X",dbg.page * 0x4000);
        _Text(0,CODE_LINES,buffer,DBG_ADDRESS,DBG_BACKGROUND);
    }
    a = dbg.dataAddress;                                                            // Memory, in line with what is above.
    for (int row = CODE_LINES+1;row < CODE_LINES+1+MEMORY_LINES;row++) {
        _Hex(0,row,a,4,DBG_ADDRESS,DBG_BACKGROUND);
        for (int col = 0;col < 8;col++) {
            uint8_t c = DBGReadData(a);
            _Hex(5+col*3,row,c,2,DBG_DATA,DBG_BACKGROUND);
            char ch[2] = { (char)((c >= 0x20 && c < 0x7F) ? c : '.'),'\0' };
            _Text(COLUMN2+col,row,ch,DBG_DATA,DBG_BACKGROUND);
            a++;
        }
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
