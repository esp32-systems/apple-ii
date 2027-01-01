# The processors

- **`cpu6502`**, for the II, II Plus and first IIe : the Atari's, which is the C128's, with every undocumented instruction. It passes all of SingleStepTests'.
- **`cpu65c02`**, for the enhanced IIe and IIc : the Commander X16's. It passes Klaus Dormann's tests.

Both are headers that use macros for memory, in `apple2_6502.c` and `apple2_memory.c`. `CPUExecute()` uses whichever the model has. On the board their tables are in internal RAM (`linker.lf`).

`_Time()` turns the cycles that are left into the time of an access, which the disk, the speaker and the picture need to the cycle.

## The debugger : `source/shared/parts/6502/debugger`

It is the one that the Oric's emulator has, but for either processor. `DBGSetCPU()` is given where that processor's registers and breakpoints are, and how to run and disassemble it. It is called at each reset.
