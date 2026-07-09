# Display-Timeout (Dimmen/Aus) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Display dimmt nach Inaktivität (Default 30 s) und geht später aus (Default 30 min); Timeouts per Geräte-Menü einstellbar, Aufwecken über Drehring/Klick/Touch.

**Architecture:** Pure State-Machine `IdleDimmer` (header-only, `lib/idle_dimmer/`) liefert aus Millisekunden-Zeitstempeln den Zielzustand `Bright | Dim | Off`. `ui.cpp` erkennt Aktivität, wendet Übergänge auf `M5Dial.Display` an (Helligkeit, Panel-Sleep), verschluckt die weckende Eingabe aus „Off" und überspringt das Rendering, solange das Display aus ist. Das Encoder-Menü wächst um zwei Preset-Einträge.

**Tech Stack:** PlatformIO (env `m5dial` = Arduino/ESP32-S3, env `native` = Host), M5Dial-Lib (M5Unified/M5GFX), Unity-Tests, Preferences (NVS).

**Spec:** `docs/superpowers/specs/2026-07-09-display-timeout-design.md`. Abweichung zur Spec: die State-Machine liegt in `lib/idle_dimmer/idle_dimmer.h` statt `src/idle_dimmer.h`, weil native Tests in diesem Projekt nur `lib/`-Code sehen (Konvention wie `lib/totp`).

## Global Constraints

- C++17 (`-std=gnu++17` auf dem Gerät, `-std=c++17` nativ).
- Device-Strings nur ASCII — GFX-Fonts sind 7-bit (deshalb existiert schon „Zurueck"). Neue Labels: `Dimmen:`, `Aus:`, `nie`, `15s`, `30s`, `1min`, `5min`, `30min`, `1h`.
- Kommentare im Code auf Deutsch (bestehender Stil).
- Commits: Angular-Style, kurz, KEIN Claude-Co-Author-Trailer, kein Ticket (Projekt hat keins).
- Native Tests: Unity, ein Ordner `test/test_<name>/test_<name>.cpp` mit eigener `main()`. Runner: `pio test -e native`.
- Device-Build-Check: `pio run -e m5dial` (es gibt keine On-Target-Tests; M5-Anbindung wird laut Spec am Gerät verifiziert).
- Defaults/Presets exakt laut Spec: Dimmen 30 s (Presets 15 s/30 s/1 min/5 min/nie), Aus 30 min (Presets 5 min/30 min/1 h/nie), 0 = nie.
- Prefs: bestehender Namespace `2fadial` (`uiPrefs`), neue Keys `dimSecs`/`offSecs` (Sekunden, UInt).

---

### Task 1: IdleDimmer-State-Machine (pure, nativ getestet)

**Files:**
- Create: `lib/idle_dimmer/idle_dimmer.h`
- Test: `test/test_idle_dimmer/test_idle_dimmer.cpp`

**Interfaces:**
- Consumes: nichts (nur `<cstdint>`).
- Produces: `enum class DimState { Bright, Dim, Off }` und `class IdleDimmer` mit
  `void configure(uint32_t dimAfterMs, uint32_t offAfterMs)` (0 = nie),
  `void onActivity(uint32_t nowMs)`,
  `DimState state(uint32_t nowMs) const`.
  Task 2 verlässt sich exakt auf diese Namen/Signaturen.

- [ ] **Step 1: Failing Test schreiben**

`test/test_idle_dimmer/test_idle_dimmer.cpp`:

```cpp
#include <unity.h>
#include "idle_dimmer.h"

void setUp() {}
void tearDown() {}

void test_bright_dim_off_progression() {
    IdleDimmer d;
    d.configure(30000, 1800000);  // 30 s dimmen, 30 min aus
    d.onActivity(1000);
    TEST_ASSERT(d.state(1000) == DimState::Bright);
    TEST_ASSERT(d.state(30999) == DimState::Bright);   // 29 999 ms idle
    TEST_ASSERT(d.state(31000) == DimState::Dim);      // exakt 30 s idle
    TEST_ASSERT(d.state(1800999) == DimState::Dim);    // 1 799 999 ms idle
    TEST_ASSERT(d.state(1801000) == DimState::Off);    // exakt 30 min idle
}

void test_activity_resets_timer() {
    IdleDimmer d;
    d.configure(30000, 60000);
    d.onActivity(0);
    TEST_ASSERT(d.state(40000) == DimState::Dim);
    d.onActivity(40000);                               // Reset aus Dim
    TEST_ASSERT(d.state(41000) == DimState::Bright);
    TEST_ASSERT(d.state(100000) == DimState::Off);
    d.onActivity(100000);                              // Reset aus Off
    TEST_ASSERT(d.state(100001) == DimState::Bright);
}

void test_nie_werte() {
    IdleDimmer d;
    d.configure(0, 60000);                             // nie dimmen, aus nach 60 s
    d.onActivity(0);
    TEST_ASSERT(d.state(59999) == DimState::Bright);
    TEST_ASSERT(d.state(60000) == DimState::Off);
    d.configure(30000, 0);                             // dimmen, nie aus
    d.onActivity(0);
    TEST_ASSERT(d.state(30000) == DimState::Dim);
    TEST_ASSERT(d.state(4000000000u) == DimState::Dim);
    d.configure(0, 0);                                 // beides nie -> immer Bright
    d.onActivity(0);
    TEST_ASSERT(d.state(4000000000u) == DimState::Bright);
}

void test_aus_kleinergleich_dim() {
    IdleDimmer d;
    d.configure(300000, 300000);                       // gleich: Off gewinnt
    d.onActivity(0);
    TEST_ASSERT(d.state(299999) == DimState::Bright);
    TEST_ASSERT(d.state(300000) == DimState::Off);
    d.configure(600000, 300000);                       // Aus < Dim: direkt Bright->Off
    d.onActivity(0);
    TEST_ASSERT(d.state(299999) == DimState::Bright);
    TEST_ASSERT(d.state(300000) == DimState::Off);
}

void test_millis_ueberlauf() {
    IdleDimmer d;
    d.configure(30000, 60000);
    d.onActivity(0xFFFFF000u);                         // 4096 ms vor dem Wrap
    TEST_ASSERT(d.state(1000) == DimState::Bright);    // idle = 5 096 ms ueber den Wrap
    TEST_ASSERT(d.state(30000) == DimState::Dim);      // idle = 34 096 ms
    TEST_ASSERT(d.state(60000) == DimState::Off);      // idle = 64 096 ms
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_bright_dim_off_progression);
    RUN_TEST(test_activity_resets_timer);
    RUN_TEST(test_nie_werte);
    RUN_TEST(test_aus_kleinergleich_dim);
    RUN_TEST(test_millis_ueberlauf);
    return UNITY_END();
}
```

- [ ] **Step 2: Test laufen lassen, Fehlschlag bestätigen**

Run: `pio test -e native -f test_idle_dimmer`
Expected: FAIL/Build-Error mit `idle_dimmer.h: No such file or directory`.

- [ ] **Step 3: Implementierung schreiben**

`lib/idle_dimmer/idle_dimmer.h`:

```cpp
#pragma once
#include <cstdint>

enum class DimState { Bright, Dim, Off };

// Inaktivitaets-State-Machine fuers Display-Backlight. Rechnet nur mit
// unsigned Zeitdifferenzen, damit der millis()-Ueberlauf nach ~49 Tagen
// keine Fehlzustaende erzeugt. Timeout 0 bedeutet "nie".
class IdleDimmer {
public:
    void configure(uint32_t dimAfterMs, uint32_t offAfterMs) {
        dimMs = dimAfterMs;
        offMs = offAfterMs;
    }
    void onActivity(uint32_t nowMs) { lastActivity = nowMs; }
    DimState state(uint32_t nowMs) const {
        uint32_t idle = nowMs - lastActivity;  // wrap-sicher (unsigned)
        if (offMs != 0 && idle >= offMs) return DimState::Off;
        if (dimMs != 0 && idle >= dimMs) return DimState::Dim;
        return DimState::Bright;
    }

private:
    uint32_t dimMs = 30000;
    uint32_t offMs = 1800000;
    uint32_t lastActivity = 0;
};
```

- [ ] **Step 4: Test laufen lassen, Erfolg bestätigen**

Run: `pio test -e native -f test_idle_dimmer`
Expected: `5 Tests 0 Failures` / PASSED.

Danach die komplette Suite: `pio test -e native`
Expected: alle Testordner (test_totp, test_parsers, test_ap_password, test_idle_dimmer) PASSED.

- [ ] **Step 5: Commit**

```bash
git add lib/idle_dimmer/idle_dimmer.h test/test_idle_dimmer/test_idle_dimmer.cpp
git commit -m "feat: add idle dimmer state machine with native tests"
```

---

### Task 2: Integration in ui.cpp (Dimmen, Panel-Sleep, Aufwecken)

**Files:**
- Modify: `src/ui.cpp`

**Interfaces:**
- Consumes: `IdleDimmer`, `DimState` aus `idle_dimmer.h` (Task 1); `M5Dial.Display.setBrightness/getBrightness/sleep/wakeup`, `M5Dial.Touch.getCount()`, `M5Dial.Encoder.read()`, `M5Dial.BtnA.wasPressed()`, `millis()`.
- Produces: Modulinterne Variablen `dimSecs`, `offSecs` (uint32_t, Sekunden) und `dimmer` (IdleDimmer), die Task 3 im Menü liest bzw. rekonfiguriert. Keine Änderung an `ui.h` oder `main.cpp`.

Hinweis M5Unified: `BtnA.wasPressed()` ist ein Snapshot pro `M5Dial.update()`-Zyklus — Mehrfachabfrage innerhalb eines `loop()`-Durchlaufs liefert denselben Wert. Die Aktivitätsabfrage in `uiTick` „verbraucht" den Klick also nicht.

- [ ] **Step 1: Include und Zustandsvariablen ergänzen**

In `src/ui.cpp` nach `#include "totp.h"`:

```cpp
#include "idle_dimmer.h"
```

Im anonymen Namespace, nach `Preferences uiPrefs;`:

```cpp
IdleDimmer dimmer;
DimState shownDim = DimState::Bright;  // aktuell angewendeter Anzeigezustand
uint8_t normalBrightness = 127;        // beim Boot gemerkte Helligkeit
long lastEncoderRaw = 0;               // Roh-Zaehlerstand fuer Aktivitaetserkennung
uint32_t dimSecs = 30;                 // 0 = nie
uint32_t offSecs = 1800;               // 0 = nie
constexpr uint8_t DIM_BRIGHTNESS = 20;
```

- [ ] **Step 2: Übergangsfunktion `applyDimState` einfügen**

Im anonymen Namespace, direkt vor `carouselTick` (nach `encoderDelta`):

```cpp
// Wendet einen Zustandswechsel auf das Display an. Aus "Off" heraus muss neu
// gezeichnet und der Buzzer-Zaehler entschaerft werden (sonst piept es sofort
// beim Aufwachen, weil der Codewechsel waehrend "Off" nicht mitgezaehlt wurde).
void applyDimState(DimState target) {
    if (target == shownDim) return;
    switch (target) {
        case DimState::Bright:
            if (shownDim == DimState::Off) {
                M5Dial.Display.wakeup();
                lastDrawn.clear();
                lastBuzzIdx = -1;
            }
            M5Dial.Display.setBrightness(normalBrightness);
            break;
        case DimState::Dim:
            if (shownDim == DimState::Off) {
                M5Dial.Display.wakeup();
                lastDrawn.clear();
                lastBuzzIdx = -1;
            }
            M5Dial.Display.setBrightness(DIM_BRIGHTNESS);
            break;
        case DimState::Off:
            M5Dial.Display.sleep();
            break;
    }
    shownDim = target;
}
```

- [ ] **Step 3: `uiInit` erweitern**

`uiInit()` komplett ersetzen durch:

```cpp
void uiInit() {
    canvas.setColorDepth(16);
    canvas.createSprite(240, 240);
    uiPrefs.begin("2fadial", false);
    buzzerOn = uiPrefs.getBool("buzzer", true);
    dimSecs = uiPrefs.getUInt("dimSecs", 30);
    offSecs = uiPrefs.getUInt("offSecs", 1800);
    dimmer.configure(dimSecs * 1000u, offSecs * 1000u);
    normalBrightness = M5Dial.Display.getBrightness();
    if (normalBrightness == 0) normalBrightness = 127;  // Sicherheitsnetz
    lastEncoderRaw = M5Dial.Encoder.read();
    lastEncoder = lastEncoderRaw;
    dimmer.onActivity(millis());
}
```

- [ ] **Step 4: `uiTick` erweitern**

`uiTick()` komplett ersetzen durch:

```cpp
UiAction uiTick(const std::vector<Account>& accounts, bool timeValid) {
    uint32_t now = millis();
    if (mode == Mode::Setup) dimmer.onActivity(now);  // QR-Screen bleibt an

    long encRaw = M5Dial.Encoder.read();
    bool activity = encRaw != lastEncoderRaw || M5Dial.BtnA.wasPressed() ||
                    M5Dial.Touch.getCount() > 0;
    lastEncoderRaw = encRaw;

    bool wasOff = shownDim == DimState::Off;
    if (activity) dimmer.onActivity(now);
    applyDimState(dimmer.state(now));

    if (shownDim == DimState::Off) return UiAction::None;  // dunkel: nichts tun
    if (wasOff && activity) {
        lastEncoder = encRaw;      // weckende Drehung verschlucken
        return UiAction::None;     // weckenden Klick verschlucken
    }

    switch (mode) {
        case Mode::Carousel: return carouselTick(accounts, timeValid);
        case Mode::Menu:     return menuTick();
        case Mode::Info:     return infoTick(accounts, timeValid);
        case Mode::Setup:    return setupTick();
    }
    return UiAction::None;
}
```

Damit ist automatisch erfüllt: kein Rendering und kein Buzzer-Beep bei „Off"
(carouselTick läuft nicht), Eingaben im Dim-Zustand wirken normal (kein
Verschlucken, nur Helligkeit zurück), Setup-Modus dimmt nie.

- [ ] **Step 5: Device-Build prüfen**

Run: `pio run -e m5dial`
Expected: `SUCCESS` (keine Warnungen zu idle_dimmer).

Run: `pio test -e native`
Expected: alle Tests weiterhin PASSED (ui.cpp wird nativ nicht gebaut, reine Regression-Absicherung).

- [ ] **Step 6: Commit**

```bash
git add src/ui.cpp
git commit -m "feat: dim and sleep display after inactivity"
```

---

### Task 3: Menü-Presets für die Timeouts

**Files:**
- Modify: `src/ui.cpp` (nur `menuTick` und neue Helfer)

**Interfaces:**
- Consumes: `dimSecs`, `offSecs`, `dimmer`, `uiPrefs` aus Task 2.
- Produces: nichts Neues nach außen; Menü hat danach 6 Einträge.

- [ ] **Step 1: Preset-Tabellen und Helfer einfügen**

Im anonymen Namespace, direkt vor `menuTick` (Include `<iterator>` ist nicht nötig, `std::size` kommt via `<vector>`/`<string>` mit; falls der Build meckert, `#include <iterator>` ergänzen):

```cpp
constexpr uint32_t DIM_PRESETS[] = {15, 30, 60, 300, 0};    // Sekunden, 0 = nie
constexpr uint32_t OFF_PRESETS[] = {300, 1800, 3600, 0};

uint32_t nextPreset(const uint32_t* presets, size_t n, uint32_t current) {
    for (size_t i = 0; i < n; i++)
        if (presets[i] == current) return presets[(i + 1) % n];
    return presets[0];  // unbekannter Wert (z. B. alte Prefs) -> erster Preset
}

std::string secsLabel(uint32_t s) {
    if (s == 0) return "nie";
    char buf[12];
    if (s < 60) snprintf(buf, sizeof(buf), "%us", (unsigned)s);
    else if (s < 3600) snprintf(buf, sizeof(buf), "%umin", (unsigned)(s / 60));
    else snprintf(buf, sizeof(buf), "%uh", (unsigned)(s / 3600));
    return buf;
}
```

- [ ] **Step 2: `menuTick` auf 6 Einträge umbauen**

`menuTick()` komplett ersetzen durch:

```cpp
UiAction menuTick() {
    constexpr int N = 6;
    int d = encoderDelta();
    if (d != 0) menuIndex = ((menuIndex + d) % N + N) % N;
    char buzzerItem[20];
    snprintf(buzzerItem, sizeof(buzzerItem), "Buzzer: %s", buzzerOn ? "an" : "aus");
    std::string dimItem = "Dimmen: " + secsLabel(dimSecs);
    std::string offItem = "Aus: " + secsLabel(offSecs);
    const char* items[N] = {"Setup starten", buzzerItem, dimItem.c_str(),
                            offItem.c_str(), "Info", "Zurueck"};
    std::string key = std::string("m:") + std::to_string(menuIndex) + ":" +
                      buzzerItem + ":" + dimItem + ":" + offItem;
    if (key != lastDrawn) {
        lastDrawn = key;
        canvas.fillSprite(TFT_BLACK);
        canvas.setTextDatum(textdatum_t::middle_center);
        canvas.setFont(&fonts::FreeSansBold12pt7b);
        for (int i = 0; i < N; i++) {
            canvas.setTextColor(i == menuIndex ? TFT_WHITE
                                               : canvas.color888(0x77, 0x77, 0x77));
            // 6 Zeilen im runden Display: y 50..190, Zeilenabstand 28
            canvas.drawString(items[i], 120, 50 + i * 28);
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

- [ ] **Step 3: Device-Build prüfen**

Run: `pio run -e m5dial`
Expected: `SUCCESS`.

Run: `pio test -e native`
Expected: alle Tests PASSED.

- [ ] **Step 4: Commit**

```bash
git add src/ui.cpp
git commit -m "feat: make display timeouts adjustable via menu"
```

---

## Verifikation am Gerät (manuell, nach dem Flashen)

Laut Spec wird die M5-Anbindung am Gerät verifiziert:

1. 30 s nicht anfassen → Display dimmt; drehen → hell, Account wechselt (Eingabe wirkt).
2. Timeout „Aus" testweise auf 5 min stellen, warten → Display aus; drehen → nur an, KEIN Account-Wechsel; klicken → nur an, KEIN Menü.
3. Touch weckt aus „Aus" (prüft, dass der Touch-Controller im Panel-Sleep aktiv bleibt).
4. Bei „Aus" piept nichts beim Codewechsel; direkt nach dem Aufwachen kein Nachhol-Beep.
5. Menü: 6 Einträge lesbar im runden Display, Presets zyklisch, Werte überleben einen Reboot.
6. Setup-Modus: QR-Screen bleibt dauerhaft an (> 30 min prüfen ist unnötig, > Dim-Zeit reicht).
