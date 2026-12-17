# 2fa-dial — Keypad-Dock mit 9 Shortcut-Tasten — Design

Datum: 2026-12-07 · Status: Entwurf, Freigabe durch Nutzer ausstehend

## Ziel und Warum

Bei vielen Accounts dauert es lange, per Drehring zum gewuenschten Account
zu kommen. Ein Hardware-Tastenfeld mit 9 mechanischen Tasten (3×3) soll die
wichtigsten Accounts per Einzeldruck erreichbar machen. Der Nutzer will
ausdruecklich **hochwertige, klickende Tasten** wie bei guten mechanischen
Tastaturen — das Haptik-Erlebnis ist Teil des Ziels, nicht Beiwerk.

## Ziele

- 9 MX-kompatible Switches in einem 3×3-Raster, auf eigener Platine in
  Hot-Swap-Sockeln (Switches tauschbar).
- Kurzer Druck springt sofort zum belegten Account.
- Langer Druck belegt die Taste mit dem gerade angezeigten Account; die
  Belegung ueberlebt Reboots und Re-Imports.
- Dial und Keypad bilden **einen Block**: ein 3D-gedrucktes Gehaeuse, Dial
  hinten erhoeht/geneigt, Tastenfeld davor.
- Anbindung ueber **Grove Port A** (I²C, 5 V vom Dial). USB-C des Dial
  bleibt frei zum Laden und Flashen.
- **RGB-LED unter jeder Taste**, Farbe pro Taste am Geraet waehlbar
  (Entscheidung Nutzer 2026-12-07); dafuer ein zweites Grove-Kabel an
  Port B.
- Ohne angestecktes Keypad verhaelt sich die Firmware exakt wie bisher.

## Nicht-Ziele

- Keine Lichteffekte/Animationen ueber das unten Beschriebene hinaus.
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
Platine, vom Fertiger bestueckt** statt Handverdrahtung; Switches in
**Hot-Swap-Sockeln**; Switches **Gateron G Pro Yellow** (linear, kein
Klick — bewusste Wahl des Nutzers, dank Sockeln jederzeit tauschbar);
blanke Keycaps, die der Nutzer selbst per UV-Drucker (xTool) bedruckt;
**RGB-LEDs bestueckt** mit zweitem Kabel an Port B (statt „nur
vorbereiten" oder „ohne LEDs"). Durchscheinendes Licht braucht
transluzente Keycaps; mit deckenden bleibt ein Lichtschein um die Taste.

### Montage der Switches

Die Switches rasten oben in die Switch-Platte des Gehaeuses (3D-Druck,
14,0-mm-Ausschnitte, 1,5 mm stark) und stecken unten in den
Hot-Swap-Sockeln der Platine. Die Platine ist unter der Platte
verschraubt.

### Platine (`hardware/keypad-pcb/`, KiCad)

- 2 Lagen, traegt alles: 9 MX-Positionen im Raster 19,05 mm mit
  Kailh-Hot-Swap-Sockeln (CPG151101S11), MCP23017 (SMD, z. B. SOIC-28),
  3,3-V-LDO XC6206P332MR (SOT-23) mit je 1 µF Keramik an Ein- und
  Ausgang, 2× 4,7 kΩ Pull-ups (SDA/SCL auf 3,3 V), 100 nF am MCP23017,
  Grove-Buchse HY2.0-4P. Alle Bauteile sitzen auf der **Unterseite**
  (einseitige Bestueckung); die Switches stecken von oben.
- **Bestueckung durch den Fertiger** (z. B. JLCPCB): Bauteile werden aus
  dessen Lagerbibliothek gewaehlt; Lagerbestand vor der Bestellung pruefen.
  Was der Fertiger nicht bestuecken kann (evtl. Sockel oder Grove-Buchse),
  wird als handloetbares Bauteil ausgelegt und nachgeruestet.
- **Bauteile aus dem JLCPCB-Katalog** (Stand 2026-12-07; Bestand vor der
  Bestellung im Konfigurator pruefen, die Zahlen stammen aus einem
  oeffentlichen Katalogspiegel):
  - MCP23017-E/SO, SOIC-28 breit: C47023 (Extended, ~2800 Stueck,
    ca. 1,87 $); Ausweichtyp MCP23017T-E/SS, SSOP-28: C558584.
  - XC6206P332MR-G, SOT-23: C5446 (Basic). Ersetzt den zuerst geplanten
    AMS1117, der am Ausgang einen Tantal-Kondensator braucht; der XC6206
    ist mit 1 µF Keramik stabil.
  - 1 µF 0603: C15849, 100 nF 0603: C14663, 4,7 kΩ 0603: C23162 (Basic).
  - Grove-Buchse HY2.0-4P, SMD liegend: C7429571 (ZX-HY2.0-4PWT);
    bedrahtet stehend: C7429580 (ZX-HY2.0-4PZZ).
  - Hot-Swap-Sockel Kailh CPG151101S11-16: C41430893 (Extended, nur
    „Standard"-PCBA). Zuerst geplant war CPG151101S11-1 (C5184526); der
    war bei der Bestellung am 2026-12-09 nicht lagernd. Die -16 hat in
    der JLCPCB-Bibliothek dieselbe Geometrie (Loetflaechen-Mitten
    ±6,725/±1,27 mm, Zapfen 3,0 mm bei ±3,175/±1,27 mm, gleicher
    Bezugspunkt). Was die Endung beim Hersteller bedeutet, ist nicht
    geklaert. Einbaulage: Loetflaechen und Zapfen sind um 180°
    drehsymmetrisch, der Koerper nicht — die Aussparung muss zum
    4-mm-Mittelloch zeigen, sonst stoesst der Mittelzapfen des Switches
    an den Sockel. In `cpl.csv` ist das Drehwinkel 180.
  - LED SK6812MINI-E: C5149201 (Extended, nur „Standard"-PCBA; Bestand
    nicht ermittelbar). Pegelwandler SN74AHCT1G125DBVR, SOT-23-5: C7484
    (Extended). 10 µF 0805: C15850 (Basic).
  - Alle Bestellnummern und Footprints sind gegen die JLCPCB-Bibliothek
    abgeglichen (`fetch_jlc_parts.py`, `gen_production.py`): jede
    Loetflaeche der Platine trifft die des JLCPCB-Footprints, die
    Spiegelung fuer die Unterseite stimmt. Bei den Sockeln entscheidet
    der Koerperumriss aus der Bibliothek ueber den Drehwinkel: er darf
    kein fremdes Loch verdecken. Lage und Drehwinkel in
    `cpl.csv` sind daraus abgeleitet; die Umrechnung der Drehwinkel fuer
    die Unterseite ist nicht aus einer JLCPCB-Quelle belegt und wird in
    der Platzierungsvorschau geprueft.
- **Grove-Pinfolge am Dial** (Schaltplan `Sch_M5Dial.pdf`, Blatt 2):
  PORT.A = Pin 4 GND, 3 5V, 2 SDA (G13), 1 SCL (G15) — neben 5 V liegt
  SDA, aussen SCL, wie im Grove-I²C-Standard. PORT.B = Pin 4 GND, 3 5V,
  2 G2, 1 G1. Es zaehlt nur die **Position**: die Aderfarben sind je nach
  Kabelhersteller verschieden (Seeed: schwarz, rot, weiss, gelb), das
  Kabel ist 1:1. In die Buchse geblickt, Rastnase oben: links GND
  (vom Nutzer am Dial gemessen). Auf der Platine von oben gesehen, von
  links nach rechts: GND, 5V, SDA, SCL (J1) bzw. GND, 5V, frei, LED-Daten
  (J3).
- **LEDs:** 9× SK6812MINI-E (adressierbar, Rueckseitenmontage) auf der
  Unterseite, je in einem gefraesten Ausschnitt 5,08 mm vor der
  Tastenmitte (zum Nutzer hin, gegenueber den Switch-Pins); sie leuchten
  durch die Platine nach oben in den Switch. Je LED 100 nF, dazu 10 µF am
  5-V-Eingang. Daten kommen ueber die **zweite Grove-Buchse J3** vom
  aeusseren Kontakt (Grove-Pin 1 = G1 am Dial), ueber den Pegelwandler
  74AHCT1G125 (3,3 V → 5 V; die LED verlangt 0,7 × VDD = 3,5 V) an die
  erste LED. 4,7 kΩ nach GND am Eingang haelt die LEDs dunkel, wenn kein
  Kabel steckt. Beide Buchsen speisen dasselbe 5-V-Netz.
- **LED-Reihenfolge** in der Datenkette (Index 0…8): Tasten
  1, 2, 3, 6, 5, 4, 7, 8, 9 (Schlangenlinie, kurze Leiterbahnen).
- **Strom:** je LED bis ca. 36 mA bei vollem Weiss, alle 9 zusammen ca.
  0,33 A. Der Dial haengt beim Nutzer dauerhaft am Netzteil (USB), der
  Akkubetrieb spielt keine Rolle. Die 5 V der Grove-Ports erzeugt im Dial
  ein Aufwaertswandler (SY7088); eine Stromgrenze ist nicht dokumentiert.
  Die Firmware begrenzt die Helligkeit deshalb vorsichtig (siehe unten);
  der Wert ist eine Konstante und kann nach dem ersten Test angehoben
  werden.
- **Keine Matrix:** jede Taste an einen eigenen MCP23017-Eingang
  (GPA0–GPA6 = Tasten 1–7, GPB0–GPB1 = Tasten 8–9), anderer Kontakt an
  GND, interne Pull-ups des MCP23017. Keine Dioden, kein Ghosting.
  GPA7 und GPB7 bleiben frei: sie sind beim MCP23017 laut Datenblatt
  (Rev. D) nur als Ausgang nutzbar.
- **Versorgung:** Grove liefert nur 5 V. Bei 5 V Versorgung laege die
  I²C-High-Schwelle des MCP23017 bei 0,7 × VDD = 3,5 V — die 3,3-V-Pegel
  des ESP32 reichen dann nicht sicher. Deshalb 5 V → LDO → VDD.
  *(Entscheidung Claude.)*
- **Adresse:** A0–A2 auf GND → `0x20`. RESET auf 3,3 V.
- **Tastennummern:** wie Telefon-Tastenfeld, oben links = 1, unten
  rechts = 9 (aus Nutzersicht). *(Entscheidung Claude.)*
- Testpunkte/Stiftleiste fuer 5 V, 3,3 V, GND, SDA, SCL (Fehlersuche).
  *(Entscheidung Claude.)*
- **Masse (Stand Rev. 2, Ursprung = Mitte von Taste 5, x nach rechts,
  y nach vorn zum Nutzer, Ansicht von oben):** Umriss 68,58 × 80,01 mm
  (x −34,29…+34,29; y −45,72…+34,29), Ecken R 2 mm, Dicke 1,6 mm.
  Tastenmitten bei x, y ∈ {−19,05; 0; +19,05}. 4 Befestigungsbohrungen
  M3 (3,2 mm) bei (±30,48; −41,91) und (±30,48; +30,48). Zwei
  Grove-Buchsen an der Hinterkante, Oeffnung nach hinten: J1 (Port A,
  I²C) Mitte bei x = +6,35, J3 (Port B, LED) bei x = +19,685; Bauhoehe
  5,2 mm unter der Platine (Sockel: 1,8 mm). LED-Ausschnitte 3,4 × 3,0 mm
  bei (Tastenmitte + 5,08 in y). Debug-Pads (nicht bestueckt) bei
  x = +20,32…+30,48, y = −30,48.
- Erzeugt per Skript (`hardware/keypad-pcb/build.sh`: Schaltplan,
  Platine, ERC/DRC, eigene Lagepruefung, Fertigungsdaten in
  `production/`).
- DRC/ERC per `kicad-cli` muessen fehlerfrei sein; der Nutzer prueft die
  Platine, bevor bestellt wird. Die Firmware wird an der gelieferten
  Platine getestet.

### Beschaffung (Stand 2026-12-07, Preise inkl. MwSt.)

| Teil | Menge | Quelle | Preis |
|---|---|---|---|
| Platine, bestueckt | 5 | JLCPCB, bestellt 2026-12-09 | 90,08 € (Waren 59,09 € nach 9,19 € Gutschein, Versand 12,41 €, Steuer 18,58 € per IOSS) |
| Gateron G Pro 3.0 Yellow, 3-polig, vorgeschmiert (36 St.) | 1 Packung | Amazon.de B0C7TLR51Y (Haendler kutethy) | 22,04 € |
| Seeed Grove Universal 4 Pin Kabel, fixierend, 20 cm (5er) | 1 Packung (2 Kabel gebraucht: Port A und Port B) | Amazon.de B01CNZ9RJO | 9,74 € |
| Keycaps DSA 1U blank, „transparent, schwarz" (rauchig-dunkel, matt), FOLODA, 20 St. | 1 Packung (9 gebraucht) | Amazon.de B0CKQPSK9C, bestellt 2026-12-09; Nutzer bedruckt selbst (UV-Drucker) | 13,99 € |
| Gewindeeinsaetze M3, M3-Schrauben | — | vorhanden | — |
| Fuesse aus TPU | 4 | Nutzer druckt selbst (Teil des Gehaeusemodells) | — |

**Bestellung (2026-12-09, JLCPCB):** 5 Platinen, 2 Lagen, 1,6 mm, gruen,
Oberflaeche OSP; „Standard"-PCBA, Unterseite, alle 10 Positionen
(40 Bauteile je Platine) vom Fertiger bestueckt, auch Sockel und LEDs.
Die LEDs (MSL 5) werden vor dem Loeten getrocknet („Baking", geschaetzt
7,94 $, wird nach der Pruefung abgerechnet). Option „Teileplatzierung
bestaetigen" gewaehlt; die Platzierungsvorschau wurde vor der Bestellung
gegen die Platinendaten geprueft (Pin 1 von U1/U2/U3, GND-Ecke der LEDs,
Grove-Buchsen) — diese Drehwinkel in `cpl.csv` stimmen. Erwartetes
Versanddatum laut Warenkorb: 2026-12-16.

**Korrektur (2026-12-17):** Die Sockel SW1–SW9 waren mit Drehwinkel 0
bestellt, richtig ist 180; bei der Pruefung vor der Bestellung war das
nicht aufgefallen. JLCPCB fragte vor der Bestueckung nach, das
Platzierungsbild zeigte die Sockelkoerper ueber den Mittelloechern. Die
Platine selbst ist nicht betroffen. `gen_production.py` und `cpl.csv`
sind korrigiert. Offen: JLCPCB muss die Drehung fuer die laufende
Bestellung uebernehmen und ein neues Platzierungsbild schicken; darin
muessen alle neun Mittelloecher frei sein.

Der Nutzer wollte urspruenglich G Pro 2.0 Yellow; das verlinkte Angebot
ist die Version 3.0 (gleiche MX-Bauform, 3-polig: sitzt nur in der
Switch-Platte, keine Fuehrungszapfen in der Platine). Die vom Nutzer
verlinkten Amazon-Sockel (LABRIMP, B0H6QS9NMS, 20 St. 11,31 €) nennen
weder Hersteller noch Bauform (MX/Choc) und sind deshalb nicht
vorgesehen.

### Gehaeuse

Geplant am 2026-12-09, **vor** der Platinenbestellung. Das Modell liegt
nicht in diesem Repo, sondern in `~/coding/cad-playground`
(`cad/m5dial-keypad-dock/`); massgeblich ist dort
`docs/superpowers/specs/2026-12-09-m5dial-keypad-dock-design.md`.
Kurzfassung der Entscheidungen des Nutzers:

- Dial-Aufnahme = Kopf des vorhandenen Staenders (`cad/m5dial-desk-stand/`
  v1.2: Frontplatte mit Bohrung, Original-Haltering, Schnappdeckel),
  20° aus der Senkrechten. Das ersetzt die frueher vorgesehene
  werkzeuglose Clip-Halterung.
- Tastenfeld ca. 6° zum Nutzer geneigt, davor.
- Die Grove-Stecker am Dial zeigen nach hinten; die Kabel laufen von den
  Buchsen an der Platinen-Hinterkante durch einen Kanal im Sockel in die
  Kammer hinter dem Dial. USB-C wird wie im Staender von unten gesteckt.
- Aufbau (Vorschlag Claude): Wanne mit Boden und Kopf als ein Druckteil,
  eingelegte Tastenplatte (1,5 mm, Ausschnitte 14,0 mm, Platten-Oberseite
  5,0 mm ueber der Platine), 4 × M3 von unten durch Boden, Pfosten und
  Platine in Gewindeeinsaetze der Platte; Fuesse aus TPU.
- Die Passpruefung im Modell (Platine mit Bauteilen als STEP aus KiCad)
  entscheidet, ob die Platine unveraendert bestellt wird.

**Ergebnis der Passpruefung (2026-12-09): Platine Rev. 2 passt
unveraendert.** `check_fit.py` im Gehaeuseprojekt laeuft ohne Fehler und
ohne uebersprungene Pruefung; die Gesamtpruefung hat die Lage der Platine
im Modell zusaetzlich gegen `keypad_pcb.kicad_pcb` verglichen:

- Umriss und die vier Bohrungen deckungsgleich (Abweichung 0,00 mm);
  Tastenraster, J1/J3 (Oeffnung zur Hinterkante, zum Dial hin), U1 und
  die Hot-Swap-Sockel stimmen mit den Footprints ueberein; nicht
  gespiegelt.
- Unter der gesamten Platine sind mindestens 3,0 mm frei (ausser an den
  vier Pfosten); das deckt alle Bauteile der Unterseite ab, auch die im
  Modell nicht einzeln nachgebildeten (LEDs, Kondensatoren, Regler).
- Grove-Stecker an J1/J3 steckbar, 1,9 mm Luft zum Gehaeuse; die Kabel
  laufen durch den Sockelraum hinter den Dial.
- Engste Stelle: Senkungswand am hinteren Pfosten neben J3 1,1 mm
  (nicht tragend). Eine Aenderung an der Platine ist dafuer nicht noetig.
- Verschraubung: 4 × M3 × 10 (ISO 7380) von unten in Gewindeeinsaetze
  der Tastenplatte, 3–4 mm Gewinde im Einsatz.

Bedingung fuer die Bestellung: **Platinendicke 1,6 mm** (Standard). Das
Gehaeuse stapelt Pfosten → Platine → Dom der Tastenplatte.

Am echten Teil noch zu messen, betrifft aber nur die Druckteile, nicht
die Platine: Lage der Grove-Buchsen am Dial und Ueberstand der Stecker,
Aussendurchmesser der Gewindeeinsaetze, Hoehe der Tastenkappen,
USB-Stecker.

## Firmware (nur Dial)

- **Bus:** `Wire1` auf G13/G15, 400 kHz (Fallback 100 kHz). Vorher pruefen,
  dass M5Unified Port A nicht schon selbst belegt (ggf. dessen
  Ex-I²C-Instanz nutzen).
- **Init:** GPA0–6 und GPB0–6 als Eingang, Pull-ups an (GPPU), Polaritaet
  invertiert (IPOL), damit gedrueckt = 1 (Registerwert jeweils `0x7F`;
  GPA7/GPB7 sind nur Ausgang und bleiben unbenutzt).
- **Erkennung:** Probe (`endTransmission` mit ACK) beim Boot und, solange
  kein Keypad da ist, alle ~2 s. Kein Keypad → keine Keypad-Logik. Fehlende
  ACKs im Betrieb → Keypad gilt als abgezogen, laufender Halte-Vorgang wird
  ohne Belegung beendet.
- **Abfrage (Polling):** jede `uiTick`-Runde und jede Frame-Iteration der
  Slide-Animation liest GPIOA+GPIOB (2 Byte, < 1 ms). Der Expander puffert
  nichts; ein Tastendruck dauert real ≥ ~50 ms, Frame-Zeiten liegen
  darunter — so geht kein Tipp verloren (Anti-Ziel). Das gilt auch bei
  Display aus, weil `uiTick` dann weiterlaeuft.
- **LEDs:** 9 SK6812 (GRB, 800 kHz) an G1 (Port B, aeusserer Kontakt).
  Falls beim ersten Test nichts leuchtet: G2 probieren (eine Konstante).
  LED-Index → Taste: 1, 2, 3, 6, 5, 4, 7, 8, 9. Gesamthelligkeit so
  begrenzt, dass alle 9 zusammen hoechstens ca. 120 mA ziehen. Ohne
  Keypad (kein ACK vom MCP23017) werden keine LED-Daten gesendet.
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

### LEDs und Tastenfarbe

Vom Nutzer gewaehlt: Belegung anzeigen, Rueckmeldung geben, **Farbe pro
Taste am Geraet waehlbar**. Die Ausgestaltung darunter hat der Nutzer am
2026-12-09 bestaetigt, mit der Ergaenzung: die Farbe kommt zuerst **aus
dem Aegis-Icon, sonst aus dem Namen**; der Farbring ueberschreibt sie.

| Zustand | LED |
|---|---|
| Taste frei | aus |
| Taste belegt | leuchtet gedimmt in ihrer Farbe |
| Taste des gerade angezeigten Accounts | leuchtet hell in ihrer Farbe |
| Taste wird gehalten (300 ms … 1 s) | pulsiert |
| Display gedimmt / aus | LEDs gedimmt / aus (folgen dem Display-Timeout) |
| Menue, Info, Setup, kein Keypad | aus |

- **Palette:** Index 0 = Weiss, 1…12 = Farbtoene in 30°-Schritten
  (1 = Rot 0°, 5 = Gruen 120°, 9 = Blau 240°). Browser und Firmware
  benutzen dieselbe Zuordnung.
- **Farbe des Accounts (automatisch):**
  - *Aus dem Aegis-Icon.* Aegis speichert keine Farbe je Eintrag, aber
    ein Icon (`icon`, Base64, `icon_mime`). Die Import-Seite
    entschluesselt den Export ohnehin im Browser; dort wird das Icon auf
    eine kleine Zeichenflaeche gemalt und sein vorherrschender Farbton
    bestimmt: gezaehlt werden Pixel mit Alpha ≥ 128, Saettigung ≥ 0,25
    und Helligkeit ≥ 0,2 (HSV), jeweils im naechsten 30°-Farbton,
    gewichtet mit Saettigung × Helligkeit; der staerkste Farbton gewinnt.
    Sind weniger als 5 % der deckenden Pixel farbig (graues oder
    schwarz-weisses Icon) oder gibt es kein Icon, gilt „keine Farbe".
    Zum Dial geht nur die Zahl 1…12 als zusaetzlicher Parameter
    `color=` der otpauth-URI; das Icon verlaesst den Browser nicht.
  - *Sonst aus dem Namen.* Hat der Account keine Icon-Farbe, berechnet
    die Firmware einen festen Farbton aus dem Issuer (ohne
    Gross-/Kleinschreibung; ist er leer, aus dem Label): FNV-1a-Hash
    modulo 12. Das gilt auch fuer von Hand eingegebene URIs und fuer
    Accounts, die vor dieser Funktion importiert wurden.
  - Die Icon-Farbe wird mit dem Account gespeichert (`color` in
    `accounts.json`, 0 = keine). Ein Import ohne `color` loescht eine
    vorhandene Icon-Farbe nicht. *(Entscheidung Claude.)*
- **Farbe der Taste:** automatisch die Farbe des belegten Accounts,
  solange der Nutzer sie nicht ueberschreibt.
- **Farbe ueberschreiben:** direkt nach dem Belegen (Meldung „Taste 5:
  GitHub") erscheint ein Farbring; Drehen wechselt durch „Auto", Weiss
  und die 12 Farbtoene, die LED der Taste zeigt die Farbe sofort; Klick
  aufs Display uebernimmt, 5 s ohne Eingabe uebernimmt ebenfalls. Der
  Ring startet bei der bisherigen Einstellung der Taste; wird die Taste
  mit einem anderen Account belegt als zuvor, startet er bei „Auto".
  Farbe spaeter aendern: Taste zuerst antippen (ihr Account wird
  angezeigt), dann 1 s lang halten; Belegung und Farbe bleiben, der
  Farbring oeffnet sich. (Lang halten, waehrend ein anderer Account
  angezeigt wird, verschiebt die Belegung dorthin und setzt die Farbe auf
  "Auto".) *(„Auto" als Ringposition:
  Entscheidung Claude, damit man von einer eigenen Farbe zurueckkommt.)*
- **Speichern:** Einstellung pro Taste in `Preferences` (Keys
  `kcol1`…`kcol9`): 255 = Auto (Vorgabe), 0…12 = fest gewaehlt.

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
- Native: Farbzuordnung (LED-Index ↔ Taste), Helligkeitsbegrenzung,
  LED-Zustand je Taste aus Belegung/aktuellem Account/Halten/Display;
  Farbe aus dem Namen (stabil, unabhaengig von Gross-/Kleinschreibung),
  wirksame Tastenfarbe (Ueberschreibung vor Icon-Farbe vor Namensfarbe);
  `color=` im URI-Parser; Merge behaelt die Icon-Farbe.
- Node (`node --test web/test/*.test.js`): Farbton aus Pixeln (Rot, Gruen,
  Blau, Orange, Grau → keine, transparente Pixel zaehlen nicht, Mehrheit
  gewinnt, weisses Logo auf farbigem Grund), `color=` in der URI.
- Im Browser (Import-Seite mit einem Export, der Icons enthaelt): Farben
  plausibel, Import ohne Icons funktioniert unveraendert.
- Am Dial: Hot-Plug, Tipp waehrend Slide-Animation, Wecken per Taste,
  LEDs (richtige Taste, Farbe, Dimmen mit dem Display).

### Geraetetest-Checkliste (nach Lieferung der Platine)

Nach Risiko geordnet.

1. Hot-Plug-Robustheit: bei gesetzten Belegungen Kabel A und B 10-20 Mal
   langsam und mit Wackeln neu stecken. Danach: Tasten 1-9 funktionieren,
   kein Raster/Ring erscheint von selbst, Belegung von Taste 1 unveraendert,
   das Display schaltet weiter per Timeout ab.
2. Tastenzuordnung: auf frischem Geraet jede Taste antippen, "Taste n frei"
   zeigt das richtige n (GPA0-6 = 1-7, GPB0-1 = 8-9). Zwei Tasten
   gleichzeitig: nur die erste zaehlt.
3. LEDs Grundfunktion: Daten auf GPIO 1 funktionieren (sonst Konstante auf 2
   aendern). Tasten 1-9 mit Accounts verschiedener Farbe belegen, Reihenfolge
   pruefen (Kette 1, 2, 3, 6, 5, 4, 7, 8, 9 loest die Firmware auf). Reines
   Rot zeigt Rot (GRB). Strom im unguenstigsten Fall messen (Weiss auf allen
   Tasten, eine hell angezeigt): maximal 120 mA.
4. LED-Zustand folgt der UI: freie Taste aus, belegte gedimmt, angezeigte
   hell, gehaltene pulsiert weich. Mit dem Display gedimmt bzw. aus; aus in
   Menue, Info und Setup. Nur Kabel A ziehen: LEDs werden dunkel.
   Mit den dunklen Kappen pruefen, ob belegte Tasten (25 %) und der
   gedimmte Zustand (halbiert) noch erkennbar sind; sonst die
   Helligkeitsstufen in `lib/keypad/key_leds` anheben (Strombegrenzung
   120 mA beachten).
5. Tipp-Zuverlaessigkeit: sehr kurze Tipper (~50 ms) waehrend der
   Slide-Animation und genau beim Sekunden-Neuzeichnen springen alle.
   Maximalen Abstand zwischen `keypadSample`-Aufrufen temporaer loggen:
   maximal 25 ms.
6. Ohne Keypad: Boot, Karussell, Slide, Menue und Dimmen/Aus fuehlen sich
   an wie auf main, Slide ist fluessig, kein Serial-Log-Spam,
   `keypadHwBegin`-NACK-Zeit maximal ~1,5 ms.
7. Abziehen waehrend des Haltens (Kabel A): keine Belegung, Raster schliesst,
   Keypad nach dem Wiedereinstecken innerhalb von 2 s wieder da.
8. Wecken: bei ausgeschaltetem Display weckt ein Tipp und springt; ebenso
   gedimmt. Dreh- und Klick-Wecken werden weiter verschluckt.
9. Halten und Farbring: Loslassen bei ~500 ms springt. 1 s halten: Doppelpiep
   (auch bei ausgeschaltetem Buzzer), dann der Ring. Drehen bewegt Ring und
   LED live. Klick speichert und oeffnet nicht das Menue. 5-s-Timeout
   speichert. Andere Taste schliesst den Ring und springt. "Auto" kehrt zur
   Account-Farbe zurueck. Die Farbe ueberlebt einen Neustart. Neu belegen
   mit anderem Account startet den Ring bei "Auto". Der Encoder scrollt
   keine Accounts, solange Raster oder Ring offen sind. "lang druecken zum
   Belegen" passt auf das runde Display.
10. Import: Aegis-Export mit Icons in Chrome und Firefox (PNG- und
    SVG-Icons) erneut importieren. Belegungen treffen nach Umsortieren oder
    Umbenennen dieselben Accounts. Geloeschter Account macht seine Taste
    frei (LED aus). Icon-Farben plausibel, Export ohne Icons importiert wie
    zuvor.
11. Dauertest: etwa eine Stunde mit wiederholtem Halten/Pulsieren (und
    einmal aktivem Setup-AP): Heap stabil, keine RMT-Fehler, Dauer von
    `keypadLedsShow` gemessen, Perioden-Piep weiter in Ordnung neben
    LED-Sendungen.

## Offen fuer den Umsetzer

- Exakte Masse von Dial (Halterung, Port-Lage) am Geraet messen.
- Neigungswinkel und Gehaeuse-Optik innerhalb der obigen Vorgaben.
- Darstellung des 3×3-Rasters auf dem runden Display.
- Footprint-Quelle fuer die Hot-Swap-Sockel, Platinenfertiger und die
  Quellen der „offen"-Teile.
