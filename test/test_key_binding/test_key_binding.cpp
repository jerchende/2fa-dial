#include <unity.h>
#include "key_binding.h"

void setUp() {}
void tearDown() {}

static Account mk(const char* issuer, const char* label, const char* secret) {
    Account a;
    a.issuer = issuer;
    a.label = label;
    a.secret = secret;
    return a;
}

static const char* kSecA = "JBSWY3DPEHPK3PXP";
static const char* kSecB = "GEZDGNBVGY3TQOJQ";
static const char* kSecC = "MFRGGZDFMZTWQ2LK";
static const char* kSecD = "NBSWY3DPFQQHO33S";

void test_make_binding_hash_is_16_hex() {
    KeyBinding b = makeBinding(mk("GitHub", "max", kSecA));
    TEST_ASSERT_EQUAL_INT(16, (int)b.secretHash.size());
    for (char c : b.secretHash)
        TEST_ASSERT_TRUE((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
    KeyBinding lower = makeBinding(mk("GitHub", "max", "jbswy3dpehpk3pxp"));
    KeyBinding padded = makeBinding(mk("GitHub", "max", "JBSWY3DPEHPK3PXP===="));
    TEST_ASSERT_EQUAL_STRING(b.secretHash.c_str(), lower.secretHash.c_str());
    TEST_ASSERT_EQUAL_STRING(b.secretHash.c_str(), padded.secretHash.c_str());
}

void test_make_binding_undecodable_secret_has_empty_hash() {
    KeyBinding b = makeBinding(mk("X", "y", "not*base32!"));
    TEST_ASSERT_EQUAL_INT(0, (int)b.secretHash.size());
    TEST_ASSERT_FALSE(b.empty());
}

void test_resolve_after_reorder() {
    Account a = mk("A", "a", kSecA), b = mk("B", "b", kSecB), c = mk("C", "c", kSecC);
    KeyBinding kb = makeBinding(b);
    TEST_ASSERT_EQUAL_INT(2, resolveBinding(kb, {c, a, b}));
}

void test_resolve_after_rename_via_secret() {
    KeyBinding kb = makeBinding(mk("GitHub", "max", kSecA));
    std::vector<Account> list = {mk("Other", "o", kSecB), mk("GitHub Inc", "max", kSecA)};
    TEST_ASSERT_EQUAL_INT(1, resolveBinding(kb, list));
}

void test_resolve_after_rekey_via_name() {
    KeyBinding kb = makeBinding(mk("GitHub", "max", kSecA));
    std::vector<Account> list = {mk("Other", "o", kSecB), mk("GitHub", "max", kSecC)};
    TEST_ASSERT_EQUAL_INT(1, resolveBinding(kb, list));
}

void test_deleted_account_is_free() {
    KeyBinding kb = makeBinding(mk("GitHub", "max", kSecA));
    std::vector<Account> list = {mk("Other", "o", kSecB), mk("Mail", "m", kSecC)};
    TEST_ASSERT_EQUAL_INT(-1, resolveBinding(kb, list));
}

void test_empty_binding_resolves_to_free() {
    KeyBinding kb;
    TEST_ASSERT_TRUE(kb.empty());
    TEST_ASSERT_EQUAL_INT(-1, resolveBinding(kb, {mk("", "", kSecA)}));
}

void test_empty_names_never_name_match() {
    KeyBinding kb = makeBinding(mk("", "", kSecA));
    TEST_ASSERT_EQUAL_INT(-1, resolveBinding(kb, {mk("", "", kSecB)}));
}

void test_secret_match_wins_over_name_match() {
    KeyBinding kb = makeBinding(mk("GitHub", "max", kSecA));
    std::vector<Account> list = {mk("GitHub", "max", kSecD), mk("Renamed", "x", kSecA)};
    TEST_ASSERT_EQUAL_INT(1, resolveBinding(kb, list));
}

void test_serialize_roundtrip() {
    KeyBinding b = makeBinding(mk("Bank & Co", "me@x.de", kSecA));
    KeyBinding out;
    TEST_ASSERT_TRUE(parseBinding(serializeBinding(b), out));
    TEST_ASSERT_EQUAL_STRING(b.secretHash.c_str(), out.secretHash.c_str());
    TEST_ASSERT_EQUAL_STRING(b.issuer.c_str(), out.issuer.c_str());
    TEST_ASSERT_EQUAL_STRING(b.label.c_str(), out.label.c_str());
}

void test_serialize_roundtrip_empty_fields() {
    KeyBinding b = makeBinding(mk("", "", "!!"));
    KeyBinding out;
    out.issuer = "stale";
    TEST_ASSERT_TRUE(parseBinding(serializeBinding(b), out));
    TEST_ASSERT_TRUE(out.empty());
}

void test_parse_rejects_wrong_field_count() {
    KeyBinding out;
    TEST_ASSERT_FALSE(parseBinding("kaputt", out));
    TEST_ASSERT_FALSE(parseBinding("a\x1f" "b", out));
    TEST_ASSERT_FALSE(parseBinding("a\x1f" "b\x1f" "c\x1f" "d", out));
}

void test_grid_label() {
    TEST_ASSERT_EQUAL_STRING("GitH", gridLabel(mk("GitHub", "x", kSecA)).c_str());
    TEST_ASSERT_EQUAL_STRING("ab", gridLabel(mk("", "ab", kSecA)).c_str());
    TEST_ASSERT_EQUAL_STRING("?", gridLabel(mk("", "", kSecA)).c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_make_binding_hash_is_16_hex);
    RUN_TEST(test_make_binding_undecodable_secret_has_empty_hash);
    RUN_TEST(test_resolve_after_reorder);
    RUN_TEST(test_resolve_after_rename_via_secret);
    RUN_TEST(test_resolve_after_rekey_via_name);
    RUN_TEST(test_deleted_account_is_free);
    RUN_TEST(test_empty_binding_resolves_to_free);
    RUN_TEST(test_empty_names_never_name_match);
    RUN_TEST(test_secret_match_wins_over_name_match);
    RUN_TEST(test_serialize_roundtrip);
    RUN_TEST(test_serialize_roundtrip_empty_fields);
    RUN_TEST(test_parse_rejects_wrong_field_count);
    RUN_TEST(test_grid_label);
    return UNITY_END();
}
