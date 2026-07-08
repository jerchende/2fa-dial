# 2fa-dial — Design

Datum: 2026-07-08 · Status: vom Nutzer freigegeben

## Ziel

Ein TOTP-Authenticator auf dem M5Stack Dial: 2FA-Codes auf dem runden Display,
Account-Auswahl über den Drehring. Lernprojekt, das schrittweise zum
alltagstauglichen Zweitgerät neben der Handy-App (Aegis) ausgebaut wird —
gleicher Seed auf beiden Geräten liefert identische Codes, kein Sync nötig.

## Hardware

M5Stack Dial (K132): ESP32-S3 (StampS3, WLAN), 1,28"-Rund-Touchdisplay
240×240 (GC9A01), Drehring mit Rasterung + Klick, RTC BM8563, Buzzer,
RFID-Reader (WS1850S, vorerst ungenutzt), USB-C.

## Grundsatzentscheidungen

| Thema | Entscheidung |
|---|---|
| Dev-Stack | PlatformIO, Arduino-Framework, M5Unified/M5Dial-Lib, Rendering mit M5GFX (kein LVGL in Stufe 1) |
| Zeitquelle | NTP über WLAN beim Boot, RTC BM8563 puffert dazwischen |
| Provisioning | Web-UI über eigenen WLAN-Access-Point; otpauth://-URIs oder unverschlüsselte Aegis-Export-JSON |
| Secret-Quelle | Migration Authy → Aegis (Authy hat keinen Export); Secrets bei Neueinrichtung der Dienste in Aegis erfassen und von dort exportieren |
| Security Stufe 1 | Secrets unverschlüsselt auf LittleFS; Härtung (Verschlüsselung, PIN/RFID-Sperre) ist explizit Ausbaustufe |

## Architektur

Vier Module mit klaren Grenzen, plus ein dünner `main`-Einstieg:

### TotpEngine (reine Logik, hardwarefrei)

- RFC 6238: HMAC-SHA1, Periode 30 s, 6 Stellen (Periode/Stellen pro Account
  überschreibbar, wie im otpauth-Standard vorgesehen).
- Base32-Decoder für Secrets.
- API: `generate(secret, unixTime, period, digits) -> code`,
  `secondsRemaining(unixTime, period) -> int`.
- Keine Abhängigkeit zu Display, Netz oder Speicher → nativ unit-testbar.

### AccountStore

- Accounts als JSON-Datei auf LittleFS: `issuer`, `label`, `secret` (Base32),
  `period` (Default 30), `digits` (Default 6), `algo` (Stufe 1: nur SHA1).
- API: laden, auflisten, hinzufügen, löschen; Reihenfolge = Karussell-Reihenfolge.
- Import-Parser für (a) otpauth://-URIs, (b) unverschlüsselten Aegis-Export
  (JSON, `db.entries[]` mit `info.secret` usw.).

### TimeService

- Beim Boot: Systemzeit aus RTC übernehmen; wenn WLAN-Zugangsdaten hinterlegt
  sind, NTP-Sync versuchen und Ergebnis in die RTC zurückschreiben.
- Im Dauerbetrieb: einmal täglich NTP-Re-Sync (RTC-Drift wäre sonst nach
  Wochen TOTP-relevant); schlägt er fehl, läuft die RTC einfach weiter.
- Liefert `isTimeValid()` — `false`, solange die RTC nie gestellt wurde
  (Erkennung über RTC-Voltage-Low-Flag bzw. Plausibilitätsdatum).
- Ohne gültige Zeit zeigt die UI keine Codes (falsche Codes wären schlimmer
  als keine).

### UI (State-Machine, Rendering mit M5GFX)

Zustände: `Carousel` ↔ `Menu` ↔ `SetupMode` (+ `NoTime`/`NoAccounts` als
Sonderschirme).

Karussell (Hauptschirm, ein Account bildschirmfüllend):

```
        .  ─  ─  ─  .
     /  ▓▓▓▓▓▓▓▓░░░  \    ← Rand-Bogen = Restzeit der 30-s-Periode
    |      GitHub       |  ← Issuer
    |    johannes@…     |  ← Label, ggf. gekürzt
    |    4 8 3  9 2 1   |  ← Code groß & mittig
    |   ◂  3 / 7  ▸     |  ← Position im Karussell
     \                 /
        '  ─  ─  ─  '
```

- Drehring: Account vor/zurück mit horizontaler Slide-Animation
  (Sprite-basiert, Vollbild-Sprite pro Account).
- Klick: Menü (Setup starten, WLAN-Status, Info/Version).
- Rand-Bogen tickt sekündlich; beim Periodenwechsel kurzes Buzzer-Klicken
  (im Menü abschaltbar).
- Touch wird in Stufe 1 nicht benötigt (optional später Swipe = Drehen).

### Provisioning (SetupMode)

- Dial öffnet SoftAP `2fa-dial` (WPA2-Passwort wird auf dem Display
  angezeigt), darauf ein kleiner HTTP-Server mit einer Seite:
  - Textfeld: eine oder mehrere otpauth://-URIs einfügen.
  - Datei-Upload: unverschlüsselte Aegis-Export-JSON.
  - Felder für WLAN-SSID/Passwort (fürs NTP im Normalbetrieb).
  - Liste der vorhandenen Accounts mit Löschen-Button.
- Parse-/Validierungsfehler werden direkt auf der Webseite gemeldet.
- SetupMode wird explizit über das Menü betreten und verlassen; im
  Normalbetrieb läuft kein Webserver und kein AP.

## Fehlerfälle

| Situation | Verhalten |
|---|---|
| Keine Accounts gespeichert | Schirm „Noch keine Accounts — Klick → Setup" |
| Zeit nie gestellt / RTC-Ausfall | Warnschirm statt Codes, Hinweis auf WLAN/NTP |
| WLAN weg im Normalbetrieb | Egal — RTC trägt die Zeit, Codes laufen weiter |
| Import-Datei fehlerhaft | Fehlermeldung in der Web-UI, nichts wird halb importiert (Import ist atomar) |
| Flash-Datei korrupt | AccountStore startet leer und meldet es auf dem Display, überschreibt aber nichts ohne Setup-Aktion |

## Testen

- **Nativ (PlatformIO `native`-Env, ohne Gerät):** TotpEngine gegen die
  RFC-6238-Testvektoren; Base32-Decoder; otpauth-URI- und Aegis-JSON-Parser
  mit Beispiel-Exports.
- **Am Gerät (manuell):** Karussell-Bedienung, Codevergleich gegen Aegis auf
  dem Handy, NTP-Sync, Setup-Flow Ende-zu-Ende.

## Meilensteine

1. **M1** TotpEngine + Base32 + native Tests (RFC-Vektoren grün)
2. **M2** Karussell-UI mit Dummy-Accounts (Rendering, Encoder, Bogen)
3. **M3** TimeService (RTC + NTP), NoTime-Schirm
4. **M4** SetupMode: AP + Web-UI, otpauth-Import, WLAN-Konfig
5. **M5** Aegis-JSON-Import
6. **M6** Feinschliff: Slide-Animation, Buzzer-Feedback, Menü komplett

## Ausbaustufen (bewusst NICHT in diesem Design)

- Verschlüsselter Secret-Speicher (NVS-Encryption / Flash-Encryption)
- Entsperren per PIN (Drehring-Kombination) oder RFID-Karte
- Verschlüsselte Aegis-Vaults direkt entschlüsseln (scrypt auf ESP32)
- SHA256/SHA512-TOTP, Steam-Guard-Format
- Touch-Gesten, Watchface-Standby-Modus
