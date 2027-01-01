# The tests

All run on the PC. None needs the board. Only the last needs ROMs, so GitHub runs the rest, each time.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/shared/parts/65c02/test` | Klaus Dormann's tests | Seconds | The 65C02. It downloads them the first time |
| `make -C source/shared/parts/6502/test test` | Tests for each opcode | Under a minute | The 6502. It downloads them the first time |
| `make -C source/shared/parts/disk-ii/test test` | Worked out | Seconds | The Disk II : a turn's time, reading, writing, tracks made from sectors and got back, and a `.woz` |
| `make -C source/shared/parts/ay-3-8912/test test` | Worked out | Seconds | The Mockingboard's sound chip |
| `python3 source/tests/apple2/run.py` | Disks that it makes | Under a minute | Each kind of disk, on each kind of model ; the hard disks ; turbo ; the IIc's mouse |

The second can fail on GitHub because the server that its tests are from is busy (503). Run it again.

Not scripts, but done by hand : starting many programs, and looking at the pictures (`../validation.md`).

A run that ends by itself, and leaves a picture to look at :

```
build/apple2 -headless -speed 0 -frames 420 -type 'PRINT 6*7\n' -screenshot out.ppm
```
