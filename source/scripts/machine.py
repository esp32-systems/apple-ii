#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Apple in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the Apple"
GREETING = "APPLE2CONTROL"
ROMS = "apple-ii"
HAS = "turbo sound network profile regs load type joy"
FRAME_RATE = 1020484 / (262 * 65)   # 59.92 frames a second
REGISTERS = ["A","X","Y","S","P","PC"]
FLAGS = ("P","NV-BDIZC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":16,"fire2":32 }
PLAYERS = { "1":"1","2":"2" }
DRIVES = { "1":"0","2":"1","h1":"2","h2":"3" }

ALIASES.update({ "break":"resetkey" }) # Old words for them

MODELS = [ "ii","ii+","iie","enhanced","iic" ]                                  # apple2_machine.h's order

@Command("reset [model]","turn it off and on, perhaps as another : ii, ii+, iie, enhanced or iic",words = (0,1))
def ResetCommand(link,storage,words,args):
    if words and words[0].lower() not in MODELS: raise ControlError("The models are " + " ".join(MODELS))
    link.Command("RESET","0",*[ str(MODELS.index(w.lower())) for w in words ])

@Command("resetkey","press RESET","input")
def ResetkeyCommand(link,storage,words,args):
    link.Command("BREAK")

@Command("switches","the memory's and picture's switches, and the disk drives","memory")
def SwitchesCommand(link,storage,words,args):
    d = bytes.fromhex(link.Command("SWITCHES"))
    names = "80STORE RAMRD RAMWRT INTCXROM ALTZP SLOTC3ROM 80COL ALTCHAR TEXT MIXED PAGE2 HIRES DHIRES LCREAD LCWRITE LCBANK2".split()
    print("On     ",*[ n for n,v in zip(names,d) if v ])
    print("Off    ",*[ n for n,v in zip(names,d) if not v ])
    print("Drives  {0} is chosen, and {1}. They are at tracks {2} and {3}".format(d[16] + 1,"turns" if d[17] else "is still",d[18] / 2,d[19] / 2))

@Command("mouse <right> <down> [press]","move the IIc's mouse, and hold its button or let it go","input",words = (2,3))
def MouseCommand(link,storage,words,args):
    link.Command("MOUSE",*[ "{0:X}".format(int(w) & 0xFFFF) for w in words[:2] ],"1" if len(words) == 3 else "0")
