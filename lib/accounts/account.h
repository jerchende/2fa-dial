#pragma once
#include <cstdint>
#include <string>

struct Account {
    std::string issuer;
    std::string label;
    std::string secret;   // Base32
    uint32_t period = 30;
    uint32_t digits = 6;
    uint8_t color = 0;    // 0 = keine Icon-Farbe, 1..12 = Farbton (i-1)*30 Grad
};
