# 2fa-dial

TOTP-Authenticator (2FA-Hardware-Token) auf dem M5Stack Dial: Codes auf dem
runden Display anzeigen, Account-Auswahl über den Drehring.

**Status: Planung** — das Design entsteht gerade per Brainstorming, die Spec
landet unter `docs/superpowers/specs/`.

## Hardware

M5Stack Dial (K132):

- ESP32-S3 (StampS3), WLAN
- 1,28" rundes Touch-Display, 240×240 (GC9A01)
- Drehring mit Rasterung (Rotary Encoder) + Button
- RTC BM8563, Buzzer, RFID-Reader (WS1850S)
- USB-C, 2× Grove-Port

## Bisherige Entscheidungen

| Thema | Entscheidung |
|---|---|
| Zielbild | Lernprojekt, ausbaufähig zum Alltagsgerät (Security-Härtung als spätere Ausbaustufe) |
| Dev-Stack | PlatformIO + Arduino-Framework + M5Unified/M5GFX (LVGL noch offen) |
| Zeitquelle | WLAN + NTP beim Start, RTC BM8563 hält die Zeit dazwischen |
| Provisioning | Web-UI über WLAN-Access-Point; Import von Aegis-Export-Dateien (JSON) |
| Secrets-Migration | Wechsel von Authy zu Aegis; bei jedem Dienst 2FA neu einrichten und den Secret in Aegis eintragen (Authy hat keinen Export) |

Hintergrund zur Migration: TOTP-Seeds dürfen auf beliebig vielen Geräten
liegen (gleicher Seed + gleiche Zeit = gleicher Code). Aegis kann exportieren,
Authy nicht — daher der Wechsel.

## Offene Punkte

- [ ] UI-Konzept: Ring-Karussell vs. Liste vs. Watchface-Stil
- [ ] LVGL ja/nein
- [ ] Security-Ausbaustufen (verschlüsselter Secret-Speicher, PIN/RFID-Entsperrung)
- [ ] Verhalten ohne WLAN / bei RTC-Drift

## Verweise

- Ideen-Ursprung: Obsidian-Notiz „ESP32 mit Drehscheibe" im Second Brain
