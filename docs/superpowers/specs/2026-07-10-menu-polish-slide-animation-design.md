# 2fa-dial — Menü-Politur & sichtbare Slide-Animation — Design

Datum: 2026-07-10 · Status: vom Nutzer freigegeben

## Ziel

Zwei kosmetische Verbesserungen der Geräte-UI:

1. **Menü:** Der Doppelpunkt in Einträgen wie „Buzzer: aus" klebt am
   vorangehenden Buchstaben (die GFX-Fonts FreeSans/FreeSansBold haben beim
   Doppelpunkt fast kein linkes Vorlager). Außerdem soll das Menü insgesamt
   hübscher werden.
2. **Code-Wechsel:** Die Slide-Animation beim Umschalten zwischen Accounts
   (6 lineare Schritte ohne Frame-Pacing, gesamt ~150 ms) ist kaum sichtbar
   und soll deutlicher werden.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Doppelpunkt | Entfällt komplett; Label und Wert werden getrennt gezeichnet |
| Wert-Farbe | Orange `0xf39c12` (passt zum Gehäuse); `0x7a4e09` (~50 %) wenn nicht selektiert |
| Auswahl-Hervorhebung | Pill (voll gerundetes Rechteck) in `0x2a2a2a` hinter der Zeile |
| Zeilenraster | Unverändert: 6 Zeilen, y = 50 + i·28 |
| Animation | Zeitbasiert, 300 ms, Ease-Out-Cubic statt 6 fixer Schritte |
| Easing | Pure Helper-Funktion, nativ testbar |

## Komponenten

### 1. Menü-Rendering (`menuTick` in `src/ui.cpp`)

- Einträge mit Wert (Buzzer, Dimmen, Aus) bestehen aus Label und Wert,
  getrennt durch eine feste Lücke (~10 px), ohne Doppelpunkt.
- Zentrierung: Gesamtbreite = `textWidth(label) + Lücke + textWidth(wert)`,
  der Block wird um die Bildschirmmitte (x = 120) zentriert, Label und Wert
  einzeln mit linkem Datum gezeichnet.
- Farben:
  - Label: Weiß (selektiert) / Grau `0x777777` (nicht selektiert) — wie
    bisher.
  - Wert: Orange `0xf39c12` (selektiert) / gedimmtes Orange `0x7a4e09`
    (nicht selektiert).
- Pill hinter der selektierten Zeile: `fillRoundRect` in `0x2a2a2a`,
  Breite = Textbreite + Padding, Höhe ~26 px, Radius = halbe Höhe. Wird vor
  dem Text gezeichnet.
- Einträge ohne Wert (Setup starten, Info, Zurueck) bleiben einteilig
  zentriert, bekommen aber ebenfalls die Pill, wenn selektiert.
- `lastDrawn`-Schlüssel-Logik bleibt unverändert.

### 2. Slide-Animation (`slideTo` in `src/ui.cpp`)

- Zeitbasierte Schleife statt 6 fixer Schritte: Dauer 300 ms.
- Pro Frame: `t = elapsed / 300` (geklemmt auf 1.0), Ease-Out-Cubic
  `p = 1 − (1 − t)³`, Offset = `dir · 240 · p`. Nach Ablauf wird der
  Endzustand (Offset 240) exakt gezeichnet.
- Kein künstliches Delay: `pushSprite` braucht ~25–30 ms pro Frame, dadurch
  ergeben sich ~10–12 Frames von selbst. Die Animation ist damit
  framerate-unabhängig.
- Die Easing-Funktion wird als pure Funktion (kein Arduino-Include)
  herausgezogen, z. B. `float easeOutCubic(float t)` in einem kleinen
  Header, damit sie nativ testbar ist.

## Fehlerfälle

Keine neuen — beide Änderungen sind reine Darstellung ohne State- oder
Persistenz-Änderungen.

## Tests

- Native Tests für `easeOutCubic`: Randwerte t=0 → 0, t=1 → 1, Monotonie,
  Klemmen außerhalb [0, 1].
- Menü-Layout und Animation werden am Gerät visuell verifiziert (Foto-Check
  wie bisher).
