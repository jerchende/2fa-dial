#include "key_leds.h"

namespace {

uint8_t scale(uint8_t v, uint32_t percent) {
    return static_cast<uint8_t>(v * percent / 100);
}

Rgb scaled(Rgb c, uint32_t percent) {
    return {scale(c.r, percent), scale(c.g, percent), scale(c.b, percent)};
}

// 2^32 is not a multiple of the pulse period (2^32 mod 600 = 496).
constexpr uint32_t kWrapOffset = static_cast<uint32_t>((1ull << 32) % kPulsePeriodMs);

// Pulse phase 0..kPulsePeriodMs-1. A plain nowMs % period jumps at the
// millis() wrap. The upper half of the range uses the plain remainder, the
// lower half is shifted by kWrapOffset: the phase is then
// continuous across the wrap and the only jump sits at 2^31 (one pulse step
// every 24 days).
uint32_t pulsePhase(uint32_t nowMs) {
    if (nowMs < 0x80000000u) return (nowMs + kWrapOffset) % kPulsePeriodMs;
    return nowMs % kPulsePeriodMs;
}

}  // namespace

Rgb paletteColor(uint8_t index) {
    if (index == 0 || index >= kColorCount) return {255, 255, 255};
    uint32_t hue = static_cast<uint32_t>(index - 1) * 30;
    uint32_t sector = hue / 60;
    uint8_t f = static_cast<uint8_t>((hue % 60) * 255 / 60);
    uint8_t inv = static_cast<uint8_t>(255 - f);
    switch (sector) {
        case 0:  return {255, f, 0};
        case 1:  return {inv, 255, 0};
        case 2:  return {0, 255, f};
        case 3:  return {0, inv, 255};
        case 4:  return {f, 0, 255};
        default: return {255, 0, inv};
    }
}

Rgb ledColor(LedState s, Rgb base, uint32_t nowMs) {
    switch (s) {
        case LedState::Off:    return {0, 0, 0};
        case LedState::Dim:    return scaled(base, 25);
        case LedState::Bright: return base;
        case LedState::Pulse: {
            uint32_t p = pulsePhase(nowMs);
            uint32_t half = kPulsePeriodMs / 2;
            uint32_t tri = p < half ? p : kPulsePeriodMs - p;  // 0..300
            return scaled(base, 20 + 80 * tri / half);
        }
    }
    return {0, 0, 0};
}

void limitCurrent(Rgb byKey[9], uint16_t maxMilliamp) {
    uint32_t sum = 0;
    for (int i = 0; i < 9; i++) sum += byKey[i].r + byKey[i].g + byKey[i].b;
    uint32_t mA = sum * kMilliampPerChannel / 255;
    if (mA <= maxMilliamp) return;
    // factor = max / (sum * 12 / 255), rounded down so the limit always holds
    uint32_t num = static_cast<uint32_t>(maxMilliamp) * 255;
    uint32_t den = sum * kMilliampPerChannel;
    for (int i = 0; i < 9; i++) {
        byKey[i].r = static_cast<uint8_t>(byKey[i].r * num / den);
        byKey[i].g = static_cast<uint8_t>(byKey[i].g * num / den);
        byKey[i].b = static_cast<uint8_t>(byKey[i].b * num / den);
    }
}

void toChain(const Rgb byKey[9], Rgb chain[9]) {
    for (int i = 0; i < 9; i++) chain[i] = byKey[kLedChain[i] - 1];
}

uint8_t colorFromName(const std::string& issuer, const std::string& label) {
    const std::string& s = issuer.empty() ? label : issuer;
    if (s.empty()) return 1;
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + ('a' - 'A'));
        h ^= c;
        h *= 16777619u;
    }
    return static_cast<uint8_t>(1 + h % 12);
}

uint8_t effectiveColor(uint8_t keySetting, const Account& a) {
    if (keySetting < kColorCount) return keySetting;
    if (a.color >= 1 && a.color <= 12) return a.color;
    return colorFromName(a.issuer, a.label);
}

void keyLedFrame(const int keyAcct[9], const std::vector<Account>& accounts,
                 int cur, int heldKey, int ringKey, const uint8_t keyColor[9],
                 bool dimmed, uint32_t nowMs, Rgb out[9]) {
    const int n = static_cast<int>(accounts.size());
    if (cur < 0 || cur >= n) cur = 0;
    for (int k = 0; k < 9; k++) {
        out[k] = {0, 0, 0};
        if (n == 0) continue;
        int idx = keyAcct[k];
        const Account* acc = idx >= 0 && idx < n ? &accounts[idx] : nullptr;
        Rgb base{0, 0, 0};
        LedState st = LedState::Off;
        if (ringKey == k + 1 && acc) {
            st = LedState::Bright;
            base = paletteColor(effectiveColor(keyColor[k], *acc));
        } else if (heldKey == k + 1) {
            st = LedState::Pulse;
            base = acc ? paletteColor(effectiveColor(keyColor[k], *acc))
                       : paletteColor(effectiveColor(kColorAuto, accounts[cur]));
        } else if (acc) {
            st = idx == cur ? LedState::Bright : LedState::Dim;
            base = paletteColor(effectiveColor(keyColor[k], *acc));
        }
        out[k] = ledColor(st, base, nowMs);
        if (dimmed) {
            out[k].r /= 2;
            out[k].g /= 2;
            out[k].b /= 2;
        }
    }
}
