# Keypad-Dock mit 9 Shortcut-Tasten — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 9 mechanische Tasten (MCP23017 an Grove Port A) springen per Kurzdruck zu belegten Accounts; Langdruck belegt die Taste mit dem angezeigten Account; dazu eine eigene, vom Fertiger bestueckte Platine mit Hot-Swap-Sockeln und ein 3D-druckbares Gehaeuse, das Dial und Keypad zu einem Block macht.

**Architecture:** Pure, nativ testbare Logik in neuer Lib `lib/keypad/` (Entprellung, Press-Tracker, Tastenbelegung). Ein duenner Hardware-Treiber `src/keypad_hw.{h,cpp}` liest den MCP23017 ueber `M5.Ex_I2C` (M5Unified hat Port A fuer M5Dial bereits auf SDA G13/SCL G15 konfiguriert). `src/ui.cpp` pollt, verarbeitet Ereignisse, zeichnet Raster/Meldungen und speichert Belegungen in `Preferences`. Gehaeuse als build123d-Modell unter `hardware/keypad-dock/`.

**Tech Stack:** PlatformIO (env `m5dial` = ESP32-S3/Arduino + M5Dial/M5Unified, env `native` = Host-Tests mit Unity), `sha1`/`base32Decode` aus `lib/totp`, build123d via text-to-cad-Plugin.

**Spec:** `docs/superpowers/specs/2026-12-07-keypad-dock-design.md`

## Global Constraints

- C++17, keine neuen `lib_deps` (MCP23017 per direktem Registerzugriff, keine Lib). Einzige Ausnahme: die LED-Bibliothek in Task 5b, nur in `env:m5dial`.
- Code-Kommentare ASCII-only, keine Umlaute, keine em-dashes; UI-Texte ebenfalls ASCII (`ae/oe/ue`), wie bestehende UI.
- Commit-Stil: Angular (`feat:` …), kurz, imperativ, kein Ticket, KEIN Claude-Co-Author-Trailer.
- Tests per Shell: `PLATFORMIO_SETTING_ENABLE_TELEMETRY=No pio test -e native` aus `/Users/jerchen/coding/2fa-dial` (falls `pio` fehlt: `~/.platformio/penv/bin/pio`). Firmware-Build: `pio run -e m5dial`.
- Branch: `feature/keypad-dock` (existiert, Spec ist committet).
- Zeitkonstanten (Spec): Entprellung 20 ms, HoldStart ab 300 ms, Assign ab 1000 ms, Keypad-Probe alle 2000 ms.
- Tastennummern 1–9 wie Telefon (oben links = 1); Bit `i` der Maske = Taste `i+1`; GPA0–GPA6 = Tasten 1–7, GPB0–GPB1 = Tasten 8–9 (GPA7/GPB7 sind beim MCP23017 nur Ausgang und bleiben frei).
- MCP23017-Adresse `0x20`, I²C-Takt 400 kHz.
- `Account`-Felder: `std::string issuer, label, secret; uint32_t period = 30; uint32_t digits = 6;` und ab Task 5a `uint8_t color = 0;` (0 = keine Icon-Farbe, 1…12 = Farbton).
- Farbpalette (Browser und Firmware gleich): Index 0 = Weiss, 1…12 = Farbton (Index − 1) × 30° (1 = Rot, 5 = Gruen, 9 = Blau).
- Ohne Keypad muss sich die Firmware exakt wie heute verhalten.

## Review Focus

1. Kurzer Tipp (~50 ms) waehrend der 300-ms-Slide-Animation muss als Tap ankommen — Test `test_short_tap_sampled_every_30ms` (Task 1) plus Sampling in der Slide-Schleife (Task 5).
2. Re-Import mit geaenderter Reihenfolge/umbenanntem Account: Taste zeigt weiter auf denselben Account, nie auf einen anderen — Tests in Task 3.
3. Keypad waehrend des Haltens abgezogen: keine Belegung — `test_reset_during_hold_no_assign` (Task 2).
4. Zwei Tasten gleichzeitig: nur die zuerst gedrueckte zaehlt, bis alle los sind — `test_second_key_ignored_until_all_released` (Task 2).
5. `millis()`-Ueberlauf waehrend Halten/Entprellen — `test_hold_across_millis_wrap` (Task 2), `test_debounce_across_wrap` (Task 1).
6. Icon ohne Farbe (grau, schwarz-weiss, transparent) oder Export ohne Icons: der Import laeuft wie bisher, der Account bekommt die Farbe aus dem Namen — `grey icon gives no colour` (Task 5a, Node), `test_effective_color` (Task 5b). Ein spaeterer Import ohne `color` loescht eine Icon-Farbe nicht — `test_merge_keeps_color_when_incoming_has_none` (Task 5a).

---

### Task 1: `KeyDebouncer` (TDD)

**Files:**
- Create: `lib/keypad/key_debouncer.h` (header-only, wie `idle_dimmer.h`)
- Test: `test/test_key_debouncer/test_key_debouncer.cpp`

**Interfaces:**
- Produces: `class KeyDebouncer { public: static constexpr uint32_t kDebounceMs = 20; uint16_t update(uint16_t raw, uint32_t nowMs); uint16_t stable() const; };`
  Semantik: Die stabile Maske uebernimmt `raw` erst, wenn `raw` seit >= 20 ms unveraendert ist (unsigned Differenz, wrap-sicher). `update` gibt `stable()` zurueck. Startzustand: stabil 0.

- [ ] **Step 1: Tests schreiben**
  - `test_press_needs_20ms_stability`: `update(0x1,0)`→0; `update(0x1,19)`→0; `update(0x1,20)`→0x1.
  - `test_bounce_restarts_window`: `update(1,0)`, `update(0,5)`, `update(1,10)`, `update(1,29)`→0, `update(1,30)`→1.
  - `test_release_also_debounced`: nach stabil 1: `update(0,100)`→1, `update(0,120)`→0.
  - `test_short_tap_sampled_every_30ms`: Taste 50 ms gedrueckt (t=0..49), Abtastung t=0,30,60,90 → bei t=30 stabil 1, bei t=90 stabil 0.
  - `test_debounce_across_wrap`: `update(1,0xFFFFFFF0)`, `update(1,0x4)` (20 ms spaeter) → 1.
- [ ] **Step 2:** `pio test -e native -f test_key_debouncer` → FAIL (Header fehlt).
- [ ] **Step 3:** `lib/keypad/key_debouncer.h` implementieren (Felder: `lastRaw`, `lastChangeMs`, `stableMask`).
- [ ] **Step 4:** `pio test -e native -f test_key_debouncer` → PASS.
- [ ] **Step 5:** Commit `feat: add keypad debouncer`.

### Task 2: `PressTracker` (TDD)

**Files:**
- Create: `lib/keypad/press_tracker.h`, `lib/keypad/press_tracker.cpp`
- Test: `test/test_press_tracker/test_press_tracker.cpp`

**Interfaces:**
- Consumes: stabile Maske aus `KeyDebouncer::update`.
- Produces:
  ```cpp
  enum class KeyEventType { None, Tap, HoldStart, Assign };
  struct KeyEvent { KeyEventType type = KeyEventType::None; int key = 0; };  // key 1..9
  class PressTracker {
  public:
      static constexpr uint32_t kHoldStartMs = 300;
      static constexpr uint32_t kAssignMs = 1000;
      KeyEvent update(uint16_t stableMask, uint32_t nowMs);  // max. 1 Ereignis pro Aufruf
      void reset();                                // alles vergessen (Keypad weg)
      int activeKey() const;                       // 0 = keine
      uint32_t heldMs(uint32_t nowMs) const;       // 0 wenn keine aktive Taste
  };
  ```
  Regeln: Keine aktive Taste und Maske != 0 und nicht gesperrt → aktive Taste = niedrigstes gesetztes Bit, Startzeit = now. Bei aktiver Taste: `HoldStart` einmalig ab `heldMs >= 300`, `Assign` einmalig ab `>= 1000` (wenn beide in einem Aufruf faellig: `HoldStart` jetzt, `Assign` beim naechsten Aufruf). Loslassen der aktiven Taste: `Tap`, wenn noch kein `Assign` kam, sonst `None`; danach gesperrt, bis Maske == 0. Andere Bits waehrend aktiver Taste werden ignoriert. Nur Bits 0–8 zaehlen.

- [ ] **Step 1: Tests schreiben**
  - `test_tap_on_release`: Maske 0x1 bei t=0, 0 bei t=100 → `Tap`, key 1.
  - `test_holdstart_then_tap_if_released_before_1s`: 0x10 ab t=0; t=300 → `HoldStart` key 5; t=600 losgelassen → `Tap` key 5.
  - `test_assign_once_and_no_tap_after`: 0x100 ab t=0; t=300 `HoldStart`; t=1000 `Assign` key 9; t=1500 → `None`; Release t=2000 → `None`.
  - `test_second_key_ignored_until_all_released`: 0x1 t=0; 0x3 t=50; 0x2 t=100 → `Tap` key 1; t=150 Maske 0x2 → `None` (gesperrt); t=200 Maske 0 → `None`; t=250 Maske 0x2 → neue aktive Taste 2.
  - `test_simultaneous_press_lowest_wins`: Maske 0x6 bei t=0, 0 bei t=80 → `Tap` key 2.
  - `test_reset_during_hold_no_assign`: 0x1 t=0; t=500 `reset()`; t=1200 Maske 0x1 → kein `Assign` (neue Taste startet bei 1200; `Assign` erst bei 2200).
  - `test_hold_across_millis_wrap`: Druck bei 0xFFFFFF00, `HoldStart` bei 0xFFFFFF00+300 (gewrappt), `Assign` bei +1000.
  - `test_bits_above_8_ignored`: Maske 0xFE00 → keine aktive Taste.
  - `test_heldMs_and_activeKey`: aktive Taste 3 seit t=100 → `heldMs(400)==300`, `activeKey()==3`.
- [ ] **Step 2:** `pio test -e native -f test_press_tracker` → FAIL.
- [ ] **Step 3:** Implementieren in `press_tracker.{h,cpp}`.
- [ ] **Step 4:** `pio test -e native -f test_press_tracker` → PASS.
- [ ] **Step 5:** Commit `feat: add keypad press tracker`.

### Task 3: `KeyBinding` — Belegung, Aufloesung, Serialisierung, Rasterlabel (TDD)

**Files:**
- Create: `lib/keypad/key_binding.h`, `lib/keypad/key_binding.cpp`
- Test: `test/test_key_binding/test_key_binding.cpp`

**Interfaces:**
- Consumes: `Account` (`lib/accounts/account.h`), `sha1`, `base32Decode` (`lib/totp`).
- Produces:
  ```cpp
  struct KeyBinding {
      std::string secretHash;  // hex, erste 8 Bytes SHA1 der dekodierten Secret-Bytes; "" wenn nicht dekodierbar
      std::string issuer;
      std::string label;
      bool empty() const;      // alle drei leer
  };
  KeyBinding makeBinding(const Account& a);
  int resolveBinding(const KeyBinding& b, const std::vector<Account>& accounts);  // Index oder -1
  std::string serializeBinding(const KeyBinding& b);        // Felder mit '\x1f' getrennt
  bool parseBinding(const std::string& s, KeyBinding& out); // false bei falscher Feldzahl
  std::string gridLabel(const Account& a);                  // max. 4 Zeichen fuer das 3x3-Raster
  ```
  Aufloesung: (1) erster Account mit gleichem, nicht-leerem `secretHash`; (2) sonst erster mit exakt gleichem Issuer UND Label, aber nicht wenn beide leer; (3) sonst -1. Leere Belegung → -1.
  `gridLabel`: Issuer, sonst Label, sonst `"?"`; die ersten 4 Bytes (ASCII-Annahme wie restliche UI).

- [ ] **Step 1: Tests schreiben**
  - `test_make_binding_hash_is_16_hex`: Secret `"JBSWY3DPEHPK3PXP"` → `secretHash.size()==16`, nur `[0-9a-f]`; gleiches Secret in Kleinbuchstaben/mit `=` → gleicher Hash.
  - `test_resolve_after_reorder`: Belegung von Account B; Liste [C, A, B] → Index 2.
  - `test_resolve_after_rename_via_secret`: Account umbenannt (Issuer neu), Secret gleich → gefunden.
  - `test_resolve_after_rekey_via_name`: neues Secret, Issuer+Label gleich → gefunden.
  - `test_deleted_account_is_free`: Account entfernt → -1.
  - `test_empty_names_never_name_match`: Belegung mit leerem Issuer/Label und Secret X; Liste nur mit leerem Issuer/Label und Secret Y → -1.
  - `test_secret_match_wins_over_name_match`: Liste [Name-Treffer, Secret-Treffer] → Index des Secret-Treffers.
  - `test_serialize_roundtrip`: Issuer `"Bank & Co"`, Label `"me@x.de"` → `parseBinding(serializeBinding(b))` identisch; `parseBinding("kaputt")` → false.
  - `test_grid_label`: Issuer `"GitHub"` → `"GitH"`; Issuer leer, Label `"ab"` → `"ab"`; beides leer → `"?"`.
- [ ] **Step 2:** `pio test -e native -f test_key_binding` → FAIL.
- [ ] **Step 3:** Implementieren in `key_binding.{h,cpp}`.
- [ ] **Step 4:** `pio test -e native` (alle Suiten) → PASS.
- [ ] **Step 5:** Commit `feat: add keypad key bindings`.

### Task 4: MCP23017-Treiber

**Files:**
- Create: `src/keypad_hw.h`, `src/keypad_hw.cpp`

**Interfaces:**
- Produces:
  ```cpp
  bool keypadHwBegin();               // Ex_I2C starten, 0x20 proben, Register konfigurieren; false wenn kein ACK
  bool keypadHwRead(uint16_t& mask);  // gedrueckte Tasten, Bit i = Taste i+1 (Bits 0..8); false bei NACK
  ```
  Umsetzung: `M5.Ex_I2C.begin()` (einmalig; M5Unified kennt die M5Dial-Port-A-Pins), dann per `writeRegister8(0x20, reg, val, 400000)`: IODIRA `0x00`=0x7F, IODIRB `0x01`=0x7F, IPOLA `0x02`=0x7F, IPOLB `0x03`=0x7F, GPPUA `0x0C`=0x7F, GPPUB `0x0D`=0x7F (Bit 7 bleibt Ausgang: GPA7/GPB7 koennen nicht lesen). Lesen: `readRegister(0x20, 0x12, buf, 2, 400000)` (GPIOA, GPIOB per Auto-Increment), `mask = (buf[0] & 0x7F) | ((buf[1] & 0x03) << 7)`.
  Vorher pruefen, dass `M5.Ex_I2C` nach `M5Dial.begin(cfg, true, false)` nicht schon von einem externen RTC/IMU belegt ist (Spec); falls doch, im Commit-Text vermerken und denselben Bus mitnutzen.

- [ ] **Step 1:** Treiber schreiben.
- [ ] **Step 2:** `pio run -e m5dial` → `SUCCESS`.
- [ ] **Step 3:** Commit `feat: add mcp23017 keypad driver`.

### Task 5: UI-Integration

**Files:**
- Modify: `src/ui.cpp` (`slideTo` Zeile ~78–108, `carouselTick` ~151–192, `uiInit` ~296–309, `uiTick` ~311 ff.)

**Interfaces:**
- Consumes: `KeyDebouncer`, `PressTracker`, `KeyEvent`, `KeyBinding`-Funktionen (Tasks 1–3), `keypadHwBegin`/`keypadHwRead` (Task 4).

Neue Zustaende im anonymen Namespace: `bool keypadPresent`, `uint32_t lastProbeMs`, `KeyDebouncer keyDeb`, `PressTracker keyTracker`, `KeyBinding bindings[9]`, `std::vector<KeyEvent> pendingKeys` (Puffer zwischen Abtastung und Verarbeitung), `int overlayKey` (0 = kein Raster), `std::string toastL1, toastL2`, `uint32_t toastUntilMs`.

- [ ] **Step 1: Abtasten.** `void keypadSample(uint32_t now)`: ohne Keypad alle 2000 ms `keypadHwBegin()` probieren; mit Keypad `keypadHwRead` → bei false: `keypadPresent=false`, `keyTracker.reset()`, `overlayKey=0`; sonst `keyTracker.update(keyDeb.update(mask, now), now)` und Ereignisse != None in `pendingKeys` anhaengen. Aufruf am Anfang von `uiTick` und in jeder Iteration der `slideTo`-Schleife (neben `M5Dial.Encoder.read()`).
- [ ] **Step 2: Wecken.** In `uiTick` zaehlt `keyDeb.stable() != 0` als `activity`. Keypad-Ereignisse werden **nicht** vom Wake-Grace verschluckt (sie werden vor dem `wasOff`-Return-Pfad bzw. unabhaengig davon verarbeitet), d. h. Druck bei Display aus weckt und der Tap springt.
- [ ] **Step 3: Verarbeiten** (`pendingKeys` leeren; nur wenn `mode == Mode::Carousel && timeValid && !accounts.empty()`, sonst verwerfen; `overlayKey=0`):
  - `Tap(n)`: `overlayKey=0`; `idx = resolveBinding(bindings[n-1], accounts)`; `idx >= 0` → `accountIndex = idx; lastDrawn.clear();` (direkt, ohne `slideTo`); sonst Toast `"Taste n frei"` / `"lang druecken zum Belegen"` fuer 1500 ms.
  - `HoldStart(n)`: `overlayKey = n`.
  - `Assign(n)`: `bindings[n-1] = makeBinding(accounts[accountIndex])`; `uiPrefs.putString("keyN", serializeBinding(...))`; Doppelpiep `Speaker.tone(3000, 40)`, `delay(100)`, `Speaker.tone(3000, 40)` (unabhaengig von `buzzerOn`); `overlayKey = 0`; Toast `"Taste n"` / Issuer (leer → Label) fuer 1500 ms.
- [ ] **Step 4: Zeichnen in `carouselTick`** (vor dem normalen Account-Screen): Toast aktiv → `drawMessage(toastL1, toastL2)` und return. `overlayKey != 0` → Raster zeichnen und return: 3×3 Zellen, Zellraster 56 px, zentriert um (120,120); je Zelle `gridLabel` des aufgeloesten Accounts oder `"-"`; gehaltene Zelle mit Pill-Hintergrund `0x2a2a2a` und Text orange `0xf39c12`, andere grau; Fortschrittsbogen am Rand wie in `drawAccountScreen` (`fillArc(120,120,119,112, 270, 270 + sweep)`), `sweep = 360 * (heldMs-300) / 700`, begrenzt auf 0..360. `lastDrawn`-Key so waehlen, dass sich der Bogen sichtbar bewegt (z. B. Sweep auf 10°-Schritte runden).
- [ ] **Step 5: Laden.** In `uiInit`: `bindings[i]` per `parseBinding(uiPrefs.getString("keyN", ""), ...)` (Fehler → leer), `keypadPresent = keypadHwBegin()`.
- [ ] **Step 6:** `pio run -e m5dial` → `SUCCESS`; `pio test -e native` → PASS.
- [ ] **Step 7: Am Geraet pruefen (Nutzer, mit der gelieferten Platine; bis dahin bleibt dieser Schritt offen):** ohne Keypad identisches Verhalten; Hot-Plug innerhalb ~2 s erkannt; Kurzdruck springt; leere Taste zeigt Toast; Halten zeigt Raster + Bogen, Loslassen vor 1 s springt; Halten ≥ 1 s belegt mit Doppelpiep; Belegung ueberlebt Reboot; Tipp waehrend Slide-Animation kommt an; Druck bei Display aus weckt und springt; in Menue/Info/Setup passiert nichts; Abziehen waehrend Halten belegt nichts.
- [ ] **Step 8:** Commit `feat: jump to accounts via keypad shortcuts`.

### Task 5a: Account-Farbe aus dem Aegis-Icon

**Files:**
- Modify: `lib/accounts/account.h`, `lib/accounts/otpauth_parser.cpp`, `lib/accounts/account_merge.cpp`, `src/account_store.cpp`, `web/aegis-decrypt.js`, `web/README.md`
- Generated: `src/portal_html.h` (`node web/build-portal.mjs`, nie von Hand)
- Test: `test/test_parsers/test_parsers.cpp`, `test/test_account_merge/test_account_merge.cpp`, `web/test/aegis-decrypt.test.js`

**Interfaces:**
- Produces (C++): `Account::color` (`uint8_t`, Vorgabe 0). `parseOtpauthUri` liest den Parameter `color`: ganze Zahl 1…12 → uebernommen, alles andere → 0. `accounts.json` bekommt je Account `"color"` (fehlt beim Laden → 0). `mergeAccounts`: Hat der Import-Eintrag `color == 0`, zaehlt die Farbe beim Vergleich nicht und der Bestandseintrag behaelt seine Farbe (auch wenn andere Felder ersetzt werden); hat er `color != 0` und weicht sie ab, gilt der Eintrag als `updated`.
- Produces (JS, `web/aegis-decrypt.js`, alle auch per `module.exports`):
  ```js
  paletteIndexFromPixels(rgba)          // Uint8ClampedArray/Array, RGBA je Pixel -> 0..12
  async iconColorIndex(entry)           // nur Browser: Icon -> 32x32-Canvas -> paletteIndexFromPixels; 0 ohne document, ohne Icon oder bei Ladefehler (nie werfen)
  buildOtpauthUris(entries, colors)     // colors optional: Array gleicher Laenge wie entries, 1..12 haengt &color=N an
  ```
  `decryptAegisVault` ermittelt die Farben aller Eintraege (`iconColorIndex`) und reicht sie an `buildOtpauthUris` weiter; Rueckgabe bleibt ein Array von URIs.
  Regel fuer `paletteIndexFromPixels` (Spec): Pixel mit Alpha < 128 zaehlen nicht. Von den uebrigen zaehlen als farbig die mit Saettigung ≥ 0,25 und Helligkeit ≥ 0,2 (HSV); jedes farbige Pixel geht mit Gewicht Saettigung × Helligkeit in den Farbton `Math.round(H / 30) % 12`. Ergebnis `1 + staerkster Farbton`; 0, wenn weniger als 5 % der deckenden Pixel farbig sind oder es keine deckenden gibt.
  Icon laden: `data:` + `icon_mime` (fehlt → `image/jpeg`) + `;base64,` + `icon`; das Bild verlaesst den Browser nicht, zum Dial geht nur die Zahl.

- [ ] **Step 1: Node-Tests schreiben** (`web/test/aegis-decrypt.test.js`; Hilfsfunktion, die ein RGBA-Array aus `[r,g,b,a,anzahl]`-Bloecken baut): `pure red gives 1`; `pure green gives 5`; `pure blue gives 9`; `orange 255,128,0 gives 2`; `grey icon gives no colour` (128,128,128 → 0, ebenso reines Schwarz und reines Weiss); `transparent pixels are ignored` (1000 × Rot mit Alpha 0 + 100 × Blau deckend → 9); `majority hue wins` (70 % Blau, 30 % Rot → 9); `white logo on coloured ground` (60 % Weiss, 40 % Rot → 1); `few coloured pixels give no colour` (97 % Grau, 3 % Rot → 0); `empty input gives 0`; `uri carries colour` (`buildOtpauthUris([e], [7])` enthaelt `color=7`; mit `[0]` oder ohne zweites Argument kein `color=`); `iconColorIndex without document resolves 0`.
- [ ] **Step 2:** `node --test web/test/*.test.js` → FAIL (Funktionen fehlen).
- [ ] **Step 3:** In `web/aegis-decrypt.js` implementieren; `node --test web/test/*.test.js` → PASS (auch die zwei bestehenden Tests).
- [ ] **Step 4: Native Tests schreiben.** `test_parsers.cpp`: `test_color_param` (`&color=5` → 5; `color=12` → 12; `color=13`, `color=0`, `color=abc`, `color=-1` und fehlend → 0). `test_account_merge.cpp`: `test_merge_keeps_color_when_incoming_has_none` (Bestand Farbe 4, Import gleicher Account Farbe 0 → `unchanged` 1, Farbe bleibt 4; dazu Import mit geaendertem Label und Farbe 0 → `updated` 1, Farbe bleibt 4); `test_merge_updates_color` (Bestand 4, Import 7 → `updated` 1, Farbe 7); `test_new_account_carries_color` (neuer Account mit Farbe 3 → angehaengt mit 3).
- [ ] **Step 5:** `pio test -e native -f test_parsers -f test_account_merge` → FAIL.
- [ ] **Step 6:** `account.h`, `otpauth_parser.cpp`, `account_merge.cpp`, `account_store.cpp` anpassen; `pio test -e native` (alle Suiten) → PASS.
- [ ] **Step 7:** `node web/build-portal.mjs` ausfuehren; `web/README.md` um einen Satz zur Farbermittlung ergaenzen; `pio run -e m5dial` → `SUCCESS`.
- [ ] **Step 8: Im Browser pruefen (Nutzer, mit echtem Aegis-Export; bis dahin offen):** Import eines Exports mit Icons setzt Farben, ein Export ohne Icons importiert wie bisher.
- [ ] **Step 9:** Commit `feat: take account colour from aegis icon`.

### Task 5b: Tasten-LEDs

Spec-Abschnitt „LEDs und Tastenfarbe" ist vom Nutzer bestaetigt (2026-12-09): Farbe aus dem Aegis-Icon (Task 5a), sonst aus dem Namen, per Farbring ueberschreibbar.

**Files:**
- Create: `lib/keypad/key_leds.h`, `lib/keypad/key_leds.cpp` (pure), `test/test_key_leds/test_key_leds.cpp`, `src/keypad_leds.h`, `src/keypad_leds.cpp` (Treiber)
- Modify: `src/ui.cpp`, `platformio.ini` (nur `env:m5dial`: LED-Bibliothek)

**Interfaces:**
- Consumes: `KeyBinding bindings[9]`, `resolveBinding` (Task 3), `overlayKey`, `keypadPresent`, Display-Zustand (Task 5), `Account::color` (Task 5a).
- Produces:
  ```cpp
  struct Rgb { uint8_t r, g, b; };
  enum class LedState : uint8_t { Off, Dim, Bright, Pulse };
  constexpr uint8_t kLedChain[9] = {1, 2, 3, 6, 5, 4, 7, 8, 9};   // LED-Index -> Taste
  constexpr uint8_t kColorCount = 13;                              // 0 = Weiss, 1..12 = Farbtoene in 30°-Schritten
  Rgb paletteColor(uint8_t index);                                 // index >= kColorCount -> Weiss
  Rgb ledColor(LedState s, Rgb base, uint32_t nowMs);              // Off 0 %, Dim 25 %, Bright 100 %, Pulse Dreieck 20..100 %, Periode 600 ms
  void limitCurrent(Rgb byKey[9], uint16_t maxMilliamp);           // 12 mA je voll ausgesteuertem Kanal; skaliert alle gleichmaessig
  void toChain(const Rgb byKey[9], Rgb chain[9]);                  // chain[i] = byKey[kLedChain[i] - 1]
  constexpr uint8_t kColorAuto = 255;                              // Tasteneinstellung: Farbe des Accounts
  uint8_t colorFromName(const std::string& issuer, const std::string& label);  // 1..12: 1 + FNV-1a-32(Issuer in Kleinbuchstaben; leer -> Label) % 12; beide leer -> 1
  uint8_t effectiveColor(uint8_t keySetting, const Account& a);    // keySetting 0..12 -> keySetting; sonst a.color 1..12 -> a.color; sonst colorFromName
  // Treiber (src/keypad_leds.*):
  void keypadLedsBegin();                    // 9 SK6812, GRB, 800 kHz, Daten an GPIO 1 (Port B aussen)
  void keypadLedsShow(const Rgb byKey[9]);   // limitCurrent(…, 120), toChain, senden
  ```

- [ ] **Step 1: Tests schreiben** (`test_key_leds.cpp`): `test_palette_white_and_wrap` (`paletteColor(0)` und `paletteColor(13)` = {255,255,255}; `paletteColor(1)` = {255,0,0}; `paletteColor(5)` = {0,255,0}; `paletteColor(9)` = {0,0,255}); `test_state_levels` (Off → {0,0,0}; Dim von {200,100,0} → {50,25,0}; Bright unveraendert); `test_pulse_range_and_period` (Minimum 20 %, Maximum 100 %, Wert bei t und t+600 gleich, auch ueber den `millis()`-Ueberlauf bei 0xFFFFFF00); `test_limit_scales_only_when_needed` (9× {255,255,255} bei 120 mA → Summe der Kanalstroeme <= 120 mA und alle Tasten gleich; 1× {255,0,0} bleibt unveraendert); `test_chain_order` (`byKey[5]` (Taste 6) landet in `chain[3]`); `test_color_from_name` (Ergebnis immer 1…12; `"GitHub"` und `"github"` gleich; Issuer leer → Label entscheidet; beide leer → 1; mindestens zwei von `"GitHub"`, `"Google"`, `"Amazon"`, `"PayPal"` unterscheiden sich); `test_effective_color` (Einstellung 0 → 0; Einstellung 7 bei Account-Farbe 3 → 7; `kColorAuto` bei Account-Farbe 3 → 3; `kColorAuto` bei Account-Farbe 0 → `colorFromName`; Einstellung 13 wie Auto).
- [ ] **Step 2:** `pio test -e native -f test_key_leds` → FAIL (Symbole fehlen).
- [ ] **Step 3:** Implementieren in `key_leds.{h,cpp}`; `pio test -e native` → PASS.
- [ ] **Step 4: Treiber.** LED-Bibliothek fuer ESP32-S3/Arduino waehlen (Adafruit NeoPixel `NEO_GRB + NEO_KHZ800`; aktuelle API vorher per Context7 pruefen) und in `platformio.ini` eintragen. Leuchtet beim Geraetetest nichts, GPIO 2 probieren (eine Konstante).
- [ ] **Step 5: UI.** Zustand je Taste: frei → Off; belegt → Dim; aufgeloester Account == `accountIndex` → Bright; `overlayKey == n` → Pulse; Menue/Info/Setup, kein Keypad oder Display aus → alles Off; Display gedimmt → alle Werte halbiert. Einstellung je Taste `uint8_t keyColor[9]` aus `uiPrefs` (`kcol1`…`kcol9`, Vorgabe `kColorAuto`); Farbe = `paletteColor(effectiveColor(keyColor[n-1], aufgeloester Account))`. `keypadLedsShow` nur bei Aenderung und waehrend Pulse (alle 30 ms).
- [ ] **Step 6: Farbring.** Nach `Assign(n)`: Modus „Farbe waehlen" fuer Taste n: Drehen laeuft umlaufend durch 14 Positionen (Auto, Weiss, 12 Farbtoene) und aendert `keyColor[n-1]` (`kColorAuto`, 0, 1…12); Start bei der bisherigen Einstellung, bei Belegung mit einem anderen Account als zuvor bei Auto; LED zeigt die wirksame Farbe hell, Display zeigt Ring mit Farbfeld, „Taste n" und bei Auto den Zusatz „auto"; Klick oder 5 s ohne Eingabe speichert (`uiPrefs.putUChar`) und kehrt zurueck. Der Encoder muss in dieser Schleife gelesen werden (Projekt-Notiz: zaehlt nur waehrend `Encoder.read()`).
- [ ] **Step 7:** `pio run -e m5dial` → `SUCCESS`; `pio test -e native` → PASS.
- [ ] **Step 8: Am Geraet pruefen (Nutzer, gelieferte Platine):** richtige Taste leuchtet (Reihenfolge), Farben stimmen (Rot/Gruen nicht vertauscht), Farbring speichert ueber Reboot, „Auto" folgt der Account-Farbe (Icon bzw. Name), LEDs folgen dem Display-Timeout, ohne Port-B-Kabel bleiben die LEDs dunkel.
- [ ] **Step 9:** Commit `feat: light keypad keys in per-key colours`.

### Task 6: Platine (KiCad)

**Files:**
- Create: `hardware/keypad-pcb/` (KiCad-Projekt `keypad_pcb.kicad_pro/.kicad_sch/.kicad_pcb`, ggf. Generator-Skript), Fertigungsdaten `hardware/keypad-pcb/production/`

Voraussetzung: Nutzer hat KiCad installiert (`brew install --cask kicad`); `kicad-cli` liegt dann unter `/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli`.

- [x] **Step 1:** Bauteile aus der Lagerbibliothek des Fertigers (JLCPCB) waehlen und Bestand pruefen: MCP23017 (SOIC-28 o. ae.), 3,3-V-LDO XC6206P332MR (SOT-23), 2× 1 µF Keramik, 100 nF, 2× 4,7 kΩ, Hot-Swap-Sockel CPG151101S11, Grove-Buchse HY2.0-4P. Nicht bestueckbare Teile handloetbar auslegen und in der Spec-Tabelle als Nachruestteil fuehren. — 2026-12-09: alle Teile lagernd und bestueckbar; Sockel auf CPG151101S11-16 (C41430893) gewechselt.
- [x] **Step 2:** Schaltung und Layout laut Spec-Abschnitt „Platine": 9 MX-Positionen im Raster 19,05 mm, A0–A2 und alle Tasten-Gegenkontakte an GND, RESET an 3,3 V, GPA0–GPA6 = Tasten 1–7, GPB0–GPB1 = Tasten 8–9, Grove-Pinfolge laut Dial-Schaltplan (Position: GND, 5V, SDA G13, SCL G15; Port B: GND, 5V, G2, G1), 9 LEDs SK6812MINI-E mit Pegelwandler an zweiter Grove-Buchse (Spec „LEDs"), Testpunkte 5 V/3,3 V/GND/SDA/SCL, 4 Bohrungen M3, Abgleich aller Footprints mit der JLCPCB-Bibliothek (`gen_production.py`). Leiterbahnen >= 0,25 mm, Versorgung >= 0,5 mm, GND-Flaeche.
- [x] **Step 3:** `kicad-cli pcb drc` → 0 Fehler, 0 unverbundene Netze; `kicad-cli sch erc` → 0 Fehler.
- [x] **Step 4:** Ansichten exportieren (`kicad-cli pcb export svg` bzw. `render`) und dem Nutzer zeigen; Nutzer prueft im KiCad-Viewer. Aenderungen einarbeiten. — Geprueft in der Platzierungsvorschau von JLCPCB (2026-12-09), keine Aenderungen.
- [x] **Step 5:** Fertigungsdaten exportieren: Gerber + Bohrdaten, BOM und Bestueckungsdatei (CPL/Pick-and-Place) im Format des Fertigers; Platinenmasse und Bohrpositionen als Parameter fuer Task 7 festhalten; Preis aus dem Konfigurator in die Spec-Tabelle eintragen. Bestellung loest der Nutzer aus. — Bestellt am 2026-12-09 bei JLCPCB, siehe Spec „Beschaffung".
- [x] **Step 6:** Commit `feat: add keypad pcb design`.

### Task 7: Gehaeuse (build123d)

Ausgelagert nach `~/coding/cad-playground` (Entscheidung Nutzer 2026-12-09). Design: `docs/superpowers/specs/2026-12-09-m5dial-keypad-dock-design.md` dort; der Umsetzungsplan entsteht dort nach Freigabe des Designs. In diesem Repo bleibt nur:

- [x] **Step 1:** Platine mit Bauteilen als STEP exportieren (`kicad-cli pcb export step hardware/keypad-pcb/keypad_pcb.kicad_pcb`) und dem Gehaeusemodell als Phantomkoerper bereitstellen. — Umgesetzt als Abgleich: Umriss und Bohrungen aus dem STEP-Export gegen die Parameter des Gehaeuses geprueft (Abweichung 0,00); die Bauteile sind dort parametrische Phantomkoerper, in der Gesamtpruefung gegen die Footprints der `.kicad_pcb` verglichen.
- [x] **Step 2:** Ergebnis der Passpruefung (`check_fit.py` im Gehaeuseprojekt) hier in der Spec vermerken; erst danach bestellt der Nutzer die Platine. — 2026-12-09: Rev. 2 passt unveraendert, Bestellung in 1,6 mm Dicke (Spec, Abschnitt „Gehaeuse").

### Task 8: Doku

**Files:**
- Modify: `README.md` (Features, Usage, Hardware, Roadmap/Projektstruktur)

- [ ] **Step 1:** README ergaenzen: Abschnitt „Keypad dock (optional)" mit Stueckliste, Platine (Grove 5 V → 3,3-V-LDO → MCP23017 VDD; SDA G13, SCL G15; GPA0–6 = Tasten 1–7, GPB0–1 = Tasten 8–9, je gegen GND; Adresse 0x20), Bedienung (Kurzdruck/Halten/Belegen), Tastenfarben (aus dem Aegis-Icon, sonst aus dem Namen, per Farbring aenderbar), Verweis auf `hardware/keypad-dock/`; `lib/keypad` in Projektstruktur.
- [ ] **Step 2:** Commit `docs: document keypad dock in readme`.
