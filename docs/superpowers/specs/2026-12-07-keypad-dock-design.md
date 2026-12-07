# 2fa-dial — Keypad-Dock mit 9 Shortcut-Tasten — Design

Datum: 2026-12-07 · Status: Entwurf, Freigabe durch Nutzer ausstehend

## Ziel und Warum

Bei vielen Accounts dauert es lange, per Drehring zum gewuenschten Account
zu kommen. Ein Hardware-Tastenfeld mit 9 mechanischen Tasten (3×3) soll die
wichtigsten Accounts per Einzeldruck erreichbar machen. Der Nutzer will
ausdruecklich **hochwertige, klickende Tasten** wie bei guten mechanischen
Tastaturen — das Haptik-Erlebnis ist Teil des Ziels, nicht Beiwerk.

## Ziele

- 9 MX-kompatible Klick-Switches (Kailh Box White) in einem 3×3-Raster.
- Kurzer Druck springt sofort zum belegten Account.
- Langer Druck belegt die Taste mit dem gerade angezeigten Account; die
  Belegung ueberlebt Reboots und Re-Imports.
- Dial und Keypad bilden **einen Block**: ein 3D-gedrucktes Gehaeuse, Dial
  hinten erhoeht/geneigt, Tastenfeld davor.
- Anbindung ueber **Grove Port A** (I²C, 5 V vom Dial). USB-C des Dial
  bleibt frei zum Laden und Flashen.
- Ohne angestecktes Keypad verhaelt sich die Firmware exakt wie bisher.

## Nicht-Ziele

- Keine LED-Beleuchtung pro Taste (moeglich spaeter, Pico hat Pins frei).
- Kein USB-Host-Betrieb am Dial, kein fertiges USB-Macropad.
- Keine Belegung ueber das Web-Portal.
- Keypad hat keine Funktion in Menue, Info oder Setup-Modus.

## Anti-Ziele

- Eine Tastenbetaetigung darf nie still verloren gehen (auch nicht waehrend
  der Slide-Animation oder bei Display aus) — sonst ist das Keypad
  unzuverlaessiger als der Drehring.
- Eine Belegung darf nach einem Re-Import nicht auf einen **anderen**
  Account zeigen (Index-Verschiebung). Lieber frei als falsch.

## Ansaetze (betrachtet)

| Ansatz | Bewertung |
|---|---|
| 1. Fertiges USB-Macropad + OTG-Adapter mit Ladebuchse, Dial als USB-Host | Wenig Bastelei, aber unbelegt, ob das Dial USB-Host + 5 V am USB-C kann; Flash-/Serial-Port belegt. Verworfen. |
| 2. Selbstbau-Dock als USB-HID-Tastatur am USB-C, Strom-Durchleitung | Gleiches USB-Host-Risiko, groesster Aufwand. Verworfen. |
| **3. Selbstbau-Dock an Grove (I²C)** | Gewaehlt: kein USB-Host-Risiko, USB-C frei, I²C am Dial erprobt, einfachste Firmware. |

Gewaehlt vom Nutzer: **3**. Form gewaehlt vom Nutzer: **ein Block, Dial oben
drauf** (gegen „getrennt mit Kabel" und „Dial in Mulde").

## Hardware

### Stueckliste

| Teil | Menge | Quelle |
|---|---|---|
| Raspberry Pi Pico WH (RP2040) | 1 | vorhanden (Part-DB INV-00220) |
| Kailh Box White (MX-kompatibel, Klick) | 10 (1 Reserve) | kaufen |
| Transparente, beschriftbare MX-Keycaps („relegendable") | 9 | kaufen |
| Grove-Kabel auf Dupont-Buchsen, ~20 cm | 1 | kaufen |
| Gewindeeinsaetze M3 + Schrauben M3×8 | je 4–6 | kaufen |
| Gummifuesse | 4 | kaufen |
| Schottky-Diode (z. B. 1N5819) | 1 | kaufen, falls nicht vorhanden |
| Widerstaende 4,7 kΩ (I²C-Pull-ups) | 2 | vorhanden (Passive Bauteile) |
| Dupont-Crimpkontakte/-Gehaeuse, Litze | — | vorhanden (INV-00153) |

### Verdrahtung

- **Keine Matrix:** jede Taste an einen eigenen Pico-GPIO, anderer Kontakt
  an GND, interner Pull-up. Keine Dioden, kein Ghosting.
- **Grove Port A → Pico:** 5 V → Schottky-Diode → VSYS, GND → GND,
  SDA (Dial G13) → GP4, SCL (Dial G15) → GP5. Pegel beidseitig 3,3 V.
  Die Diode verhindert Rueckspeisung ins Dial, wenn der Pico zum Flashen
  zusaetzlich am USB haengt (Empfehlung aus dem Pico-Datenblatt).
  *(Entscheidung Claude.)*
- **Pull-ups:** 4,7 kΩ von SDA/SCL auf Pico-3V3, da unklar ist, ob Port A
  eigene Pull-ups hat. *(Entscheidung Claude.)*
- **Tastennummern:** wie Telefon-Tastenfeld, oben links = 1, unten
  rechts = 9 (aus Nutzersicht). *(Entscheidung Claude.)*
- Switches werden direkt verloetet (kein Hot-Swap ohne PCB), Pico wird per
  Dupont-Steckern angeschlossen (Stiftleisten sind schon drauf).

### Gehaeuse

- 3D-gedruckt, als parametrisches build123d-Modell im Repo
  (`hardware/keypad-dock/`), exportiert als STEP + 3MF.
- Tastenraster 19,05 mm (Standard-Tastaturabstand), integrierte Switch-
  Platte 1,5 mm mit 14,0 mm Quadratausschnitten.
- Dial sitzt hinten in einer Halterung, ca. 20–30° zum Nutzer geneigt,
  **werkzeuglos einclipsbar und entnehmbar**. Drehring und Display-Klick
  bleiben voll bedienbar; USB-C bleibt durch eine Aussparung erreichbar,
  das Grove-Kabel verlaeuft innen.
- Pico liegt im Boden; Boden verschraubt (Gewindeeinsaetze), Gummifuesse.

## Firmware

### Pico (`keypad/`, eigenes PlatformIO-Projekt, Arduino-Core fuer RP2040)

- I²C-Slave auf Adresse `0x42` (kollidiert nicht mit Port A; die internen
  Dial-Geraete RTC/Touch haengen an einem anderen Bus).
- Entprellt die 9 Eingaenge (~10 ms) und legt **Flankenereignisse** in eine
  FIFO (mind. 32 Eintraege). Ereignis = 1 Byte: Bit 0–3 Tastennummer 1–9,
  Bit 7 gesetzt = losgelassen. `0x00` = FIFO leer.
- Jeder Lesezugriff des Dial liefert das naechste Ereignis-Byte.
- Bei FIFO-Ueberlauf wird die FIFO geleert und ein Reset-Ereignis `0x7F`
  („alle Tasten losgelassen") eingereiht, damit nie ein verlorenes
  Loslassen eine Phantom-Belegung ausloest. *(Entscheidung Claude.)*

Warum Ereignisse statt Zustand: Das Dial blockiert waehrend der 300-ms-
Slide-Animation; ein kurzer Tipp dazwischen waere bei reiner
Zustandsabfrage weg (Anti-Ziel).

### Dial

- **Bus:** `Wire1` auf G13/G15, 100 kHz. Vorher pruefen, dass M5Unified
  Port A nicht schon selbst belegt (ggf. dessen Ex-I²C-Instanz nutzen).
- **Robustheit:** `0x7F` oder ein erneutes Druecken derselben Taste ohne
  vorheriges Loslassen beendet einen laufenden Halte-Vorgang ohne Belegung.
  *(Entscheidung Claude.)*
- **Erkennung:** Probe (`endTransmission` mit ACK) beim Boot und, solange
  kein Keypad da ist, alle ~2 s. Kein Keypad → keine Keypad-Logik.
- **Abfrage:** jede `uiTick`-Runde FIFO leeren (bis `0x00`); zusaetzlich
  in der Slide-Schleife abfragen wie beim Encoder.
- **Pure, nativ testbare Logik** in `lib/keypad/`:
  - Press-Tracker: aus Press/Release-Ereignissen + Zeitstempeln →
    `Tap(n)`, `HoldStart(n)` (ab 300 ms), `Assign(n)` (ab 1000 ms, einmalig
    waehrend des Haltens).
  - Belegungs-Aufloesung (siehe unten).

### Verhalten

| Eingabe | Wirkung |
|---|---|
| Druck, losgelassen < 1 s | Sprung zum belegten Account (ohne Slide-Animation durch alle Accounts; direkte Anzeige) |
| Halten ≥ 300 ms | 3×3-Raster mit Issuer-Kuerzeln, gehaltene Taste hervorgehoben, Fortschrittsring bis 1 s |
| Halten ≥ 1 s | Taste wird mit dem zuvor angezeigten Account belegt; Doppelpiep; Meldung „Taste 5: GitHub" |
| Druck auf leere Taste | Meldung „Taste 5 frei — lang druecken zum Belegen" |
| Druck bei Display aus/gedimmt | Weckt **und** springt direkt (anders als Drehen/Klicken, deren Weckgeste verschluckt wird) |
| Druck in Menue/Info/Setup | wird ignoriert (Ereignis wird verbraucht) |
| „Uhr nicht gestellt" / keine Accounts | wird ignoriert |

Bestaetigungspiep beim Belegen ertoent unabhaengig von der Buzzer-
Einstellung (die gilt nur fuer den Perioden-Tick).

### Belegung speichern

- Pro Taste in `Preferences` (Namespace `2fadial`, Keys `key1`…`key9`):
  Hash des dekodierten Secrets (erste 8 Bytes SHA1, hex) **und**
  Issuer + Label.
- Aufloesung analog zur Import-Dedup: erst Secret-Hash-Match, dann
  Issuer+Label-Match (nicht wenn beide leer). Kein Treffer → Taste gilt als
  frei (Anti-Ziel „lieber frei als falsch").
- Dieselbe Account darf auf mehreren Tasten liegen.

## Tests

- Native (`pio test -e native`): Press-Tracker (Tap, Hold, Assign genau
  einmal, Wrap von `millis()`), Belegungs-Aufloesung (Secret-Match nach
  Umbenennung, Name-Match nach neuem Secret, kein Match → frei, leere
  Namen matchen nie, Reihenfolgeaenderung der Liste).
- Pico-Firmware: Test am Geraet/Breadboard (FIFO, Entprellung).
- Am Dial: Hot-Plug, Tipp waehrend Slide-Animation, Wecken per Taste.

## Offen fuer den Umsetzer

- Exakte Masse von Dial (Halterung, Port-Lage) am Geraet messen.
- Neigungswinkel und Gehaeuse-Optik innerhalb der obigen Vorgaben.
- Darstellung des 3×3-Rasters auf dem runden Display.
- Wahl des PlatformIO-Plattform-Pakets fuer den RP2040-Arduino-Core.
