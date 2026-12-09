#pragma once
#include <cstdint>
#include <string>
#include "account.h"

// Pure logic for the keypad LEDs (colours, brightness states, current limit,
// chain order). No hardware access; see src/keypad_leds.* for the driver.

struct Rgb {
    uint8_t r, g, b;
};

enum class LedState : uint8_t { Off, Dim, Bright, Pulse };

// LED index in the data chain -> key number (1..9).
constexpr uint8_t kLedChain[9] = {1, 2, 3, 6, 5, 4, 7, 8, 9};

// Palette: 0 = white, 1..12 = hue (index - 1) * 30 degrees (1 red, 5 green, 9 blue).
constexpr uint8_t kColorCount = 13;

// Per-key colour setting meaning "use the colour of the bound account".
constexpr uint8_t kColorAuto = 255;

constexpr uint32_t kPulsePeriodMs = 600;
constexpr uint16_t kMilliampPerChannel = 12;  // one fully driven colour channel

Rgb paletteColor(uint8_t index);  // index >= kColorCount -> white

// Off 0 %, Dim 25 %, Bright 100 %, Pulse triangle 20..100 % with a period of
// 600 ms. The pulse phase is continuous across the millis() wrap.
Rgb ledColor(LedState s, Rgb base, uint32_t nowMs);

// Scales all keys by the same factor if the summed channel current exceeds
// maxMilliamp (12 mA per fully driven channel).
void limitCurrent(Rgb byKey[9], uint16_t maxMilliamp);

// chain[i] = byKey[kLedChain[i] - 1]
void toChain(const Rgb byKey[9], Rgb chain[9]);

// 1..12: 1 + FNV-1a-32(issuer lowercased, label if issuer is empty) % 12;
// both empty -> 1.
uint8_t colorFromName(const std::string& issuer, const std::string& label);

// keySetting < kColorCount -> keySetting; otherwise a.color 1..12 -> a.color;
// otherwise colorFromName.
uint8_t effectiveColor(uint8_t keySetting, const Account& a);
