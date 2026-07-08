#include "totp.h"
#include "base32.h"
#include "sha1.h"
#include <cstdio>
#include <vector>

TotpResult totpGenerate(const std::string& base32Secret, uint64_t unixTime,
                        uint32_t period, uint32_t digits) {
    std::vector<uint8_t> key;
    if (period == 0 || !base32Decode(base32Secret, key) || key.empty())
        return {false, ""};
    uint64_t counter = unixTime / period;
    uint8_t msg[8];
    for (int i = 0; i < 8; i++) msg[7 - i] = counter >> (8 * i);
    uint8_t mac[20];
    hmacSha1(key.data(), key.size(), msg, 8, mac);
    int off = mac[19] & 0x0F;
    uint32_t bin = ((uint32_t)(mac[off] & 0x7F) << 24) | ((uint32_t)mac[off + 1] << 16) |
                   ((uint32_t)mac[off + 2] << 8) | mac[off + 3];
    uint32_t mod = 1;
    for (uint32_t i = 0; i < digits; i++) mod *= 10;
    char buf[11];
    snprintf(buf, sizeof(buf), "%0*u", (int)digits, bin % mod);
    return {true, buf};
}

int totpSecondsRemaining(uint64_t unixTime, uint32_t period) {
    return (int)(period - (unixTime % period));
}
