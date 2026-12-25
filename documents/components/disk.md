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
- **Many `.dsk`s are named wrongly.** Where a ProDOS directory is says which order the file is in.
- Some have 128 bytes before them, from a Mac. Those can't be written to.
- A sector that can't be found when a track is saved is left as it was in the file.
