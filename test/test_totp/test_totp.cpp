#include <unity.h>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>
#include "base32.h"

void setUp() {}
void tearDown() {}

static std::string b32(const std::string& in) {
    std::vector<uint8_t> out;
    if (!base32Decode(in, out)) return "<err>";
    return std::string(out.begin(), out.end());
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

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_base32_rfc4648_vectors);
    RUN_TEST(test_base32_lowercase_and_invalid);
    return UNITY_END();
}
