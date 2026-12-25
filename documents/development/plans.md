# The plan

An Apple II, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md` : **the II+, IIe, enhanced IIe and IIc.** The IIgs is nearly another machine, so it waits until those work.

Not started. It comes after `bbc-master` and `amstrad-cpc`.

- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.

| Part | From |
| --- | --- |
| The framework | `atari-8-bit`, v1.0, as `bbc-master` has it |
| `cpu6502`, for the II+ and first IIe | `atari-8-bit` |
| `cpu65c02`, for the enhanced IIe and IIc | `commander-x16` |
| AY-3-8912 and VIA, for a Mockingboard | `oric` |
| The picture, soft switches, language card, and Disk II | New |

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| The ROMs, which the archive hasn't got | The owner was asked for MAME's `apple2p`, `apple2e`, `apple2ee`, `apple2c`, and `d2fdc` for the Disk II |
