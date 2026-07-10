# 2fa-dial — Duplikatserkennung beim Import — Design

Datum: 2026-07-10 · Status: vom Nutzer freigegeben

## Ziel

Ein erneuter Aegis-Import (oder otpauth-Import) haengt heute alle Eintraege
nochmal an (`handleAdd` in `src/setup_portal.cpp` macht nur `push_back`) —
nach einem Re-Import ist jeder Account doppelt da. Der Import soll vorhandene
Accounts erkennen und aktualisieren statt duplizieren.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Match-Logik | Zweistufig: erst Secret, dann Issuer+Label (siehe unten) |
| Secret-Vergleich | Ueber dekodierte Base32-Bytes (robust gegen Case/Padding) |
| Bei Treffer | Eintrag wird komplett mit dem Import-Eintrag ueberschrieben („Aegis ist Master") |
| Bestands-Duplikate | Werden NICHT automatisch bereinigt; nur manuell im Portal loeschbar |
| Ort der Logik | Pure Funktion in `lib/accounts`, nativ testbar |
| Speichern | Nur wenn sich etwas geaendert hat (Flash-Schonung) |

## Match-Logik (pro Import-Eintrag, in dieser Reihenfolge)

1. **Secret-Match:** erster Bestandseintrag, dessen dekodierte Secret-Bytes
   (`base32Decode`) identisch sind. Deckt Umbenennungen in Aegis ab — der
   Name wird aktualisiert.
2. **Name-Match** (nur wenn kein Secret-Match): erster Bestandseintrag mit
   exakt gleichem Issuer UND Label (case-sensitiver String-Vergleich).
   Deckt neu eingerichtete 2FA beim selben Dienst ab — das Secret wird
   aktualisiert. Sind Issuer UND Label beide leer, findet kein Name-Match
   statt (sonst wuerden anonyme Eintraege faelschlich kollidieren).
3. **Treffer:** Bestandseintrag wird an seiner Position komplett ersetzt
   (Issuer, Label, Secret, Periode, Digits). Zaehlt als `updated`, wenn sich
   mindestens ein Feld unterscheidet, sonst als `unchanged`.
4. **Kein Treffer:** anhaengen, zaehlt als `added`.

Da die Import-Eintraege sequenziell gegen die (dabei mutierende) Liste
gemergt werden, dedupliziert das auch innerhalb eines Import-Batches:
taucht dasselbe Secret zweimal in einer Datei auf, aktualisiert der zweite
Eintrag den ersten.

Bestands-Duplikate: Bei (A, A) im Bestand und Import von A′ wird nur das
erste A aktualisiert; das zweite bleibt unangetastet.

## Komponenten

### 1. `lib/accounts/account_merge.h` / `.cpp`

```cpp
struct MergeStats { int added = 0; int updated = 0; int unchanged = 0; };
MergeStats mergeAccounts(std::vector<Account>& existing,
                         const std::vector<Account>& incoming);
```

Kein Arduino-Include; nutzt `base32Decode` aus `lib/totp` (bereits
Dependency von `lib/accounts` via Parser). Eintraege, deren Secret nicht
dekodierbar ist, matchen nie ueber Stufe 1 (kommt praktisch nicht vor —
der Parser validiert Base32 vor dem Speichern).

### 2. Integration in `handleAdd` (`src/setup_portal.cpp`)

Die `push_back`-Schleife wird durch `mergeAccounts` ersetzt.
`storeSave` nur bei `added + updated > 0`. Portal-Meldung:
`"<added> neu, <updated> aktualisiert, <unchanged> unveraendert"`.
Die atomare Validierung davor (eine ungueltige Zeile → nichts importiert)
bleibt unveraendert.

## Fehlerfaelle

Keine neuen — die Funktion ist pur, der Endpoint behaelt sein
Fehlerverhalten (Parse-Fehler → Abbruch ohne Aenderung).

## Tests

Native Suite `test/test_account_merge/`:

- Neues Secret + neuer Name → angehaengt (`added`).
- Secret-Match mit Case-/Padding-Variante des Base32-Strings → Name wird
  aktualisiert (`updated`), kein neuer Eintrag.
- Secret-Match ohne Feldabweichung → `unchanged`, Liste identisch.
- Name-Match (gleicher Issuer+Label, anderes Secret) → Secret aktualisiert.
- Issuer und Label beide leer → nie Name-Match (zwei anonyme Eintraege mit
  verschiedenen Secrets koexistieren).
- Gleiches Secret zweimal im selben Batch → nur ein Eintrag.
- Bestand (A, A), Import A′ → erstes A aktualisiert, zweites bleibt,
  Laenge unveraendert.
- Gemischter Batch → korrekte Zaehler in `MergeStats`.

Die Portal-Anbindung (Meldungstext, Speichern-nur-bei-Aenderung) wird am
Geraet bzw. per Code-Review verifiziert.
