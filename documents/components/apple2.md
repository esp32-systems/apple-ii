# The machine

`apple2` puts the rest together.

| | |
| --- | --- |
| `apple2_machine.c` | The switches at `$C000` to `$C0FF`, the Mockingboard, running a frame, RESET, and the table of models |
| `apple2_memory.c` | Which memory is at each page, for reading and writing, and the 65C02 |
| `apple2_6502.c` | The 6502, which uses the same memory |
| `apple2_disk.c` | Disks' files, and their orders |
| `apple2_hard.c` | The hard disks' card and its ROM : `disk.md` |
| `apple2_video.c` | Drawing, on core 1 |
| `apple2_sound.c` | The speaker and the two AY-3-8913s, on core 1 |
| `apple2_keyboard.c` | Keys, typing, and joysticks |
| `apple2_run.c` | How fast it runs, and "flat out" while a disk is read |

- **Memory** : 128K, the second 64K being a IIe's auxiliary card. There is a pointer for each 256 bytes, or NULL where there are chips. A switch that changes the memory makes the pointers again.
- **The picture** : what it is showing is fetched up to now before any switch that changes it, so changes in the middle of a line are in the right place.
- **The disk controller's ROM isn't there until there has been a disk**, as with it the Apple would wait for one for ever.
- **A IIc's `$C019`** says that the picture has ended, and stays on until `$C070` is touched. It never comes on until its interrupt is allowed. Karateka waits for it to be off.
- **A restart** is as if it was turned off and on : memory gets the pattern that most have then.

**The IIc's mouse** interrupts for each step that it moves, and its ROM looks at which way that is. `A2MoveMouse()` adds up the steps, and they are given to it three lines apart, so that it has time for each.

**Turbo** gives the CPU several of its cycles in each of the machine's. How many is worked out after each frame, so that it takes 95% of its time : up by one at a time, and down at once. It is off while a disk turns, as programs that read one count cycles.
