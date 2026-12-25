# The real machine

This is mostly general knowledge. The ROMs of each model, and the programs in `../validation.md`, work with it as it is here.

| | II, II Plus | IIe | Enhanced IIe | IIc |
| --- | --- | --- | --- | --- |
| CPU, at 1.0205MHz | 6502 | 6502 | 65C02 | 65C02 |
| Memory here | 64K | 128K | 128K | 128K |
| BASIC | Integer, Applesoft | Applesoft | Applesoft | Applesoft |
| Text | 40 columns, capitals | 40 and 80 | And MouseText | The same |

A line is 65 cycles, 25 of them blank and then 40 shown. A frame is 262 lines, 192 of them shown : 59.92 a second.

## Memory

| | |
| --- | --- |
| `0000-01FF` | Zero page and the stack |
| `0400-07FF` `0800-0BFF` | Text and lores, pages 1 and 2 |
| `2000-3FFF` `4000-5FFF` | Hires, pages 1 and 2 |
| `C000-C0FF` | Switches. `C080` on is 16 bytes for each slot |
| `C100-C7FF` | A ROM for each slot. `C400` is the Mockingboard, `C600` the disk controller |
| `C800-CFFF` | More of a card's, or the IIe's own |
| `D000-FFFF` | ROM, or the language card's 16K : `D000-DFFF` has two banks |

## The switches

| | |
| --- | --- |
| `C000` | The key, with bit 7 on until `C010` is touched |
| `C000-C00F`, written | A IIe's memory : 80STORE, RAMRD, RAMWRT, INTCXROM, ALTZP, SLOTC3ROM, 80COL, ALTCHAR |
| `C011-C01F` | How those and the picture's are. `C019` is the end of the picture |
| `C030` | The speaker |
| `C050-C057` | Text, mixed, page 2 and hires |
| `C05A` `C05B` | A IIc : stop and allow the interrupt at the picture's end |
| `C05E` `C05F` | Double hires |
| `C061-C063` | Buttons. The first two are Open and Closed Apple |
| `C064-C067` `C070` | Paddles : how long each takes after `C070` |
| `C080-C08F` | The language card |
| `C0E0-C0EF` | The Disk II : four magnets, motor, drive, and Q6 and Q7, which say what it does |

An address with nothing at it reads what the picture is fetching.

## A Mockingboard

Two 6522s, at `C400` and `C480`, each with an AY-3-8913 at the CPU's speed. Port A is its data, and port B's three bits are BC1, BDIR and reset.
