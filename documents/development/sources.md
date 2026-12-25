# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| MAME 0.289 | Run, to compare 160 programs, a disk that was formatted, and what a IIc's `$C019` gives |
| [A2osX's list of a IIc's switches](https://git.applefritter.com/Apple-2-SW/A2osX/src/branch/0.94/INC/IO.IIC.I.txt) | That `$C019`'s interrupt has to be allowed first |
| The controller's own ROM, 341-0028 | How long it holds a byte |
| Klaus Dormann's and SingleStepTests' tests | Tests of the processors. Downloaded by the tests |

The rest of `hardware.md` is generally known, and was borne out by programs working.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `cpu6502`, `control`, `roms`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `network`, `common`, the menu and settings | `bbc-master`, which had most of it from `atari-8-bit` and `commodore-128` | Names changed, and the commands and menu are the Apple's. A row of `display` can be four lines |
| `cpu65c02`, `via` | `commander-x16` | |
| `ay8912`, and playing it | `amstrad-cpc` | |

`apple2`, `a2video` and `disk2` are new.

## Code by others

| | |
| --- | --- |
| `cpu6502` (`m65_execute.h`, `m65_state.c`) | Partly from xemu, by LGB. **GPL v2 or later**, so the whole program is GPL |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is GPL version 3** (`LICENSE`), as the C128's is, with the parts by others in `NOTICE`.
