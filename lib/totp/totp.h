#pragma once
#include <cstdint>
#include <string>

struct TotpResult {
    bool ok;
    std::string code;
};

// RFC 6238 (HMAC-SHA1). secret als Base32-String.
TotpResult totpGenerate(const std::string& base32Secret, uint64_t unixTime,
                        uint32_t period = 30, uint32_t digits = 6);
int totpSecondsRemaining(uint64_t unixTime, uint32_t period = 30);
