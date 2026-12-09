#pragma once
#include <cstdint>

// Bits 0..6 of each MCP23017 port are the key inputs; bit 7 stays output
// (GPA7/GPB7 cannot be read). keypadHwBegin() writes this value to IODIR,
// IPOL and GPPU of both ports.
constexpr uint8_t kExpanderInputs = 0x7F;

// True if the pull-up registers no longer hold what keypadHwBegin() wrote.
// A power-on reset without a NACK (supply glitch on the dock) clears them
// to 0 while the chip keeps answering.
inline bool expanderConfigLost(uint8_t gppuA, uint8_t gppuB) {
    return gppuA != kExpanderInputs || gppuB != kExpanderInputs;
}
