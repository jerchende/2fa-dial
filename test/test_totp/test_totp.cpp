#include <unity.h>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include "base32.h"
#include "sha1.h"

void setUp() {}
void tearDown() {}

static std::string b32(const std::string& in) {
    std::vector<uint8_t> out;
    if (!base32Decode(in, out)) return "<err>";
    return std::string(out.begin(), out.end());
}

static std::string hex(const uint8_t* d, size_t n) {
    char buf[3]; std::string s;
    for (size_t i = 0; i < n; i++) { snprintf(buf, 3, "%02x", d[i]); s += buf; }
    return s;
}

void test_base32_rfc4648_vectors() {
    TEST_ASSERT_EQUAL_STRING("", b32("").c_str());
    TEST_ASSERT_EQUAL_STRING("f", b32("MY======").c_str());
    TEST_ASSERT_EQUAL_STRING("fo", b32("MZXQ====").c_str());
    TEST_ASSERT_EQUAL_STRING("foo", b32("MZXW6===").c_str());
    TEST_ASSERT_EQUAL_STRING("foob", b32("MZXW6YQ=").c_str());
    TEST_ASSERT_EQUAL_STRING("fooba", b32("MZXW6YTB").c_str());
    TEST_ASSERT_EQUAL_STRING("foobar", b32("MZXW6YTBOI======").c_str());
}

void test_base32_lowercase_and_invalid() {
    TEST_ASSERT_EQUAL_STRING("foobar", b32("mzxw6ytboi").c_str());
    TEST_ASSERT_EQUAL_STRING("<err>", b32("MZ1W6===").c_str());  // '1' ist kein Base32
}

void test_sha1_abc() {
    uint8_t d[20];
    sha1((const uint8_t*)"abc", 3, d);
    TEST_ASSERT_EQUAL_STRING("a9993e364706816aba3e25717850c26c9cd0d89d", hex(d, 20).c_str());
}

void test_hmac_sha1_rfc2202() {
    uint8_t key[20]; memset(key, 0x0b, 20);
    uint8_t d[20];
    hmacSha1(key, 20, (const uint8_t*)"Hi There", 8, d);
    TEST_ASSERT_EQUAL_STRING("b617318655057264e28bc0b6fb378c8ef146be00", hex(d, 20).c_str());
    hmacSha1((const uint8_t*)"Jefe", 4, (const uint8_t*)"what do ya want for nothing?", 28, d);
    TEST_ASSERT_EQUAL_STRING("effcdf6ae5eb2fa2d27416d5f184df9c259a7c79", hex(d, 20).c_str());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_base32_rfc4648_vectors);
    RUN_TEST(test_base32_lowercase_and_invalid);
    RUN_TEST(test_sha1_abc);
    RUN_TEST(test_hmac_sha1_rfc2202);
    return UNITY_END();
}
