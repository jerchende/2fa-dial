#pragma once
#include <cstdint>
#include <cstddef>

void sha1(const uint8_t* data, size_t len, uint8_t digest[20]);
void hmacSha1(const uint8_t* key, size_t keyLen,
              const uint8_t* msg, size_t msgLen, uint8_t digest[20]);
