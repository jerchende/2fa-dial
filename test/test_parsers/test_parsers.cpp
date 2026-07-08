#include <unity.h>
#include <string>
#include <vector>
#include "otpauth_parser.h"
#include "aegis_parser.h"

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

static const char* AEGIS_SAMPLE = R"json({
  "version": 1,
  "header": {"slots": null, "params": null},
  "db": {"version": 3, "entries": [
    {"type": "totp", "uuid": "u1", "name": "johannes@example.org", "issuer": "GitHub",
     "info": {"secret": "JBSWY3DPEHPK3PXP", "algo": "SHA1", "digits": 6, "period": 30}},
    {"type": "steam", "uuid": "u2", "name": "steamuser", "issuer": "Steam",
     "info": {"secret": "JBSWY3DPEHPK3PXP", "algo": "SHA1", "digits": 5, "period": 30}}
  ]}
})json";

void test_aegis_import() {
    std::vector<Account> out;
    TEST_ASSERT_EQUAL(1, parseAegisExport(AEGIS_SAMPLE, out));  // steam wird uebersprungen
    TEST_ASSERT_EQUAL(1, (int)out.size());
    TEST_ASSERT_EQUAL_STRING("GitHub", out[0].issuer.c_str());
    TEST_ASSERT_EQUAL_STRING("johannes@example.org", out[0].label.c_str());
    TEST_ASSERT_EQUAL(30, (int)out[0].period);
}

void test_aegis_rejects_encrypted_and_garbage() {
    std::vector<Account> out;
    TEST_ASSERT_EQUAL(-1, parseAegisExport("{\"db\": \"BASE64GEDOENS\"}", out));  // verschluesselt
    TEST_ASSERT_EQUAL(-1, parseAegisExport("kein json", out));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_otpauth_full_uri);
    RUN_TEST(test_otpauth_minimal_uri_defaults);
    RUN_TEST(test_otpauth_rejects);
    RUN_TEST(test_aegis_import);
    RUN_TEST(test_aegis_rejects_encrypted_and_garbage);
    return UNITY_END();
}
