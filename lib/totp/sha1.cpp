#include "sha1.h"
#include <cstring>
#include <vector>

namespace {

inline uint32_t rol(uint32_t v, int b) { return (v << b) | (v >> (32 - b)); }

void processBlock(uint32_t h[5], const uint8_t* block) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)block[i * 4] << 24 | (uint32_t)block[i * 4 + 1] << 16 |
               (uint32_t)block[i * 4 + 2] << 8 | block[i * 4 + 3];
    for (int i = 16; i < 80; i++)
        w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
        uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

}  // namespace

void sha1(const uint8_t* data, size_t len, uint8_t digest[20]) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    size_t i = 0;
    for (; i + 64 <= len; i += 64) processBlock(h, data + i);
    uint8_t block[64] = {0};
    size_t rem = len - i;
    memcpy(block, data + i, rem);
    block[rem] = 0x80;
    if (rem >= 56) { processBlock(h, block); memset(block, 0, 64); }
    uint64_t bitLen = (uint64_t)len * 8;
    for (int j = 0; j < 8; j++) block[63 - j] = bitLen >> (8 * j);
    processBlock(h, block);
    for (int j = 0; j < 20; j++) digest[j] = h[j / 4] >> (24 - 8 * (j % 4));
}

void hmacSha1(const uint8_t* key, size_t keyLen,
              const uint8_t* msg, size_t msgLen, uint8_t digest[20]) {
    uint8_t k[64] = {0};
    if (keyLen > 64) sha1(key, keyLen, k);
    else memcpy(k, key, keyLen);
    std::vector<uint8_t> inner(64 + msgLen);
    for (int i = 0; i < 64; i++) inner[i] = k[i] ^ 0x36;
    memcpy(inner.data() + 64, msg, msgLen);
    uint8_t innerHash[20];
    sha1(inner.data(), inner.size(), innerHash);
    uint8_t outer[84];
    for (int i = 0; i < 64; i++) outer[i] = k[i] ^ 0x5C;
    memcpy(outer + 64, innerHash, 20);
    sha1(outer, 84, digest);
}
