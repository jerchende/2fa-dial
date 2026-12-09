#include <unity.h>
#include "account_merge.h"

void setUp() {}
void tearDown() {}

// "JBSWY3DPEHPK3PXP" dekodiert zu "Hello!\xde\xad\xbe\xef" -- gueltiges Base32.
static Account mk(const char* issuer, const char* label, const char* secret,
                  uint32_t period = 30, uint32_t digits = 6, uint8_t color = 0) {
    Account a;
    a.issuer = issuer;
    a.label = label;
    a.secret = secret;
    a.period = period;
    a.digits = digits;
    a.color = color;
    return a;
}

void test_neues_secret_wird_angehaengt() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP")};
    MergeStats s = mergeAccounts(ex, {mk("Mail", "max", "GEZDGNBVGY3TQOJQ")});
    TEST_ASSERT_EQUAL_INT(2, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.added);
    TEST_ASSERT_EQUAL_INT(0, s.updated);
    TEST_ASSERT_EQUAL_INT(0, s.unchanged);
}

void test_secret_match_aktualisiert_namen() {
    std::vector<Account> ex = {mk("GitHub", "max@web.de", "JBSWY3DPEHPK3PXP")};
    // gleiches Secret, nur umbenannt -> Update statt Duplikat
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "max.mustermann", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(1, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_STRING("max.mustermann", ex[0].label.c_str());
}

void test_secret_match_case_und_padding_robust() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP")};
    // gleiche Bytes, aber kleingeschrieben und mit Padding
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "neu", "jbswy3dpehpk3pxp====")});
    TEST_ASSERT_EQUAL_INT(1, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_STRING("neu", ex[0].label.c_str());
}

void test_identischer_eintrag_zaehlt_unchanged() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP")};
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "max", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(1, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(0, s.added);
    TEST_ASSERT_EQUAL_INT(0, s.updated);
    TEST_ASSERT_EQUAL_INT(1, s.unchanged);
}

void test_name_match_aktualisiert_secret() {
    std::vector<Account> ex = {mk("GitHub", "max@web.de", "JBSWY3DPEHPK3PXP")};
    // 2FA neu eingerichtet: gleicher Dienst, neues Secret
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "max@web.de", "GEZDGNBVGY3TQOJQ")});
    TEST_ASSERT_EQUAL_INT(1, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_STRING("GEZDGNBVGY3TQOJQ", ex[0].secret.c_str());
}

void test_leerer_name_matcht_nie_ueber_namen() {
    std::vector<Account> ex = {mk("", "", "JBSWY3DPEHPK3PXP")};
    // beide anonym, verschiedene Secrets -> koexistieren
    MergeStats s = mergeAccounts(ex, {mk("", "", "GEZDGNBVGY3TQOJQ")});
    TEST_ASSERT_EQUAL_INT(2, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.added);
}

void test_duplikat_im_batch_wird_dedupliziert() {
    std::vector<Account> ex;
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "alt", "JBSWY3DPEHPK3PXP"),
                                      mk("GitHub", "neu", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(1, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.added);
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_STRING("neu", ex[0].label.c_str());
}

void test_bestandsduplikate_bleiben_unangetastet() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP"),
                               mk("GitHub", "max", "JBSWY3DPEHPK3PXP")};
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "neu", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(2, (int)ex.size());          // nichts geloescht
    TEST_ASSERT_EQUAL_STRING("neu", ex[0].label.c_str());  // erster aktualisiert
    TEST_ASSERT_EQUAL_STRING("max", ex[1].label.c_str());  // zweiter unveraendert
    TEST_ASSERT_EQUAL_INT(1, s.updated);
}

void test_gemischter_batch_zaehlt_korrekt() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP"),
                               mk("Mail", "max", "GEZDGNBVGY3TQOJQ")};
    MergeStats s = mergeAccounts(ex, {
        mk("GitHub", "max", "JBSWY3DPEHPK3PXP"),        // unchanged
        mk("Mail", "max.mustermann", "GEZDGNBVGY3TQOJQ"), // updated (Secret-Match)
        mk("Bank", "max", "MFRGGZDFMZTWQ2LK")});          // added
    TEST_ASSERT_EQUAL_INT(3, (int)ex.size());
    TEST_ASSERT_EQUAL_INT(1, s.added);
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_INT(1, s.unchanged);
}

void test_merge_keeps_color_when_incoming_has_none() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP", 30, 6, 4)};
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "max", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(1, s.unchanged);
    TEST_ASSERT_EQUAL_INT(0, s.updated);
    TEST_ASSERT_EQUAL_INT(4, ex[0].color);
    s = mergeAccounts(ex, {mk("GitHub", "neu", "JBSWY3DPEHPK3PXP")});
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_STRING("neu", ex[0].label.c_str());
    TEST_ASSERT_EQUAL_INT(4, ex[0].color);
}

void test_merge_updates_color() {
    std::vector<Account> ex = {mk("GitHub", "max", "JBSWY3DPEHPK3PXP", 30, 6, 4)};
    MergeStats s = mergeAccounts(ex, {mk("GitHub", "max", "JBSWY3DPEHPK3PXP", 30, 6, 7)});
    TEST_ASSERT_EQUAL_INT(1, s.updated);
    TEST_ASSERT_EQUAL_INT(7, ex[0].color);
}

void test_new_account_carries_color() {
    std::vector<Account> ex;
    MergeStats s = mergeAccounts(ex, {mk("Mail", "max", "GEZDGNBVGY3TQOJQ", 30, 6, 3)});
    TEST_ASSERT_EQUAL_INT(1, s.added);
    TEST_ASSERT_EQUAL_INT(3, ex[0].color);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_neues_secret_wird_angehaengt);
    RUN_TEST(test_secret_match_aktualisiert_namen);
    RUN_TEST(test_secret_match_case_und_padding_robust);
    RUN_TEST(test_identischer_eintrag_zaehlt_unchanged);
    RUN_TEST(test_name_match_aktualisiert_secret);
    RUN_TEST(test_leerer_name_matcht_nie_ueber_namen);
    RUN_TEST(test_duplikat_im_batch_wird_dedupliziert);
    RUN_TEST(test_bestandsduplikate_bleiben_unangetastet);
    RUN_TEST(test_gemischter_batch_zaehlt_korrekt);
    RUN_TEST(test_merge_keeps_color_when_incoming_has_none);
    RUN_TEST(test_merge_updates_color);
    RUN_TEST(test_new_account_carries_color);
    return UNITY_END();
}
