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
| Two of the II+'s ROMs, `341-0015.f0` and `341-0020-00.f8` | All the others are in `build/roms/apple2`, so it can be made without a II+ |
