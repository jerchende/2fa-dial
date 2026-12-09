#pragma once
#include <cstdint>

// Thin hardware layer for the MCP23017 keypad expander on Port A (Grove).

// Starts M5.Ex_I2C once, probes 0x20 and configures all inputs.
// Returns false if the expander does not ACK (no keypad connected).
bool keypadHwBegin();

enum class KeypadRead : uint8_t {
    Ok,             // mask valid
    Nack,           // NACK / bus error: keypad gone, mask untouched
    NeedsReconfig,  // chip answers but lost its configuration (silent reset):
                    // call keypadHwBegin() again, drop this sample, mask untouched
};

// Reads the 9 keys: bit i = key i+1 (bits 0..8 only), pressed = 1.
// Also reads GPPUA/GPPUB in the same transaction to detect a silent reset.
KeypadRead keypadHwRead(uint16_t& mask);
