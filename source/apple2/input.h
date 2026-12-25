// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   The keys that are the emulator's, and typing.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // Call it all the time
void INPFrame(void);                                                                // and this after each frame
void INPRestart(void);
void INPTypeWhenReady(const char *text);                                            // Once it has started. \n is RETURN
