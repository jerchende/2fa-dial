#include "ap_password.h"

namespace {
// 32 Zeichen, ohne I, O, 0, 1 (Verwechslungsgefahr auf dem runden Display).
constexpr char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
}

std::string apPasswordFromBytes(const uint8_t* bytes, size_t len) {
    std::string s;
    s.reserve(len);
    for (size_t i = 0; i < len; i++) {
        s += ALPHABET[bytes[i] & 0x1f];  // untere 5 Bit, biasfrei (256 / 32 = 8)
    }
    return s;
}
