#include "ui.h"
#include <M5Dial.h>
#include <Preferences.h>
#include <ctime>
#include "totp.h"
#include "idle_dimmer.h"
#include "easing.h"
#include "key_debouncer.h"
#include "press_tracker.h"
#include "key_binding.h"
#include "keypad_hw.h"

namespace {

M5Canvas canvas(&M5Dial.Display);
enum class Mode { Carousel, Menu, Info, Setup };
Mode mode = Mode::Carousel;
int accountIndex = 0;
int menuIndex = 0;
std::string lastDrawn;   // Schluessel des zuletzt gezeichneten Zustands
bool buzzerOn = true;
uint64_t lastCounter = 0;
int lastBuzzIdx = -1;
Preferences uiPrefs;
IdleDimmer dimmer;
DimState shownDim = DimState::Bright;  // aktuell angewendeter Anzeigezustand
uint8_t normalBrightness = 127;        // beim Boot gemerkte Helligkeit
long lastEncoderRaw = 0;               // Roh-Zaehlerstand fuer Aktivitaetserkennung
uint32_t dimSecs = 30;                 // 0 = nie
uint32_t offSecs = 1800;               // 0 = nie
constexpr uint8_t DIM_BRIGHTNESS = 20;
bool wakeGrace = false;      // Weckgeste laeuft noch: Eingaben verschlucken
uint32_t wakeAtMs = 0;
constexpr uint32_t WAKE_GRACE_MS = 400;

// --- Keypad -----------------------------------------------------------
constexpr uint32_t KEYPAD_PROBE_MS = 2000;   // Suchintervall ohne Keypad
constexpr uint32_t TOAST_MS = 1500;
bool keypadPresent = false;
uint32_t lastProbeMs = 0;
KeyDebouncer keyDeb;
PressTracker keyTracker;
KeyBinding bindings[9];
std::vector<KeyEvent> pendingKeys;   // Puffer zwischen Abtastung und Verarbeitung
int overlayKey = 0;                  // 0 = kein Raster
int gridIdx[9];                      // aufgeloeste Accounts, beim Oeffnen des Rasters gefuellt
bool toastActive = false;
std::string toastL1, toastL2;
uint32_t toastUntilMs = 0;

uint32_t grey() { return canvas.color888(0x9a, 0x9a, 0x9a); }

void drawMessage(const char* line1, const char* line2) {
    std::string key = std::string("msg:") + line1 + "|" + line2;
    if (key == lastDrawn) return;
    lastDrawn = key;
    canvas.fillSprite(TFT_BLACK);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString(line1, 120, 105);
    canvas.setFont(&fonts::FreeSans9pt7b);
    canvas.setTextColor(grey());
    canvas.drawString(line2, 120, 140);
    canvas.pushSprite(0, 0);
}

// Raster 3x3 mit Kuerzeln der belegten Accounts und Fortschrittsbogen zum
// Belegen (ab 300 ms Halten sichtbar, voll bei 1 s).
void drawKeyGrid(const std::vector<Account>& accounts, uint32_t heldMs) {
    int sweep = heldMs <= PressTracker::kHoldStartMs ? 0
        : (int)(360L * (long)(heldMs - PressTracker::kHoldStartMs) /
                (long)(PressTracker::kAssignMs - PressTracker::kHoldStartMs));
    if (sweep > 360) sweep = 360;
    sweep = sweep / 10 * 10;  // 10-Grad-Schritte: sichtbare Bewegung, wenig Neuzeichnen
    char key[24];
    snprintf(key, sizeof(key), "g:%d:%d", overlayKey, sweep);
    if (lastDrawn == key) return;
    lastDrawn = key;
    canvas.fillSprite(TFT_BLACK);
    uint32_t orange = canvas.color888(0xf3, 0x9c, 0x12);
    if (sweep >= 360) canvas.fillArc(120, 120, 119, 112, 0, 360, orange);
    else if (sweep > 0) canvas.fillArc(120, 120, 119, 112, 270, (270 + sweep) % 360, orange);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setFont(&fonts::FreeSans9pt7b);
    constexpr int PITCH = 56;
    for (int k = 1; k <= 9; k++) {
        int cx = 120 + ((k - 1) % 3 - 1) * PITCH;
        int cy = 120 + ((k - 1) / 3 - 1) * PITCH;
        int idx = gridIdx[k - 1];
        std::string txt = idx >= 0 && idx < (int)accounts.size()
                              ? gridLabel(accounts[idx]) : "-";
        bool held = k == overlayKey;
        if (held)
            canvas.fillRoundRect(cx - 26, cy - 14, 52, 28, 14,
                                 canvas.color888(0x2a, 0x2a, 0x2a));
        canvas.setTextColor(held ? orange : grey());
        canvas.drawString(txt.c_str(), cx, cy);
    }
    canvas.pushSprite(0, 0);
}

// Zeichnet einen Account-Screen; xOff verschiebt horizontal (Slide-Animation).
// Fuellt NICHT den Hintergrund -- das macht der Aufrufer.
void drawAccountScreen(const Account& a, const std::string& code, int secondsLeft,
                       int index, int total, int xOff) {
    int cx = 120 + xOff;
    int sweep = (int)(360L * secondsLeft / (int)a.period);
    uint32_t col = secondsLeft > 10 ? canvas.color888(0x2e, 0xcc, 0x71)
                 : secondsLeft > 5  ? canvas.color888(0xf3, 0x9c, 0x12)
                                    : canvas.color888(0xe7, 0x4c, 0x3c);
    if (sweep >= 360) canvas.fillArc(cx, 120, 119, 112, 0, 360, col);
    else if (sweep > 0) canvas.fillArc(cx, 120, 119, 112, 270, (270 + sweep) % 360, col);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString(a.issuer.empty() ? "(ohne Issuer)" : a.issuer.c_str(), cx, 62);
    canvas.setFont(&fonts::FreeSans9pt7b);
    canvas.setTextColor(grey());
    canvas.drawString(a.label.substr(0, 22).c_str(), cx, 90);
    std::string pretty = code.size() == 6 ? code.substr(0, 3) + " " + code.substr(3) : code;
    canvas.setFont(&fonts::FreeMonoBold18pt7b);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString(pretty.c_str(), cx, 132);
    canvas.setFont(&fonts::FreeSans9pt7b);
    canvas.setTextColor(grey());
    char posStr[16];
    snprintf(posStr, sizeof(posStr), "%d / %d", index + 1, total);
    canvas.drawString(posStr, cx, 180);
}

void showToast(const std::string& l1, const std::string& l2, uint32_t now) {
    toastL1 = l1;
    toastL2 = l2;
    toastUntilMs = now + TOAST_MS;
    toastActive = true;
}

// Liest das Keypad und legt Ereignisse in pendingKeys ab. Ohne Keypad wird
// alle KEYPAD_PROBE_MS nach einem gesucht (keypadHwBegin konfiguriert den
// Expander neu, ein wieder eingestecktes Keypad ist also gleich nutzbar).
void keypadSample(uint32_t now) {
    if (!keypadPresent) {
        if (now - lastProbeMs < KEYPAD_PROBE_MS) return;
        lastProbeMs = now;
        keypadPresent = keypadHwBegin();
        if (keypadPresent) { keyDeb = KeyDebouncer(); keyTracker.reset(); }
        return;
    }
    uint16_t mask = 0;
    if (!keypadHwRead(mask)) {
        keypadPresent = false;
        lastProbeMs = now;
        keyDeb = KeyDebouncer();   // sonst bliebe eine gedrueckte Taste "aktiv"
        keyTracker.reset();
        pendingKeys.clear();
        overlayKey = 0;
        return;
    }
    KeyEvent ev = keyTracker.update(keyDeb.update(mask, now), now);
    if (ev.type != KeyEventType::None) pendingKeys.push_back(ev);
}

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
        keypadSample(millis());  // Abtastintervall = nur die Push-Dauer
        canvas.pushSprite(0, 0);
        // Encoder waehrend der Animation abtasten: die Lib zaehlt nur beim
        // read() (Pins 40/41 bekommen keinen Interrupt, Polling-Fallback).
        // Ohne Abtastung geht eine Rastung im Slide-Fenster komplett
        // verloren -- ein voller Quadratur-Zyklus sieht danach identisch aus.
        M5Dial.Encoder.read();
        keypadSample(millis());  // Tipp im Slide-Fenster nicht verlieren
    }
    lastDrawn.clear();
}

long lastEncoder = 0;
constexpr int ENCODER_STEP = 4;  // Zaehlschritte pro Rastung (am Geraet gemessen:
                                 // 4 Flanken pro Klack)

int encoderDelta() {
    long pos = M5Dial.Encoder.read();
    int d = 0;
    while (pos - lastEncoder >= ENCODER_STEP) { d++; lastEncoder += ENCODER_STEP; }
    while (pos - lastEncoder <= -ENCODER_STEP) { d--; lastEncoder -= ENCODER_STEP; }
    return d;
}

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

void openKeyGrid(int key, const std::vector<Account>& accounts) {
    for (int i = 0; i < 9; i++)
        gridIdx[i] = bindings[i].empty() ? -1 : resolveBinding(bindings[i], accounts);
    overlayKey = key;
    toastActive = false;  // Raster hat Vorrang vor einer laufenden Meldung
    lastDrawn.clear();
}

void assignKey(int key, const std::vector<Account>& accounts, uint32_t now) {
    const Account& a = accounts[accountIndex];
    bindings[key - 1] = makeBinding(a);
    uiPrefs.putString(("key" + std::to_string(key)).c_str(),
                      serializeBinding(bindings[key - 1]).c_str());
    // Bestaetigung unabhaengig von buzzerOn
    M5Dial.Speaker.tone(3000, 40);
    delay(100);
    M5Dial.Speaker.tone(3000, 40);
    overlayKey = 0;
    showToast("Taste " + std::to_string(key),
              a.issuer.empty() ? a.label : a.issuer, now);
    lastDrawn.clear();
}

// Verarbeitet gepufferte Keypad-Ereignisse. Nur im Karussell mit gueltiger Uhr
// und Accounts; sonst werden sie verworfen und ein offenes Raster geschlossen.
void keypadProcess(const std::vector<Account>& accounts, bool timeValid, uint32_t now) {
    if (mode != Mode::Carousel || !timeValid || accounts.empty()) {
        if (overlayKey != 0) lastDrawn.clear();
        overlayKey = 0;
        toastActive = false;
        pendingKeys.clear();
        return;
    }
    if (accountIndex >= (int)accounts.size()) accountIndex = 0;
    std::vector<KeyEvent> events;
    events.swap(pendingKeys);
    for (const KeyEvent& ev : events) {
        switch (ev.type) {
            case KeyEventType::Tap: {
                overlayKey = 0;
                int idx = bindings[ev.key - 1].empty()
                              ? -1 : resolveBinding(bindings[ev.key - 1], accounts);
                if (idx >= 0) {
                    accountIndex = idx;   // direkt, ohne Slide
                    toastActive = false;
                } else {
                    showToast("Taste " + std::to_string(ev.key) + " frei",
                              "lang druecken zum Belegen", now);
                }
                lastDrawn.clear();
                break;
            }
            case KeyEventType::HoldStart:
                openKeyGrid(ev.key, accounts);
                break;
            case KeyEventType::Assign:
                assignKey(ev.key, accounts, now);
                break;
            case KeyEventType::None:
                break;
        }
    }
}

UiAction carouselTick(const std::vector<Account>& accounts, bool timeValid) {
    if (M5Dial.BtnA.wasPressed()) {
        mode = Mode::Menu; menuIndex = 0; lastDrawn.clear();
        overlayKey = 0; toastActive = false;
        return UiAction::None;
    }
    if (!timeValid) {
        drawMessage("Uhr nicht gestellt", "Setup: WLAN einrichten");
        return UiAction::None;
    }
    if (accounts.empty()) {
        drawMessage("Keine Accounts", "Klick fuer Setup");
        return UiAction::None;
    }
    int d = encoderDelta();
    if (overlayKey != 0) d = 0;  // Drehen waehrend Halten: Account soll stabil bleiben
    if (d != 0) {
        toastActive = false;
        int n = (int)accounts.size();
        int next = ((accountIndex + d) % n + n) % n;
        if (next != accountIndex) slideTo(accounts, accountIndex, next, d > 0 ? -1 : 1);
        accountIndex = next;
    }
    if (accountIndex >= (int)accounts.size()) accountIndex = 0;
    const Account& a = accounts[accountIndex];
    time_t now = time(nullptr);
    auto r = totpGenerate(a.secret, (uint64_t)now, a.period, a.digits);
    std::string code = r.ok ? r.code : "FEHLER";
    int secs = totpSecondsRemaining((uint64_t)now, a.period);
    uint64_t counter = (uint64_t)now / a.period;
    if (lastBuzzIdx == accountIndex && counter != lastCounter && buzzerOn) {
        M5Dial.Speaker.tone(3000, 30);
    }
    lastCounter = counter;
    lastBuzzIdx = accountIndex;
    uint32_t nowMs = millis();
    if (toastActive && (int32_t)(nowMs - toastUntilMs) >= 0) {
        toastActive = false;
        lastDrawn.clear();
    }
    if (toastActive) {
        drawMessage(toastL1.c_str(), toastL2.c_str());
        return UiAction::None;
    }
    if (overlayKey != 0) {
        drawKeyGrid(accounts, keyTracker.heldMs(nowMs));
        return UiAction::None;
    }
    char key[80];
    snprintf(key, sizeof(key), "c:%d:%s:%d", accountIndex, code.c_str(), secs);
    if (lastDrawn != key) {
        lastDrawn = key;
        canvas.fillSprite(TFT_BLACK);
        drawAccountScreen(a, code, secs, accountIndex, (int)accounts.size(), 0);
        canvas.pushSprite(0, 0);
    }
    return UiAction::None;
}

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

UiAction menuTick() {
    constexpr int N = 6;
    int d = encoderDelta();
    if (d != 0) menuIndex = ((menuIndex + d) % N + N) % N;
    // Label und Wert getrennt (ohne Doppelpunkt -- der klebt in FreeSansBold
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

UiAction infoTick(const std::vector<Account>& accounts, bool valid) {
    char l2[48];
    snprintf(l2, sizeof(l2), "%d Accounts, Zeit %s", (int)accounts.size(),
             valid ? "ok" : "fehlt");
    drawMessage("2fa-dial v0.1", l2);
    if (M5Dial.BtnA.wasPressed()) { mode = Mode::Carousel; lastDrawn.clear(); }
    return UiAction::None;
}

UiAction setupTick() {
    if (M5Dial.BtnA.wasPressed()) {
        mode = Mode::Carousel;
        lastDrawn.clear();
        return UiAction::LeaveSetup;
    }
    return UiAction::None;
}

}  // namespace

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
    for (int i = 0; i < 9; i++) {
        KeyBinding b;
        if (parseBinding(uiPrefs.getString(("key" + std::to_string(i + 1)).c_str(), "").c_str(), b))
            bindings[i] = b;
        else
            bindings[i] = KeyBinding();
    }
    lastProbeMs = millis();
    keypadPresent = keypadHwBegin();
    dimmer.onActivity(millis());
}

UiAction uiTick(const std::vector<Account>& accounts, bool timeValid) {
    uint32_t now = millis();
    if (mode == Mode::Setup) dimmer.onActivity(now);  // QR-Screen bleibt an

    keypadSample(now);
    long encRaw = M5Dial.Encoder.read();
    bool inputActivity = encRaw != lastEncoderRaw || M5Dial.BtnA.wasPressed() ||
                         M5Dial.Touch.getCount() > 0;
    bool keyActivity = keyDeb.stable() != 0 || !pendingKeys.empty();
    bool activity = inputActivity || keyActivity;
    lastEncoderRaw = encRaw;

    bool wasOff = shownDim == DimState::Off;
    if (activity) dimmer.onActivity(now);
    applyDimState(dimmer.state(now));

    if (shownDim == DimState::Off) return UiAction::None;  // dunkel: nichts tun
    // Tastenereignisse nie vom Wake-Grace verschlucken: Druck weckt UND springt.
    keypadProcess(accounts, timeValid, now);
    if (wasOff && inputActivity) {
        lastEncoder = encRaw;      // weckende Drehung verschlucken
        wakeGrace = true;          // Rest der Weckgeste ebenfalls verschlucken
        wakeAtMs = now;
        return UiAction::None;     // weckenden Klick verschlucken
    }
    if (wakeGrace) {
        if (now - wakeAtMs < WAKE_GRACE_MS) {
            lastEncoder = encRaw;
            return UiAction::None;
        }
        wakeGrace = false;
    }

    switch (mode) {
        case Mode::Carousel: return carouselTick(accounts, timeValid);
        case Mode::Menu:     return menuTick();
        case Mode::Info:     return infoTick(accounts, timeValid);
        case Mode::Setup:    return setupTick();
    }
    return UiAction::None;
}

void uiShowSetupScreen(const char* ssid, const char* pass, const char* ip) {
    canvas.fillSprite(TFT_BLACK);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setFont(&fonts::FreeSans9pt7b);
    canvas.setTextColor(TFT_WHITE);
    canvas.drawString("WLAN scannen", 120, 14);
    // WLAN-QR zum Verbinden (Handy-Kamera scannt WPA-QRs nativ). SSID und
    // Passwort enthalten keine Sonderzeichen (feste SSID + Zufallsalphabet ohne
    // \ ; , : "), daher ist kein WIFI-Format-Escaping noetig.
    std::string wifi = std::string("WIFI:T:WPA;S:") + ssid + ";P:" + pass + ";;";
    // w=124 -> 4 px/Modul mit nur 1 Modul (4 px) Ruhezone: schmaler weisser Rand,
    // dadurch mehr Platz fuer Text. Version waehlt qrcode() selbst (auto,
    // ECC-Level L) -> Version 3, 29x29; QR-Block 124 px, zentriert (Ecken ~114 < 120).
    canvas.qrcode(wifi.c_str(), 58, 26, 124, 1, false);
    // Fallback fuer Geraete ohne WLAN-QR-Scan: SSID + Passwort im Klartext.
    canvas.drawString((std::string(ssid) + " / " + pass).c_str(), 120, 166);
    canvas.setTextColor(grey());
    canvas.drawString((std::string("http://") + ip).c_str(), 120, 188);
    canvas.drawString("Klick zum Beenden", 120, 210);
    canvas.pushSprite(0, 0);
    lastDrawn = "setup";
}
