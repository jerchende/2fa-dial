#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// Bildet Zufallsbytes auf ein AP-Passwort ab (eindeutiges Alphabet, len Zeichen).
std::string apPasswordFromBytes(const uint8_t* bytes, size_t len);
