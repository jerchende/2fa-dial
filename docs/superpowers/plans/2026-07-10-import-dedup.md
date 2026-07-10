# Duplikatserkennung beim Import — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Re-Importe (Aegis oder otpauth) duplizieren keine Accounts mehr — vorhandene Eintraege werden erkannt (Secret- oder Name-Match) und aktualisiert.

**Architecture:** Pure Merge-Funktion `mergeAccounts` in `lib/accounts/account_merge.{h,cpp}` (nativ testbar, Muster wie `otpauth_parser`), die `handleAdd` in `src/setup_portal.cpp` statt der `push_back`-Schleife aufruft. Match zweistufig: erst dekodierte Secret-Bytes, dann exakter Issuer+Label-Vergleich.

**Tech Stack:** PlatformIO (env `m5dial` = ESP32-S3/Arduino, env `native` = Host-Tests mit Unity), `base32Decode` aus `lib/totp`.

Spec: `docs/superpowers/specs/2026-07-10-import-dedup-design.md`

## Global Constraints

- C++17, keine neuen `lib_deps`.
- Code-Kommentare ASCII-only, keine Umlaute, keine em-dashes (`--` statt „—").
- Commit-Stil: Angular (`feat:` …), kurz, imperativ, kein Ticket, KEIN Claude-Co-Author-Trailer.
- Tests per Shell: `pio test -e native` (Projekt ist nicht in IntelliJ geöffnet); Befehle aus `/Users/jerchen/coding/2fa-dial`; falls `pio` nicht im PATH: `~/.platformio/penv/bin/pio`.
- `Account`-Felder (aus `lib/accounts/account.h`): `std::string issuer, label, secret; uint32_t period = 30; uint32_t digits = 6;`.
- `base32Decode`-Signatur: `bool base32Decode(const std::string& input, std::vector<uint8_t>& out);` (aus `lib/totp/base32.h`).
- Portal-Meldung exakt: `"<added> neu, <updated> aktualisiert, <unchanged> unveraendert"`.

---

### Task 1: `mergeAccounts` in `lib/accounts` (TDD)

**Files:**
- Create: `lib/accounts/account_merge.h`
- Create: `lib/accounts/account_merge.cpp`
- Test: `test/test_account_merge/test_account_merge.cpp`

**Interfaces:**
- Consumes: `Account` aus `lib/accounts/account.h`, `base32Decode` aus `lib/totp/base32.h` (lib/accounts nutzt lib/totp bereits im Parser — PlatformIO-LDF loest das auf).
- Produces: `struct MergeStats { int added; int updated; int unchanged; }` und `MergeStats mergeAccounts(std::vector<Account>& existing, const std::vector<Account>& incoming)` — Task 2 ruft das aus `setup_portal.cpp` auf.

- [ ] **Step 1: Failing Tests schreiben**

Neue Datei `test/test_account_merge/test_account_merge.cpp`:

```cpp
#include <unity.h>
#include "account_merge.h"

void setUp() {}
void tearDown() {}

// "JBSWY3DPEHPK3PXP" dekodiert zu "Hello!\xde\xad\xbe\xef" -- gueltiges Base32.
static Account mk(const char* issuer, const char* label, const char* secret,
                  uint32_t period = 30, uint32_t digits = 6) {
    Account a;
    a.issuer = issuer;
    a.label = label;
    a.secret = secret;
    a.period = period;
    a.digits = digits;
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
    return UNITY_END();
}
```

Hinweis: `mergeAccounts(ex, {...})` bindet das Initializer-List-Temporary an
den `const&`-Parameter — kein Problem. Falls `base32Decode` die
Kleinschreibung oder das Padding in `test_secret_match_case_und_padding_robust`
wider Erwarten ablehnt (Test schlaegt dann als `added == 1` fehl), den Test
an das tatsaechliche Decoder-Verhalten anpassen und im Report vermerken —
NICHT den Decoder aendern.

- [ ] **Step 2: Tests laufen lassen — muessen fehlschlagen**

Run: `pio test -e native -f test_account_merge`
Expected: Compile-Fehler `account_merge.h: No such file or directory`.

- [ ] **Step 3: Implementierung**

Neue Datei `lib/accounts/account_merge.h`:

```cpp
#pragma once
#include <vector>
#include "account.h"

struct MergeStats {
    int added = 0;
    int updated = 0;
    int unchanged = 0;
};

// Mergt Import-Eintraege in die bestehende Liste statt sie anzuhaengen.
// Match je Eintrag: 1. dekodierte Secret-Bytes, 2. exakter Issuer+Label-
// Vergleich (entfaellt, wenn beide leer). Treffer ersetzen den Bestands-
// eintrag an Ort und Stelle ("Aegis ist Master"), sonst wird angehaengt.
// Bestands-Duplikate werden nicht bereinigt (erster Treffer gewinnt).
MergeStats mergeAccounts(std::vector<Account>& existing,
                         const std::vector<Account>& incoming);
```

Neue Datei `lib/accounts/account_merge.cpp`:

```cpp
#include "account_merge.h"
#include "base32.h"

namespace {

bool sameSecret(const Account& a, const Account& b) {
    std::vector<uint8_t> da, db;
    if (!base32Decode(a.secret, da) || !base32Decode(b.secret, db)) return false;
    return !da.empty() && da == db;
}

bool sameName(const Account& inc, const Account& ex) {
    if (inc.issuer.empty() && inc.label.empty()) return false;
    return inc.issuer == ex.issuer && inc.label == ex.label;
}

bool sameFields(const Account& a, const Account& b) {
    return a.issuer == b.issuer && a.label == b.label &&
           a.secret == b.secret && a.period == b.period && a.digits == b.digits;
}

}  // namespace

MergeStats mergeAccounts(std::vector<Account>& existing,
                         const std::vector<Account>& incoming) {
    MergeStats s;
    for (const auto& inc : incoming) {
        Account* hit = nullptr;
        for (auto& ex : existing)
            if (sameSecret(inc, ex)) { hit = &ex; break; }
        if (!hit)
            for (auto& ex : existing)
                if (sameName(inc, ex)) { hit = &ex; break; }
        if (!hit) {
            existing.push_back(inc);
            s.added++;
        } else if (sameFields(*hit, inc)) {
            s.unchanged++;
        } else {
            *hit = inc;
            s.updated++;
        }
    }
    return s;
}
```

- [ ] **Step 4: Tests laufen lassen — muessen bestehen**

Run: `pio test -e native -f test_account_merge`
Expected: `9 Tests 0 Failures 0 Ignored -- OK`

- [ ] **Step 5: Alle nativen Tests (Regression)**

Run: `pio test -e native`
Expected: Alle 6 Suiten PASSED (30 Testfaelle gesamt).

- [ ] **Step 6: Commit**

```bash
git add lib/accounts/account_merge.h lib/accounts/account_merge.cpp test/test_account_merge/test_account_merge.cpp
git commit -m "feat: add account merge with two-stage duplicate matching"
```

---

### Task 2: `handleAdd` nutzt `mergeAccounts`

**Files:**
- Modify: `src/setup_portal.cpp:46-68` (Funktion `handleAdd`) und Include-Block (`src/setup_portal.cpp:1-11`)

**Interfaces:**
- Consumes: `mergeAccounts` / `MergeStats` aus `lib/accounts/account_merge.h` (Task 1).
- Produces: nichts Neues — Endpoint `/add` behaelt Pfad und Fehlerverhalten.

- [ ] **Step 1: Include ergaenzen**

In `src/setup_portal.cpp` nach `#include "otpauth_parser.h"` ergaenzen:

```cpp
#include "account_merge.h"
```

- [ ] **Step 2: `handleAdd` umbauen**

In `handleAdd` NUR die letzten drei Zeilen (nach der Parse-Schleife) ersetzen.
Vorher:

```cpp
    for (const auto& a : parsed) accs->push_back(a);
    storeSave(*accs);
    sendRoot(String((int)parsed.size()) + " Account(s) importiert");
```

Nachher:

```cpp
    MergeStats st = mergeAccounts(*accs, parsed);
    if (st.added + st.updated > 0) storeSave(*accs);  // unveraendert: Flash schonen
    sendRoot(String(st.added) + " neu, " + String(st.updated) +
             " aktualisiert, " + String(st.unchanged) + " unveraendert");
```

Die Parse-Schleife davor (atomare Validierung) bleibt unveraendert.

- [ ] **Step 3: Firmware bauen (Compile-Check)**

Run: `pio run -e m5dial`
Expected: `SUCCESS`, keine Warnungen zu `setup_portal.cpp`/`account_merge`.

- [ ] **Step 4: Native Tests (Regression)**

Run: `pio test -e native`
Expected: Alle Suiten PASSED.

- [ ] **Step 5: Commit**

```bash
git add src/setup_portal.cpp
git commit -m "feat: dedupe accounts on import instead of appending"
```

---

### Verifikation am Geraet (durch den Nutzer)

Nach dem Flashen (`pio run -e m5dial -t upload`):

1. Aegis-Datei erneut importieren → Meldung „0 neu, … aktualisiert/unveraendert",
   keine neuen Duplikate in der Liste.
2. Die vorhandenen Alt-Duplikate einzeln im Portal loeschen (werden absichtlich
   nicht automatisch bereinigt).
3. Einen Eintrag in Aegis umbenennen, erneut importieren → Name auf dem Geraet
   aktualisiert, Anzahl unveraendert.
