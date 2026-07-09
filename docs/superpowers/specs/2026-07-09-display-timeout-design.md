# 2fa-dial — Display-Timeout (Dimmen/Aus) — Design

Datum: 2026-07-09 · Status: vom Nutzer freigegeben

## Ziel

Das IPS-Display des M5Dial hat kein Einbrenn-Problem, aber die LED-
Hintergrundbeleuchtung altert bei Dauerbetrieb und ist der größte
Einzelverbraucher. Nach Inaktivität soll das Display deshalb erst dimmen,
später ganz ausgehen. Die Timeouts sind am Gerät einstellbar.

Ein Bewegungssensor ist nicht vorhanden (der M5Dial hat keine IMU und keinen
PIR) — Aufwecken erfolgt über Drehring, Klick oder Touch.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Einstellbarkeit | Geräte-Menü mit festen Presets, nicht im Setup-Portal |
| Defaults | Dimmen nach 30 s, Aus nach 30 min |
| Presets Dimmen | 15 s / 30 s / 1 min / 5 min / nie |
| Presets Aus | 5 min / 30 min / 1 h / nie |
| Aufwecken aus „Aus" | Erste Eingabe weckt nur, wird verschluckt |
| Eingaben bei „Gedimmt" | Wirken normal und stellen Helligkeit wieder her |
| Architektur | Pure State-Machine im eigenen Header, nativ testbar |
| Stromsparen | Nur Backlight/Panel, kein ESP32-Light-Sleep (USB-Betrieb) |

## Komponenten

### 1. `src/idle_dimmer.h` — pure State-Machine

Header-only, kein Arduino-Include, nativ testbar wie `totp.h`.

- Konfiguration: `dimAfterMs`, `offAfterMs` — Wert 0 bedeutet „nie".
- API: `onActivity(nowMs)` registriert Aktivität; `state(nowMs)` liefert
  `Bright | Dim | Off`.
- Rechnet ausschließlich mit Zeitdifferenzen in unsigned-Arithmetik, damit
  der `millis()`-Überlauf nach ~49 Tagen kein Fehlverhalten erzeugt.
- Sonderfall Aus-Zeit ≤ Dim-Zeit (z. B. Dimmen „nie", Aus 30 min): Display
  geht direkt von Bright auf Off — definiertes, erlaubtes Verhalten.

### 2. Integration in `ui.cpp`

- **Aktivitätsquellen:** Encoder-Drehung, BtnA-Klick, Touch. Touch ist bisher
  ungenutzt und dient ausschließlich als Wecker.
- **Übergänge:**
  - Bright→Dim: `setBrightness(~20)` (von 255).
  - Dim→Bright: zurück auf die beim Boot gemerkte Helligkeit.
  - →Off: Panel schlafen legen und **Rendering überspringen** (spart CPU).
  - Off→Bright: Panel wecken, `lastDrawn.clear()`, neu zeichnen.
- **Verschlucken beim Aufwachen aus Off:** Encoder-Baseline neu setzen, den
  weckenden BtnA-Klick ignorieren. Kein versehentlicher Account-Wechsel oder
  Menü-Einstieg durch Blindbedienung.
- **Buzzer:** Der Beep beim Codewechsel wird unterdrückt, solange das Display
  aus ist — sonst piept das Gerät nachts alle 30 s.
- **Setup-Modus:** Timeout ausgesetzt, der QR-Screen bleibt dauerhaft an.

### 3. Menü

Wächst von 4 auf 6 Einträge: `Dimmen: 30s` und `Aus: 30min`. Klick schaltet
zyklisch durch die Presets. Zeilenabstand wird fürs runde Display angepasst
(6 Zeilen müssen in den nutzbaren Bereich passen).

Persistenz über die bestehenden `uiPrefs` (Namespace `2fadial`), Keys
`dimSecs` / `offSecs` als Sekundenwerte, 0 = nie.

## Tests

Native Tests für `IdleDimmer`:

- Übergänge Bright→Dim→Off bei fortschreitender Zeit.
- Aktivität resettet den Timer (aus Dim und aus Off).
- „nie"-Werte: dim=0 (nie dimmen, aber ausgehen), off=0 (dimmen, nie aus),
  beide 0 (immer Bright).
- Aus ≤ Dim: direkter Übergang Bright→Off.
- Zeitdifferenzen über den `millis()`-Überlauf hinweg.

Die M5-Anbindung (Helligkeit, Panel-Sleep, Verschlucken) wird am Gerät
verifiziert.
