#include "keypad_leds.h"
#include <Adafruit_NeoPixel.h>

namespace {

// Port B outer contact is G1. If nothing lights on the real board, try
// GPIO 2 (inner contact) instead; this is the only place to change.
constexpr uint8_t LED_DATA_PIN = 1;

// Total current cap for all 9 LEDs (12 mA per fully driven channel).
constexpr uint16_t LED_MAX_MILLIAMP = 120;

Adafruit_NeoPixel strip(9, LED_DATA_PIN, NEO_GRB + NEO_KHZ800);
bool started = false;

}  // namespace

void keypadLedsBegin() {
    if (started) return;
    strip.begin();  // pin to output, low; sends no data
    started = true;
}

void keypadLedsShow(const Rgb byKey[9]) {
    if (!started) keypadLedsBegin();
    Rgb limited[9];
    for (int i = 0; i < 9; i++) limited[i] = byKey[i];
    limitCurrent(limited, LED_MAX_MILLIAMP);
    Rgb chain[9];
    toChain(limited, chain);
    for (int i = 0; i < 9; i++)
        strip.setPixelColor(i, chain[i].r, chain[i].g, chain[i].b);
    strip.show();
}
