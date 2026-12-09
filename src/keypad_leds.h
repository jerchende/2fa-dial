#pragma once
#include "key_leds.h"

// Thin driver for the 9 SK6812 key LEDs on Port B (Grove).

// 9 SK6812, GRB, 800 kHz, data on GPIO 1 (outer Port B contact). Sends no
// data; keypadLedsShow() calls it on first use, so without a keypad the pin
// stays untouched.
void keypadLedsBegin();

// limitCurrent(..., 120), reorders to the chain and sends the frame.
// byKey[i] = colour of key i+1. Blocks well under 1 ms for 9 LEDs.
void keypadLedsShow(const Rgb byKey[9]);
