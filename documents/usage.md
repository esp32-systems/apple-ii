# Using it

It is an Apple II, II Plus, IIe, enhanced IIe or IIc. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/apple2 emulator
build/apple2 -load game.dsk
build/apple2 -model ii+ -load game.dsk
```

It needs a C compiler, CMake and SDL3. `build/apple2 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-model <name>` | `ii`, `ii+`, `iie`, `enhanced` (as it is without this) or `iic` |
| `-load <file>` | A disk or hard disk from the PC, which it then starts. What is written to it isn't kept |
| `-1` `-2` `<path>` | A disk on the storage, in drive 1 or 2. What is written to these is kept |
| `-h1` `-h2` `<path>` | A hard disk on the storage. What is written to these is kept |
| `-turbo` | The CPU as fast as it will go |
| `-debug` | Start in the debugger |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory, or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

They give what is on the PC's keys. The others :

| | |
| --- | --- |
| Left Alt | Open Apple, which is also the joystick's first button |
| Right Alt | Closed Apple, and its second |
| F12 | RESET. Most programs want Ctrl-RESET : F12 alone does that |
| Left Alt and F12 | Start again from the disk, on a IIe or IIc |
| Right Alt and F12 | A IIe's own test. It says "KERNEL OK" or "System OK" |
| Backspace, Delete | DELETE, or left on a II and II Plus |
| Caps Lock | It is on to start with, as most programs want capitals |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo, on or off |
| Ctrl-Escape | Restart, as if it was turned off and on |

Gamepads are the joysticks. "Arrow keys" in the menu makes the arrows one as well, with the two Alts as its buttons. "PC keyboard" says whether SHIFT and 2 is `"` or `@`.

**The first Apple II shows rubbish when it is turned on**, as a real one did, with its Monitor's `*` at the bottom. Type one of these, then RETURN :

| | |
| --- | --- |
| Ctrl-B | Integer BASIC |
| 6, then Ctrl-P | Start from the disk in drive 1 |

## Disks

With a disk in drive 1, it starts from it (but the first Apple II has to be told to). With none, it goes to BASIC. If you put one in later, choose Restart.

| | |
| --- | --- |
| `.dsk` `.do` | DOS 3.3's order |
| `.po` | ProDOS's order |
| `.nib` | As they are on the disk |
| `.2mg` | Any of those, after a header |
| `.woz` | The very bits that are on the disk, for those that are copy protected. These can't be written to |

Many are named wrongly. If there is a ProDOS directory, it works out which one it is. What is written to a disk is saved a second after the last of it. The list has "(make an empty one here)", which is ready for DOS 3.3 to save to, but doesn't start.

It runs as fast as it can while a disk is being read. "Disk speed" in the menu makes it as slow as a real one.

**If a game doesn't start, try another model.** Some old ones don't like a IIe, and later ones need its 128K.

## Hard disks, and 3.5 inch ones

All but the IIc have a card in slot 7 for two of these. It starts from the first, if there is one, before any disk in drive 1. They are for ProDOS.

| | |
| --- | --- |
| `.hdv` `.po` | Its blocks, up to 32M. An 800K `.po` is a 3.5 inch disk |
| `.2mg` | The same, after a header |

"(make an empty one here)" makes one of 4M, called `/HARD`, which ProDOS can use at once. It doesn't start : put it in "Hard disk 2", or start ProDOS from drive 1.

## The IIc's mouse

A USB mouse is the IIc's. The other models have none.

## Turbo

"CPU" in the menu can be "Turbo" : the processor runs as fast as it will go, but the picture and a Mockingboard don't. On the board that is about 13MHz. The speaker is played by the processor, so its notes are higher. While a disk turns, it is as slow as it should be.

## The debugger

Scroll Lock stops the Apple, and shows the processor, its program, and memory. F7 runs one instruction, F8 runs a whole subroutine, and F9 stops at the instruction at the top. F5 goes on. F3 shows the RAM, 16K at a time, with F4 and F6. A typed number is the program's address, or the memory's with SHIFT. Up and Down move the memory, a screenful at a time. Escape runs too, F1 restarts, and F2 goes back to where it is. Tab shows the picture while it is held.

## The menu

It chooses the model, the disks and hard disks, the speed, the volume, and a colour, white, green or amber monitor. The model changes at the next restart. What you choose is kept in `apple2.cfg`, which on the board is in `/software/apple-ii` on the SD card.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
