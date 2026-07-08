#include <unity.h>
#include <cstdint>
#include <cstring>
#include <string>
#include "ap_password.h"

void setUp() {}
void tearDown() {}

void test_maps_bytes_to_unambiguous_alphabet() {
    const uint8_t b[] = {0, 1, 2, 3, 4, 5, 6, 7};
    TEST_ASSERT_EQUAL_STRING("ABCDEFGH", apPasswordFromBytes(b, 8).c_str());
}

void test_only_low_5_bits_used_and_length() {
    // 0x20 & 0x1f = 0 -> 'A', 0x21 & 0x1f = 1 -> 'B', 0xff & 0x1f = 31 -> '9'
    const uint8_t b[] = {0x20, 0x21, 0xff};
    std::string s = apPasswordFromBytes(b, 3);
    TEST_ASSERT_EQUAL_UINT(3, (unsigned)s.size());
    TEST_ASSERT_EQUAL_STRING("AB9", s.c_str());
}

void test_no_ambiguous_chars() {
    uint8_t all[32];
    for (int i = 0; i < 32; i++) all[i] = (uint8_t)i;
    std::string s = apPasswordFromBytes(all, 32);
    TEST_ASSERT_EQUAL_UINT(32, (unsigned)s.size());
    TEST_ASSERT_NULL(strpbrk(s.c_str(), "IO01"));  // keine mehrdeutigen Zeichen
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_maps_bytes_to_unambiguous_alphabet);
    RUN_TEST(test_only_low_5_bits_used_and_length);
    RUN_TEST(test_no_ambiguous_chars);
    return UNITY_END();
}
