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

// Kontraktvergleich Browser<->Geraet: exakte otpauth-URI, wie sie
// web/aegis-decrypt.js aus einem entschluesselten Aegis-Eintrag erzeugt
// (siehe web/test/aegis-decrypt.test.js), muss vom Geraeteparser identisch
// verstanden werden.
void test_otpauth_matches_browser_generated_uri() {
    Account a;
    TEST_ASSERT_TRUE(parseOtpauthUri(
        "otpauth://totp/ACME:alice%40example.com"
        "?secret=JBSWY3DPEHPK3PXP&algorithm=SHA1&digits=6&period=30&issuer=ACME", a));
    TEST_ASSERT_EQUAL_STRING("ACME", a.issuer.c_str());
    TEST_ASSERT_EQUAL_STRING("alice@example.com", a.label.c_str());
    TEST_ASSERT_EQUAL_STRING("JBSWY3DPEHPK3PXP", a.secret.c_str());
    TEST_ASSERT_EQUAL(30, (int)a.period);
    TEST_ASSERT_EQUAL(6, (int)a.digits);
}

static int colorOf(const char* extra) {
    Account a;
    std::string uri = "otpauth://totp/x?secret=JBSWY3DPEHPK3PXP";
    uri += extra;
    TEST_ASSERT_TRUE(parseOtpauthUri(uri, a));
    return (int)a.color;
}

void test_color_param() {
    TEST_ASSERT_EQUAL(5, colorOf("&color=5"));
    TEST_ASSERT_EQUAL(12, colorOf("&color=12"));
    TEST_ASSERT_EQUAL(0, colorOf("&color=13"));
    TEST_ASSERT_EQUAL(0, colorOf("&color=0"));
    TEST_ASSERT_EQUAL(0, colorOf("&color=abc"));
    TEST_ASSERT_EQUAL(0, colorOf("&color=-1"));
    TEST_ASSERT_EQUAL(0, colorOf(""));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_otpauth_full_uri);
    RUN_TEST(test_otpauth_minimal_uri_defaults);
    RUN_TEST(test_otpauth_rejects);
    RUN_TEST(test_otpauth_matches_browser_generated_uri);
    RUN_TEST(test_color_param);
    return UNITY_END();
}
