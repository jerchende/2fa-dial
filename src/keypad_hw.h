#pragma once
#include <cstdint>

// Thin hardware layer for the MCP23017 keypad expander on Port A (Grove).

// Starts M5.Ex_I2C once, probes 0x20 and configures all inputs.
// Returns false if the expander does not ACK (no keypad connected).
bool keypadHwBegin();

// Reads the 9 keys: bit i = key i+1 (bits 0..8 only), pressed = 1.
// Returns false on NACK / bus error; mask is then left untouched.
bool keypadHwRead(uint16_t& mask);
