#include <unity.h>
#include <string>
#include <vector>
#include "otpauth_parser.h"

void setUp() {}
void tearDown() {}

void test_otpauth_full_uri() {
    Account a;
    TEST_ASSERT_TRUE(parseOtpauthUri(
        "otpauth://totp/GitHub:johannes%40example.org"
        "?secret=JBSWY3DPEHPK3PXP&issuer=GitHub&period=30&digits=6", a));
    TEST_ASSERT_EQUAL_STRING("GitHub", a.issuer.c_str());
    TEST_ASSERT_EQUAL_STRING("johannes@example.org", a.label.c_str());
    TEST_ASSERT_EQUAL_STRING("JBSWY3DPEHPK3PXP", a.secret.c_str());
    TEST_ASSERT_EQUAL(30, (int)a.period);
    TEST_ASSERT_EQUAL(6, (int)a.digits);
}

void test_otpauth_minimal_uri_defaults() {
    Account a;
    TEST_ASSERT_TRUE(parseOtpauthUri("otpauth://totp/nur-label?secret=JBSWY3DPEHPK3PXP", a));
    TEST_ASSERT_EQUAL_STRING("", a.issuer.c_str());
    TEST_ASSERT_EQUAL_STRING("nur-label", a.label.c_str());
    TEST_ASSERT_EQUAL(30, (int)a.period);
    TEST_ASSERT_EQUAL(6, (int)a.digits);
}

void test_otpauth_rejects() {
    Account a;
    TEST_ASSERT_FALSE(parseOtpauthUri("otpauth://hotp/x?secret=JBSWY3DPEHPK3PXP", a));
    TEST_ASSERT_FALSE(parseOtpauthUri("otpauth://totp/x?secret=189abc", a));       // kein Base32
    TEST_ASSERT_FALSE(parseOtpauthUri("otpauth://totp/x", a));                     // kein Secret
    TEST_ASSERT_FALSE(parseOtpauthUri(
        "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP&algorithm=SHA256", a));          // Stufe 1: nur SHA1
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_otpauth_full_uri);
    RUN_TEST(test_otpauth_minimal_uri_defaults);
    RUN_TEST(test_otpauth_rejects);
    return UNITY_END();
}
