# The Disk II

**`disk2`** is the drive and its controller, which only knows of bytes going past. `apple2_disk.c` makes a track's bytes from a file's sectors, and gets them back when a track has been written to, a second after the last of it.

Programs that load in their own way depend on the times, and these mattered :

| | |
| --- | --- |
| A byte is 32.6 cycles | Not a whole number. With 32 exactly, a program that just misses a sector would miss it every time round |
| `FF`s that are for synchronising last 40us, not 32 | Four or more together are taken to be those. With two, a header whose checksum is `FF FF` was read wrongly |
| A track is 6152 bytes | A turn isn't a whole number of 7 cycles, which is how often most look. Moon Patrol needs that |
| A byte stays for 8 cycles, or 14 if it hasn't been read | Some programs take 36 to 38 cycles between two |
| The head only moves while the disk is turning | |

- **The volume's number** is the one in DOS's directory, if there is one. Otherwise it is 254.
- **Many `.dsk`s are named wrongly.** Where a ProDOS directory is says which order the file is in, and so does the chain of sectors of a DOS 3.3 catalog.
- Some have 128 bytes before them, from a Mac. Those can't be written to.
- A sector that can't be found when a track is saved is left as it was in the file.

## Which volume

Each sector says which volume it is of, but a file of sectors doesn't have that. DOS reads the rest of itself by asking for the volume that it was put on, so that is used : it is in the disk's second sector. A few disks' catalogs say another, and 17 of those in the TOSEC collection didn't start when that was used.

## A `.woz` file

This has the bits, not bytes, for each quarter of a track. `_TurnBits()` follows the controller's state machine a bit at a time : what it does is at the top of `disk2.c`. It was compared with the machine itself, run from its ROM : the latch was the same at 316,000 moments, on 200 streams of chance bits.

Two magnets that are both on hold the head between tracks. A track that the file hasn't got, or four bits together that are 0, gives noise.

## Hard disks : `apple2_hard.c`

A card in slot 7, with a ROM of 256 bytes that was written for it. ProDOS puts what it wants in `$42` to `$47` and calls `$C740`. That writes to `$C0F0`, and the block is moved to or from memory at once. The file stays open, as it can be too big to keep in memory.
