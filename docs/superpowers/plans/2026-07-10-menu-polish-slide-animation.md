# Menü-Politur & sichtbare Slide-Animation — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Menü ohne klebenden Doppelpunkt hübscher machen (zweifarbig Label/Wert + Pill-Hervorhebung) und die Slide-Animation beim Account-Wechsel deutlich sichtbar machen (300 ms, Ease-Out-Cubic).

**Architecture:** Die Easing-Funktion kommt als pure, header-only Funktion nach `lib/easing/` (Muster: `lib/idle_dimmer/idle_dimmer.h`) und wird nativ getestet. Beide UI-Änderungen sind lokale Umbauten in `src/ui.cpp` (`slideTo` und `menuTick`) ohne neue States oder Persistenz.

**Tech Stack:** PlatformIO (env `m5dial` = ESP32-S3/Arduino, env `native` = Host-Tests mit Unity), M5Dial/M5GFX (`M5Canvas`).

Spec: `docs/superpowers/specs/2026-07-10-menu-polish-slide-animation-design.md`

## Global Constraints

- C++17, keine neuen `lib_deps`.
- UI-Texte und Code-Kommentare ohne Umlaute (ASCII-Transliteration: „Zurueck", „Luecke") — die Display-Fonts sind 7-Bit.
- Commit-Stil: Angular (`feat:`, `fix:` …), kurz, kein Ticket (Projekt hat keins), KEIN Claude-Co-Author-Trailer.
- Tests laufen per Shell: `pio test -e native` (Projekt ist nicht in IntelliJ geöffnet).
- Farben aus der Spec exakt übernehmen: Wert-Orange `0xf39c12`, gedimmt `0x7a4e09`, Pill `0x2a2a2a`.

---

### Task 1: Easing-Helper `easeOutCubic` (TDD)

**Files:**
- Create: `lib/easing/easing.h`
- Test: `test/test_easing/test_easing.cpp`

**Interfaces:**
- Consumes: nichts.
- Produces: `inline float easeOutCubic(float t)` — Eingabe wird auf [0, 1] geklemmt, Rückgabe `1 − (1−t)³`. Task 2 inkludiert das per `#include "easing.h"` (PlatformIO-LDF findet `lib/easing/` automatisch).

- [ ] **Step 1: Failing Test schreiben**

Neue Datei `test/test_easing/test_easing.cpp`:

```cpp
#include <unity.h>
#include "easing.h"

void setUp() {}
void tearDown() {}

void test_randwerte() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, easeOutCubic(0.0f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, easeOutCubic(1.0f));
}

void test_klemmen_ausserhalb_0_1() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, easeOutCubic(-0.5f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, easeOutCubic(1.5f));
}

void test_monoton_und_ease_out() {
    float prev = 0.0f;
    for (int i = 1; i <= 10; i++) {
        float p = easeOutCubic(i / 10.0f);
        TEST_ASSERT(p > prev);
        prev = p;
    }
    // Ease-Out: bei halber Zeit ist schon mehr als der halbe Weg geschafft
    TEST_ASSERT(easeOutCubic(0.5f) > 0.5f);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_randwerte);
    RUN_TEST(test_klemmen_ausserhalb_0_1);
    RUN_TEST(test_monoton_und_ease_out);
    return UNITY_END();
}
```

- [ ] **Step 2: Test laufen lassen — muss fehlschlagen**

Run: `pio test -e native -f test_easing`
Expected: Compile-Fehler `easing.h: No such file or directory` (Header existiert noch nicht).

- [ ] **Step 3: Minimale Implementierung**

Neue Datei `lib/easing/easing.h`:

```cpp
#pragma once

// Ease-Out-Cubic fuer UI-Animationen: startet schnell, laeuft weich aus.
// Eingaben ausserhalb [0, 1] werden geklemmt. Pure Funktion, nativ testbar.
inline float easeOutCubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    float inv = 1.0f - t;
    return 1.0f - inv * inv * inv;
}
```

- [ ] **Step 4: Test laufen lassen — muss bestehen**

Run: `pio test -e native -f test_easing`
Expected: `3 Tests 0 Failures 0 Ignored — OK`

- [ ] **Step 5: Alle nativen Tests laufen lassen (Regression)**

Run: `pio test -e native`
Expected: Alle Test-Suites (test_easing, test_ap_password, test_idle_dimmer, test_parsers, test_totp) PASSED.

- [ ] **Step 6: Commit**

```bash
git add lib/easing/easing.h test/test_easing/test_easing.cpp
git commit -m "feat: add ease-out-cubic easing helper with native tests"
```

---

### Task 2: Zeitbasierte Slide-Animation in `slideTo`

**Files:**
- Modify: `src/ui.cpp:77-95` (Funktion `slideTo`) und Include-Block `src/ui.cpp:1-6`

**Interfaces:**
- Consumes: `easeOutCubic(float)` aus `lib/easing/easing.h` (Task 1).
- Produces: nichts Neues — Signatur von `slideTo` bleibt unverändert.

- [ ] **Step 1: Include ergänzen**

In `src/ui.cpp` beim Include-Block am Dateianfang nach `#include "idle_dimmer.h"` ergänzen:

```cpp
#include "easing.h"
```

- [ ] **Step 2: `slideTo` zeitbasiert umbauen**

Die bestehende `for (int step = 1; step <= 6; step++)`-Schleife in `slideTo` durch eine zeitbasierte Schleife ersetzen. Komplette Funktion danach:

```cpp
void slideTo(const std::vector<Account>& accounts, int from, int to, int dir) {
    time_t now = time(nullptr);
    auto rf = totpGenerate(accounts[from].secret, (uint64_t)now,
                           accounts[from].period, accounts[from].digits);
    auto rt = totpGenerate(accounts[to].secret, (uint64_t)now,
                           accounts[to].period, accounts[to].digits);
    int secsF = totpSecondsRemaining((uint64_t)now, accounts[from].period);
    int secsT = totpSecondsRemaining((uint64_t)now, accounts[to].period);
    // Zeitbasiert statt fixer Schritte: framerate-unabhaengig, letzter Frame
    // landet exakt auf der Endposition (p wird auf 1 geklemmt).
    constexpr uint32_t SLIDE_MS = 300;
    uint32_t start = millis();
    for (bool last = false; !last;) {
        uint32_t elapsed = millis() - start;
        last = elapsed >= SLIDE_MS;
        float p = easeOutCubic((float)elapsed / SLIDE_MS);
        int off = dir * (int)(240.0f * p + 0.5f);
        canvas.fillSprite(TFT_BLACK);
        drawAccountScreen(accounts[from], rf.ok ? rf.code : "FEHLER", secsF,
                          from, (int)accounts.size(), off);
        drawAccountScreen(accounts[to], rt.ok ? rt.code : "FEHLER", secsT,
                          to, (int)accounts.size(), off - dir * 240);
        canvas.pushSprite(0, 0);
    }
    lastDrawn.clear();
}
```

- [ ] **Step 3: Firmware bauen (Compile-Check)**

Run: `pio run -e m5dial`
Expected: `SUCCESS` (keine Warnungen zu `easing.h`).

- [ ] **Step 4: Native Tests (Regression)**

Run: `pio test -e native`
Expected: Alle Suites PASSED (ui.cpp wird nativ nicht gebaut, reine Absicherung).

- [ ] **Step 5: Commit**

```bash
git add src/ui.cpp
git commit -m "feat: make account slide animation time-based with ease-out"
```

---

### Task 3: Menü-Redesign — Label/Wert zweifarbig + Pill

**Files:**
- Modify: `src/ui.cpp:199-244` (Funktion `menuTick`)

**Interfaces:**
- Consumes: bestehende Helfer `secsLabel(uint32_t)`, `encoderDelta()`, `grey()` sowie Statics `buzzerOn`, `dimSecs`, `offSecs`, `menuIndex`, `lastDrawn` (alle bereits in `ui.cpp`).
- Produces: nichts Neues — Signatur von `menuTick` bleibt unverändert, Klick-Logik (switch) bleibt identisch.

- [ ] **Step 1: `menuTick` umbauen**

Die komplette Funktion `menuTick` ersetzen (der `BtnA`-Block am Ende bleibt inhaltlich unverändert, nur der Zeichen-Teil ändert sich):

```cpp
UiAction menuTick() {
    constexpr int N = 6;
    int d = encoderDelta();
    if (d != 0) menuIndex = ((menuIndex + d) % N + N) % N;
    // Label und Wert getrennt (ohne Doppelpunkt — der klebt in FreeSansBold
    // am vorigen Buchstaben); Wert in Orange passend zum Gehaeuse.
    const char* labels[N] = {"Setup starten", "Buzzer", "Dimmen", "Aus",
                             "Info", "Zurueck"};
    std::string values[N] = {"", buzzerOn ? "an" : "aus", secsLabel(dimSecs),
                             secsLabel(offSecs), "", ""};
    std::string key = "m:" + std::to_string(menuIndex) + ":" + values[1] +
                      ":" + values[2] + ":" + values[3];
    if (key != lastDrawn) {
        lastDrawn = key;
        canvas.fillSprite(TFT_BLACK);
        canvas.setFont(&fonts::FreeSansBold12pt7b);
        canvas.setTextDatum(textdatum_t::middle_left);
        constexpr int GAP = 10;       // Luecke zwischen Label und Wert
        constexpr int PILL_PAD = 14;  // horizontales Pill-Padding je Seite
        constexpr int PILL_H = 26;
        for (int i = 0; i < N; i++) {
            // 6 Zeilen im runden Display: y 50..190, Zeilenabstand 28
            int y = 50 + i * 28;
            int wLabel = canvas.textWidth(labels[i]);
            int wValue = values[i].empty() ? 0 : canvas.textWidth(values[i].c_str());
            int wTotal = wValue ? wLabel + GAP + wValue : wLabel;
            int x = 120 - wTotal / 2;
            bool sel = i == menuIndex;
            if (sel)
                canvas.fillRoundRect(x - PILL_PAD, y - PILL_H / 2,
                                     wTotal + 2 * PILL_PAD, PILL_H, PILL_H / 2,
                                     canvas.color888(0x2a, 0x2a, 0x2a));
            canvas.setTextColor(sel ? TFT_WHITE : canvas.color888(0x77, 0x77, 0x77));
            canvas.drawString(labels[i], x, y);
            if (wValue) {
                canvas.setTextColor(sel ? canvas.color888(0xf3, 0x9c, 0x12)
                                        : canvas.color888(0x7a, 0x4e, 0x09));
                canvas.drawString(values[i].c_str(), x + wLabel + GAP, y);
            }
        }
        canvas.pushSprite(0, 0);
    }
    if (M5Dial.BtnA.wasPressed()) {
        lastDrawn.clear();
        switch (menuIndex) {
            case 0: mode = Mode::Setup; return UiAction::EnterSetup;
            case 1: buzzerOn = !buzzerOn; uiPrefs.putBool("buzzer", buzzerOn); break;
            case 2:
                dimSecs = nextPreset(DIM_PRESETS, std::size(DIM_PRESETS), dimSecs);
                uiPrefs.putUInt("dimSecs", dimSecs);
                dimmer.configure(dimSecs * 1000u, offSecs * 1000u);
                break;
            case 3:
                offSecs = nextPreset(OFF_PRESETS, std::size(OFF_PRESETS), offSecs);
                uiPrefs.putUInt("offSecs", offSecs);
                dimmer.configure(dimSecs * 1000u, offSecs * 1000u);
                break;
            case 4: mode = Mode::Info; break;
            case 5: mode = Mode::Carousel; break;
        }
    }
    return UiAction::None;
}
```

Hinweis zum Text-Datum: `menuTick` stellt jetzt `middle_left` ein. Das ist sicher, weil alle anderen Zeichenpfade (`drawMessage`, `drawAccountScreen`, `uiShowSetupScreen`) ihr Datum selbst vor dem Zeichnen setzen.

- [ ] **Step 2: Firmware bauen (Compile-Check)**

Run: `pio run -e m5dial`
Expected: `SUCCESS`.

- [ ] **Step 3: Commit**

```bash
git add src/ui.cpp
git commit -m "feat: two-tone menu items with pill highlight"
```

---

### Verifikation am Gerät (durch den Nutzer)

Rendering lässt sich nicht nativ testen. Nach dem Flashen (`pio run -e m5dial -t upload`) prüfen:

1. Menü: kein Doppelpunkt mehr, Werte in Orange, Auswahl mit dunkler Pill, alle 6 Zeilen im runden Display sichtbar (auch „Setup starten" oben und „Zurueck" unten — Pill darf nicht am Displayrand abgeschnitten wirken).
2. Werte-Durchschalten (Buzzer/Dimmen/Aus) aktualisiert die Anzeige sofort.
3. Account-Wechsel: Slide ist deutlich sichtbar (~300 ms), startet zügig, läuft weich aus; schnelles Drehen über mehrere Accounts fühlt sich nicht träge an.
