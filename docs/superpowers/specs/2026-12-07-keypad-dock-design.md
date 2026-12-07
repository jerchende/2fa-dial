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

- Keine LED-Beleuchtung pro Taste (MCP23017 hat 7 Pins frei fuer spaeter).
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
| MCP23017-Breakout (I²C-Port-Expander, 16 I/O) | 1 | kaufen |
| Kailh Box White (MX-kompatibel, Klick) | 10 (1 Reserve) | kaufen |
| Transparente, beschriftbare MX-Keycaps („relegendable") | 9 | kaufen |
| Grove-Kabel auf Dupont-Buchsen, ~20 cm | 1 | kaufen |
| Gewindeeinsaetze M3 + Schrauben M3×8 | je 4–6 | kaufen |
| Gummifuesse | 4 | kaufen |
| AMS1117-3.3-Mini-Modul (3,3-V-Regler) | 1 | kaufen |
| Widerstaende 4,7 kΩ (I²C-Pull-ups, falls Breakout keine hat) | 2 | vorhanden (Passive Bauteile) |
| Dupont-Crimpkontakte/-Gehaeuse, Litze | — | vorhanden (INV-00153) |

Urspruenglich war ein Raspberry Pi Pico als Tasten-Controller geplant; auf
Nutzerwunsch ersetzt durch den MCP23017 (kleiner, billiger, keine zweite
Firmware).

### Verdrahtung

- **Keine Matrix:** jede Taste an einen eigenen MCP23017-Eingang (Port A
  GPA0–GPA7 + GPB0), anderer Kontakt an GND, interne Pull-ups des MCP23017
  aktiviert. Keine Dioden, kein Ghosting.
- **Grove Port A → MCP23017:** Grove liefert nur 5 V. Bei 5 V Versorgung
  laege die I²C-High-Schwelle des MCP23017 bei 0,7 × VDD = 3,5 V — die
  3,3-V-Pegel des ESP32 reichen dann nicht sicher. Deshalb: 5 V → kleiner
  3,3-V-LDO-Modul (AMS1117-3.3) → VCC des MCP23017. SDA (Dial G13),
  SCL (Dial G15), GND direkt. *(Entscheidung Claude.)*
- **Adresse:** A0–A2 auf GND → `0x20`.
- **Pull-ups:** 4,7 kΩ auf SDA/SCL, falls weder Breakout noch Port A welche
  haben. *(Entscheidung Claude.)*
- **Tastennummern:** wie Telefon-Tastenfeld, oben links = 1, unten
  rechts = 9 (aus Nutzersicht). *(Entscheidung Claude.)*
- Switches werden direkt verloetet (kein Hot-Swap ohne PCB), das Breakout
  per Dupont-Steckern angeschlossen.

### Gehaeuse

- 3D-gedruckt, als parametrisches build123d-Modell im Repo
  (`hardware/keypad-dock/`), exportiert als STEP + 3MF.
- Tastenraster 19,05 mm (Standard-Tastaturabstand), integrierte Switch-
  Platte 1,5 mm mit 14,0 mm Quadratausschnitten.
- Dial sitzt hinten in einer Halterung, ca. 20–30° zum Nutzer geneigt,
  **werkzeuglos einclipsbar und entnehmbar**. Drehring und Display-Klick
  bleiben voll bedienbar; USB-C bleibt durch eine Aussparung erreichbar,
  das Grove-Kabel verlaeuft innen.
- MCP23017-Breakout liegt im Boden; Boden verschraubt (Gewindeeinsaetze),
  Gummifuesse.

## Firmware (nur Dial)

- **Bus:** `Wire1` auf G13/G15, 400 kHz (Fallback 100 kHz). Vorher pruefen,
  dass M5Unified Port A nicht schon selbst belegt (ggf. dessen
  Ex-I²C-Instanz nutzen).
- **Init:** alle 16 Pins als Eingang, Pull-ups an (GPPU), Polaritaet
  invertiert (IPOL), damit gedrueckt = 1.
- **Erkennung:** Probe (`endTransmission` mit ACK) beim Boot und, solange
  kein Keypad da ist, alle ~2 s. Kein Keypad → keine Keypad-Logik. Fehlende
  ACKs im Betrieb → Keypad gilt als abgezogen, laufender Halte-Vorgang wird
  ohne Belegung beendet.
- **Abfrage (Polling):** jede `uiTick`-Runde und jede Frame-Iteration der
  Slide-Animation liest GPIOA+GPIOB (2 Byte, < 1 ms). Der Expander puffert
  nichts; ein Tastendruck dauert real ≥ ~50 ms, Frame-Zeiten liegen
  darunter — so geht kein Tipp verloren (Anti-Ziel). Das gilt auch bei
  Display aus, weil `uiTick` dann weiterlaeuft.
- **Pure, nativ testbare Logik** in `lib/keypad/`:
  - Entprellung: Zustandsbitmaske + Zeitstempel → stabile Bitmaske
    (Aenderung erst nach ~20 ms Stabilitaet).
  - Press-Tracker: aus stabilen Flanken + Zeitstempeln →
    `Tap(n)`, `HoldStart(n)` (ab 300 ms), `Assign(n)` (ab 1000 ms, einmalig
    waehrend des Haltens). Mehrere gleichzeitig gedrueckte Tasten: nur die
    zuerst gedrueckte zaehlt, bis alle losgelassen sind.
    *(Entscheidung Claude.)*
  - Belegungs-Aufloesung (siehe unten).


### Verhalten

| Eingabe | Wirkung |
|---|---|
| Druck, losgelassen < 1 s | Sprung zum belegten Account (ohne Slide-Animation durch alle Accounts; direkte Anzeige) |
| Halten ≥ 300 ms | 3×3-Raster mit Issuer-Kuerzeln, gehaltene Taste hervorgehoben, Fortschrittsring bis 1 s |
| Halten ≥ 1 s | Taste wird mit dem zuvor angezeigten Account belegt; Doppelpiep; Meldung „Taste 5: GitHub" |
| Druck auf leere Taste | Meldung „Taste 5 frei — lang druecken zum Belegen" |
| Druck bei Display aus/gedimmt | Weckt **und** springt direkt (anders als Drehen/Klicken, deren Weckgeste verschluckt wird) |
| Druck in Menue/Info/Setup | wird ignoriert |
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

- Native (`pio test -e native`): Entprellung, Press-Tracker (inkl. Mehrfachdruck), (Tap, Hold, Assign genau
  einmal, Wrap von `millis()`), Belegungs-Aufloesung (Secret-Match nach
  Umbenennung, Name-Match nach neuem Secret, kein Match → frei, leere
  Namen matchen nie, Reihenfolgeaenderung der Liste).
- Am Dial: Hot-Plug, Tipp waehrend Slide-Animation, Wecken per Taste.

## Offen fuer den Umsetzer

- Exakte Masse von Dial (Halterung, Port-Lage) am Geraet messen.
- Neigungswinkel und Gehaeuse-Optik innerhalb der obigen Vorgaben.
- Darstellung des 3×3-Rasters auf dem runden Display.
- Konkretes MCP23017-Breakout (vorhandene Pull-ups) und ob eine kleine
  MCP23017-Lib oder direkte Registerzugriffe genutzt werden.
