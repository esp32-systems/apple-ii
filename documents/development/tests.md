# The tests

All run on the PC. None needs the board, or ROMs. GitHub runs them all, each time.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/components/cpu65c02/test` | Klaus Dormann's tests | Seconds | The 65C02. It downloads them the first time |
| `make -C source/components/cpu6502/test test` | Tests for each opcode | Under a minute | The 6502. It downloads them the first time |
| `make -C source/components/disk2/test test` | Worked out | Seconds | The Disk II : a turn's time, reading, writing, and tracks made from sectors and got back |
| `make -C source/components/ay8912/test test` | Worked out | Seconds | The Mockingboard's sound chip |

The second can fail on GitHub because the server that its tests are from is busy (503). Run it again.

Not scripts, but done by hand : starting many programs, and looking at the pictures (`../validation.md`).

A run that ends by itself, and leaves a picture to look at :

```
build/apple2 -headless -speed 0 -frames 420 -type 'PRINT 6*7\n' -screenshot out.ppm
```
