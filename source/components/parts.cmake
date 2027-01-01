# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      parts.cmake
#       Purpose :   What the library is made of, on the board and on the PC.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       Each part is a directory here, or in source/shared : systems or parts. They are in the order that their
#       include files are looked for. source/shared/environment/parts.cmake uses this.
#
set(LIBRARY_PARTS common display usb keyboard hid sound storage roms network 65c02 6502 6522 ay-3-8912 disk-ii apple-video apple2
    control)
set(LIBRARY_DEBUGGER 6502/debugger)
