# 2fa-dial — Keypad-Dock mit 9 Shortcut-Tasten — Design

Datum: 2026-12-07 · Status: Entwurf, Freigabe durch Nutzer ausstehend

## Ziel und Warum

Bei vielen Accounts dauert es lange, per Drehring zum gewuenschten Account
zu kommen. Ein Hardware-Tastenfeld mit 9 mechanischen Tasten (3×3) soll die
wichtigsten Accounts per Einzeldruck erreichbar machen. Der Nutzer will
ausdruecklich **hochwertige, klickende Tasten** wie bei guten mechanischen
Tastaturen — das Haptik-Erlebnis ist Teil des Ziels, nicht Beiwerk.

## Ziele

- 9 MX-kompatible Klick-Switches (Kailh Box White) in einem 3×3-Raster,
  auf eigener Platine in Hot-Swap-Sockeln (Switches tauschbar).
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

Entscheidungen des Nutzers (2026-12-07): MCP23017 statt Pico; **eigene
Platine** statt Handverdrahtung; Switches in **Hot-Swap-Sockeln**; blanke
Keycaps, die der Nutzer selbst per UV-Drucker (xTool) bedruckt.

### Platine (`hardware/keypad-pcb/`, KiCad)

- 2 Lagen, traegt alles: 9 MX-Positionen im Raster 19,05 mm mit
  Kailh-Hot-Swap-Sockeln (CPG151101S11), MCP23017 als DIP-28 im Sockel,
  3,3-V-Regler LD1117V33 (TO-220, liegend) mit 100 nF am Eingang und
  22 µF am Ausgang, 2× 4,7 kΩ Pull-ups (SDA/SCL auf 3,3 V), Grove-Buchse
  HY2.0-4P.
- Bis auf die Hot-Swap-Sockel (grosse SMD-Pads, handloetbar) nur bedrahtete
  Bauteile.
- **Keine Matrix:** jede Taste an einen eigenen MCP23017-Eingang
  (GPA0–GPA7 = Tasten 1–8, GPB0 = Taste 9), anderer Kontakt an GND, interne
  Pull-ups des MCP23017. Keine Dioden, kein Ghosting.
- **Versorgung:** Grove liefert nur 5 V. Bei 5 V Versorgung laege die
  I²C-High-Schwelle des MCP23017 bei 0,7 × VDD = 3,5 V — die 3,3-V-Pegel
  des ESP32 reichen dann nicht sicher. Deshalb 5 V → LD1117V33 → VDD.
  *(Entscheidung Claude.)*
- **Adresse:** A0–A2 auf GND → `0x20`. RESET auf 3,3 V.
- **Tastennummern:** wie Telefon-Tastenfeld, oben links = 1, unten
  rechts = 9 (aus Nutzersicht). *(Entscheidung Claude.)*
- 4 Befestigungsbohrungen M3; Platine sitzt unter der Switch-Platte des
  Gehaeuses.
- Entwurf geskriptet/in KiCad, DRC per `kicad-cli` muss fehlerfrei sein;
  der Nutzer prueft die Platine, bevor Gerber bestellt werden.
- Bis die Platine da ist, wird die Firmware auf dem Steckbrett mit
  demselben DIP-Chip getestet (Grove-auf-Buchsen-Kabel).

### Beschaffung (Stand 2026-12-07, Preise inkl. MwSt.)

| Teil | Menge | Quelle | Preis |
|---|---|---|---|
| MCP 23017-E/SP (DIP-28) | 1 | Reichelt, ab Lager | 2,15 € |
| IC-Sockel GS 28P-S (28-polig, schmal) | 1 | Reichelt, ab Lager | 0,45 € |
| LD1117 V33C (3,3 V, TO-220) | 1 | Reichelt, ab Lager | 0,50 € |
| GRV 4PIN F2GRV (Grove auf Buchsen, 5er, 30 cm; Steckbrett-Phase) | 1 | Reichelt, ab Lager | 3,75 € |
| RX-M3X5,7 Gewindeeinsaetze M3 (100 St.) | 1 | Reichelt, ab Lager | 8,99 € |
| Kailh Box Switches, White (KC10060_WH) | 15 (9 + Reserve) | Keycapsss, lagernd | 0,59 €/St. |
| XDA Blank PBT 1U, weiss | 12 (9 + Druckproben) | Keycapsss, lagernd | ab 0,60 €/St. |
| Kailh-Hot-Swap-Sockel CPG151101S11 | 10 | offen | — |
| Grove-Buchse HY2.0-4P (bedrahtet) | 1 | offen | — |
| Grove-Kabel (Grove auf Grove), kurz | 1 | offen | — |
| Platine, 2 Lagen | 3–5 | Aisler oder JLCPCB | offen |
| Gummifuesse selbstklebend | 4 | offen | — |
| 4,7 kΩ ×2, Elko 22 µF, 100 nF, M3-Schrauben, Lochraster/Dupont | — | vorhanden | — |

Versand: Reichelt ab 5,95 €; Keycapsss 4,60 € (Mindestbestellwert 15 €).
Die mit „offen" markierten Teile werden bestellt, wenn die Platine
entworfen ist. Ob Keycapsss die Box-White als V1 oder V2 fuehrt, steht
nicht auf der Seite; beide passen.

### Gehaeuse

- 3D-gedruckt, als parametrisches build123d-Modell im Repo
  (`hardware/keypad-dock/`), exportiert als STEP + 3MF.
- Tastenraster 19,05 mm, integrierte Switch-Platte 1,5 mm mit 14,0 mm
  Quadratausschnitten; Platine darunter verschraubt (Abstand Platten-
  oberseite zu Platinenoberseite 5,0 mm, MX-Standard).
- Dial sitzt hinten in einer Halterung, ca. 20–30° zum Nutzer geneigt,
  **werkzeuglos einclipsbar und entnehmbar**. Drehring und Display-Klick
  bleiben voll bedienbar; USB-C bleibt durch eine Aussparung erreichbar,
  das Grove-Kabel verlaeuft innen.
- Boden verschraubt (Gewindeeinsaetze M3), Gummifuesse.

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
- Footprint-Quelle fuer die Hot-Swap-Sockel, Platinenfertiger und die
  Quellen der „offen"-Teile.
