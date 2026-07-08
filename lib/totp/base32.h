#pragma once
#include <cstdint>
#include <string>
#include <vector>

// RFC-4648-Base32. Ignoriert '=' und Leerzeichen, akzeptiert Kleinbuchstaben.
// false bei ungueltigen Zeichen; out wird immer geleert.
bool base32Decode(const std::string& input, std::vector<uint8_t>& out);
