# Changes, newest first

## 1st January 2027 : version 1.6

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.5

- **On the SD card, everything but the ROMs is in `/software/apple-ii`**, which was `/apple-ii`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/apple-ii`.
- **The 65C02's decimal `SBC` is right for bytes that aren't decimal** (with a digit from A to F) as well : `$00 - $0F` is `$8B`, not `$9B`. No program is known to need it. Found by the published tests of each opcode, in the Foenix F256's emulator.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.4

- **On the SD card, the ROMs go in `/systems/roms/apple-ii`**, which were in `/roms`. **Everything else is in `/apple-ii`**, which was `/apple2`. Move yours, or it won't find them.
- **A DOS 3.3 disk whose name says the wrong order can be used**, as a ProDOS one could. Its catalog shows which order it is in. One copy of Lode Runner is a `.do` that is in ProDOS's.
- **`-load` can have a file with a name longer than 127 characters.**
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/apple-ii`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.3

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.

## 26th December 2026 : version 1.2

- **44 well-known games** were each played for 25 minutes, at random.
- **The board's green LED flashes while something loads.**
- **A disk whose file is a few bytes short can be used.** It is made whole when something is written near its end.
- **The VIA's timer 1 doesn't go off again after a one shot** if free running is turned on later, until the timer is written. The Oric's ROM showed it.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 26th December 2026

- **Version 1.1.**
- **17 disks that stopped as they started now work.** Each sector is given the volume that DOS asks for, not the one in the catalog.
- Hard disks and 3.5 inch ones, in slot 7 : `.hdv`, `.po` and `.2mg`.
- `.woz` disks, followed a bit at a time.
- `.2mg` disks. Those that start with a name from a Mac can be written to now.
- Empty disks and hard disks can be made from the menu.
- The IIc's mouse.
- The debugger, on Scroll Lock, for both processors.
- Turbo : the CPU alone made faster.
- Only the lines that have changed are queued for the display.

## 25th December 2026

- **Version 1.0.**
- A IIc's `$C019` stays off until its interrupt is allowed, so Karateka runs there.
- **It runs on the board**, at full speed. A line that is four of the display's stopped it at first.
- The disk's times, volume numbers and orders are right for many more disks.
- The first version : five models, the picture, the Disk II, the speaker and a Mockingboard.
