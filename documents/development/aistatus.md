# Where it has got to

**Version 1.2 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**All five models work, on the PC and on the board**, where they run at full speed with a lot to spare. `../todo.md` has what is left.

- `../validation.md` has what was tried. Most games were only started, and nobody has listened to the sound.
- If a game doesn't start, try another model, and MAME, before looking for a fault. If it stops while loading, `../components/disk.md` has what has mattered.
- Changing the disk's times mends one program and breaks another. Run many after it.
- `-type` starts after 240 frames, when it is at the prompt. A program on a disk may take longer.
- The ROMs are in `build/roms/apple2` : `../roms.md`. The programs are in the owner's `~/Downloads/Apple_2_TOSEC_2012_04_23.zip` : 4,770 disks.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.
