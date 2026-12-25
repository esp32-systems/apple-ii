# The rest

From `bbc-master`, and before that `atari-8-bit` and `commodore-128`, with only names changed : `display`, `keyboard`, `hid`, `usb`, `storage`, `sound`, `network`, `roms` and `common`. `source/runtime` is what stands in for the board on the PC, with SDL3.

- `source/apple2/main.c` has the options and the main loop, `input.c` the special keys and typing, `menu.c` the menu, and `settings.c` what is kept.
- `control` answers `scripts/control.py`, by USB or by TCP.
- A new library part goes in both `source/components/CMakeLists.txt` and `source/runtime/CMakeLists.txt`.
- `via` is the Commander X16's 6522, and `ay8912` is the Amstrad's.
