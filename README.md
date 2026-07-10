# 2fa-dial

TOTP-Authenticator (2FA-Hardware-Token) auf dem M5Stack Dial: Codes auf dem
runden Display anzeigen, Account-Auswahl über den Drehring.

**Status: Firmware Stufe 1 fertig** — HMAC-SHA1-TOTP, Karussell-UI, LittleFS-Store,
RTC+NTP-Zeit und SoftAP-Setup-Portal mit otpauth- und Aegis-Import. Spec siehe
[docs/superpowers/specs/2026-07-08-2fa-dial-design.md](docs/superpowers/specs/2026-07-08-2fa-dial-design.md),
Implementierungsplan unter
[docs/superpowers/plans/2026-07-08-2fa-dial.md](docs/superpowers/plans/2026-07-08-2fa-dial.md).

## Hardware

M5Stack Dial (K132):

- ESP32-S3 (StampS3), WLAN
- 1,28" rundes Touch-Display, 240×240 (GC9A01)
- Drehring mit Rasterung (Rotary Encoder) + Button
- RTC BM8563, Buzzer, RFID-Reader (WS1850S)
- USB-C, 2× Grove-Port

## Bauen & Flashen

PlatformIO. Zwei Umgebungen:

- `pio run -e m5dial -t upload` — Firmware bauen und aufs Gerät flashen.
- `pio test -e native` — hardwarefreie Unit-Tests (Base32, SHA1/HMAC, TOTP,
  otpauth-/Aegis-Parser, Idle-Dimmer-Zustandsautomat) auf dem Rechner, ohne
  Gerät.

Die Kernlogik liegt Arduino-frei in `lib/` (nativ testbar), der Geräte-Code in
`src/`.

## Bedienung

- **Drehen** wechselt den Account (Karussell, ein Account fullscreen, Restzeit
  als farbiger Rand-Bogen — grün/gelb/rot). Beim Wechsel gleitet der Screen
  seitlich.
- **Klick** öffnet das Menü. Im Menü bewegt Drehen die Auswahl, Klick bestätigt:
  - *Setup starten* — öffnet das WLAN-Setup-Portal (siehe unten).
  - *Buzzer* (an/aus) — kurzer Tick am Ende jeder 30-s-Periode (bleibt über
    Reboots erhalten).
  - *Dimmen* (15s/30s/1min/5min/nie) — Zeit bis zum Abdunkeln des Displays
    (Default 30 s).
  - *Aus* (5min/30min/1h/nie) — Zeit bis das Display ganz ausgeht (Default
    30 min).
  - *Info* — Version, Anzahl Accounts, Zeitstatus.
  - *Zurueck* — zurück zum Karussell.

### Display-Timeout

Nach Inaktivität dimmt das Display (Default 30 s), danach geht es ganz aus
(Default 30 min). Aufwecken per Drehen/Klick/Touch. Die weckende Eingabe —
die ganze Geste, ca. 0,4 s — wird verschluckt und wechselt weder den Account
noch öffnet sie das Menü. Während das Display aus ist, bleibt der Piepton beim
Codewechsel stumm. Die Einstellungen überstehen Reboots. Setup-/QR-Screen
dimmt nie.

## Setup / Provisioning

Menü → *Setup starten*. Das Gerät öffnet einen WLAN-Access-Point und zeigt die
Zugangsdaten:

- **WLAN (AP-SSID):** `2fa-dial`
- **Passwort:** wird **auf dem Display angezeigt** (je Setup-Sitzung zufällig neu)
- **Adresse:** `http://192.168.4.1`

Am einfachsten den **WLAN-QR-Code auf dem Display** mit der Handy-Kamera scannen
(verbindet ohne Tippen); alternativ SSID + Passwort manuell eingeben. Nach dem
Beitritt öffnet sich die Setup-Seite meist **automatisch** (Captive-Portal).
Falls nicht, im Browser `http://192.168.4.1` öffnen — mit `http://` davor, sonst
versucht der Browser ggf. HTTPS (Port 443), wo nichts lauscht. Dort:

1. **WLAN-Zugangsdaten** für die NTP-Zeit hinterlegen (Heim-WLAN).
2. **otpauth-URIs** einfügen (eine pro Zeile). Ein Fehler in einer Zeile bricht
   den Import atomar ab — es wird dann nichts übernommen.
3. **Aegis-Export** importieren — **verschlüsselt** (normaler Aegis-Export mit
   Passwort). Die Entschlüsselung läuft **im Browser deines Handys**; du gibst
   dein Aegis-Passwort auf der Setup-Seite ein, es verlässt das Handy nie. Nur
   die fertigen Codes gehen ans Dial. Nur `totp`-Einträge mit SHA1 werden
   übernommen; Steam/HOTP/andere Algorithmen werden übersprungen. (Die Setup-
   Seite ist self-contained — kein Internet nötig.)

Klick am Gerät beendet das Setup; neue WLAN-Daten werden dabei übernommen.
Accounts liegen persistent in `/accounts.json` (LittleFS) und überstehen Reboots.

Stufe 1 kann nur HMAC-SHA1-TOTP: otpauth-URIs mit `algorithm` ≠ SHA1 werden
abgelehnt.

## Zeit / RTC-Verhalten

Alle Zeiten laufen in UTC (TOTP braucht keine Lokalzeit). Beim Start liest die
Firmware die RTC; ist die gepufferte Zeit plausibel, gilt sie sofort, sonst wird
per NTP synchronisiert und die RTC nachgezogen (danach täglich).

Die BM8563-RTC des Dial ist gepuffert: Nach Stromtrennung zeigt das Gerät die
Codes sofort wieder an — die Zeit ist auch ohne WLAN/NTP direkt gültig (am Gerät
bestätigt). NTP dient danach nur noch dem täglichen Nachziehen gegen RTC-Drift.

## Bisherige Entscheidungen

| Thema | Entscheidung |
|---|---|
| Zielbild | Lernprojekt, ausbaufähig zum Alltagsgerät (Security-Härtung als spätere Ausbaustufe) |
| Dev-Stack | PlatformIO + Arduino-Framework + M5Unified/M5GFX (kein LVGL für Stufe 1) |
| Zeitquelle | WLAN + NTP beim Start, RTC BM8563 hält die Zeit dazwischen |
| Provisioning | Web-UI über WLAN-AP (zufälliges Passwort); Aegis-Export verschlüsselt, Entschlüsselung im Browser |
| Secrets-Migration | Wechsel von Authy zu Aegis; bei jedem Dienst 2FA neu einrichten und den Secret in Aegis eintragen (Authy hat keinen Export) |

Hintergrund zur Migration: TOTP-Seeds dürfen auf beliebig vielen Geräten
liegen (gleicher Seed + gleiche Zeit = gleicher Code). Aegis kann exportieren,
Authy nicht — daher der Wechsel.

## Offene Punkte

- [x] UI-Konzept: **Ring-Karussell** (ein Account fullscreen, Restzeit als Rand-Bogen, Drehen wechselt)
- [x] LVGL: **nein** — M5GFX reicht für Stufe 1
- [x] Verhalten ohne WLAN / RTC-Drift: RTC puffert, täglicher NTP-Re-Sync
- [ ] Security-Ausbaustufen (verschlüsselter Secret-Speicher, PIN/RFID-Entsperrung) — bewusst verschoben, siehe Spec

## Verweise

- Ideen-Ursprung: Obsidian-Notiz „ESP32 mit Drehscheibe" im Second Brain
