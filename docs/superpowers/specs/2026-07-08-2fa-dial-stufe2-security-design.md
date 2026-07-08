# 2fa-dial — Stufe 2: Sicherheit — Design

Datum: 2026-07-08 · Status: vom Nutzer freigegeben

Baut auf Stufe 1 auf (`2026-07-08-2fa-dial-design.md`). Stufe 1 speichert Secrets
unverschlüsselt auf LittleFS und importiert Accounts über einen
**unverschlüsselten** Aegis-Export-Upload. Diese Stufe härtet diese Schwachstellen
und ergänzt eine Gerätesperre.

## Bedrohungsmodell

Vom Nutzer priorisiert:

1. **Keine Klartext-Datei auf dem Handy** — es soll gar kein unverschlüsselter
   Aegis-Export mehr entstehen (Datei, die herumliegt oder ins Cloud-Backup
   wandert).
2. **Flash-Dump nutzlos machen** — wer das Gerät stiehlt und per USB
   (`esptool read_flash`) den Flash ausliest, darf keine Seeds bekommen.

Bewusst **nicht** in Scope (Nutzer-Entscheidung):

- **Mitlesen beim Transfer** — der WPA2-SoftAP verschlüsselt die Luftstrecke;
  HTTP darin bleibt Klartext, das ist akzeptiert (einmaliges lokales Setup). Der
  Zugang wird zusätzlich über ein **zufälliges AP-Passwort** verengt (Teil A).
- **Blick aufs Display (dauerhaft)** — ein laufendes, entsperrtes Gerät im
  Normalbetrieb darf Codes zeigen; eine *dauernde* Idle-Sperre ist nicht
  gefordert. Der Teilfall „gestohlenes Gerät verliert Strom" wird über die
  **Kaltstart-PIN** (Teil C) abgedeckt.

## Warum nicht am Gerät entschlüsseln (verworfene Option)

Aegis verschlüsselt den Vault mit **scrypt (N=32768, r=8, p=1)** + AES-256-GCM.
scrypt-Speicherbedarf ≈ `128·r·N` ≈ **32 MiB**. Der M5Dial (StampS3) hat **512 KB
SRAM, kein PSRAM** (nicht nachrüstbar), und selbst das ESP32-S3-Maximum (8 MB
PSRAM) reicht nicht. scrypts Speicherhärte ist Absicht; die Parameter stehen fix
im Export. → On-Device-Entschlüsselung eines echten Aegis-Vaults ist auf dieser
Hardware **unmöglich**. Deshalb läuft die schwere KDF dort, wo genug RAM ist: im
Browser des Handys.

## Architektur

Drei unabhängige Teile. Teil A ist reine Software (reversibel, testbar), Teil B
ist eine irreversible Geräte-/Build-Konfiguration, Teil C eine Gerätesperre mit
hardwarefreiem, nativ testbarem Kern.

### Teil A — Provisioning ohne Klartext-Datei

Das bestehende `SetupPortal`/`PortalHtml`-Modul wird umgebaut. Die
Entschlüsselung wandert in den Browser; das Gerät bekommt nur noch fertige
Secrets.

**Ablauf:**

1. Der SoftAP hat **kein Internet** → die Setup-Seite muss **komplett
   self-contained** sein: HTML + JS + scrypt-Implementierung **inline** aus dem
   Firmware-Flash ausgeliefert, kein CDN.
2. Nutzer wählt seinen **verschlüsselten** Aegis-Export (Datei bleibt
   verschlüsselt) und gibt sein **Aegis-Passwort** ein.
3. Der Browser entschlüsselt lokal:
   - Passwort-Slot (`type = 1`) aus `header.slots` wählen. Gibt es nur
     Biometrie-Slots (`type = 2`), Fehler „kein Passwort-Slot".
   - `slotKey = scrypt(passwort, slot.salt, slot.n, slot.r, slot.p, 32)`.
   - Master-Key = AES-256-GCM-Entschlüsselung von `slot.key`
     (Nonce/Tag aus `slot.key_params`) mit `slotKey`.
   - Vault-Inhalt = AES-256-GCM-Entschlüsselung von Base64(`db`)
     (Nonce/Tag aus `header.params`) mit dem Master-Key.
   - AES-256-GCM über **WebCrypto** (`crypto.subtle`); scrypt über eine kleine,
     eingebettete JS-/wasm-Bibliothek (WebCrypto kann kein scrypt).
4. Aus `entries[]` werden `totp`/SHA1-Einträge zu Secrets; andere (HOTP, Steam,
   SHA256/512) werden übersprungen (wie der Stufe-1-Aegis-Parser).
5. Nur die fertigen Secrets werden per POST ans Dial geschickt (über WPA2) und
   dort wie gehabt gespeichert. Der Import bleibt **atomar**.

**Falsches Passwort** ⇒ GCM-Tag-Prüfung schlägt fehl ⇒ klare Fehlermeldung im
Browser, es wird **nichts** gesendet.

Der bisherige **Klartext-JSON-Upload entfällt**. Das **otpauth-URI-Textfeld
bleibt** als manuelle Alternative (unverändert).

**AP-Härtung:** Der SoftAP nutzt **kein festes Passwort mehr** (bisher
hartkodiert `dial-setup`). Bei jedem Setup-Start erzeugt das Gerät per
Hardware-RNG (`esp_random`) ein **frisches Zufallspasswort** und zeigt es auf dem
Setup-Schirm an. Nur wer physisch aufs Display schaut, kann dem AP beitreten —
„Vertrauen kommt vom Display". Das Passwort wird **nicht persistiert** (jede
Sitzung neu). Länge/Alphabet werden im Plan festgelegt (Lesbarkeit auf dem runden
Display vs. Entropie; eindeutiges Alphabet ohne 0/O/1/l/I).

### Teil B — Verschlüsselte Speicherung (Flash Encryption, Dev-Modus)

ESP32-S3 **Flash Encryption im Development-Modus**: ein 256-bit-Schlüssel wird
beim ersten Boot vom Chip erzeugt, in einen **read-protected eFuse** gebrannt und
nie von Software gelesen. Der Flash-Controller ver-/entschlüsselt transparent.

- **Was verschlüsselt wird (partitionsweise):**
  - Bootloader + Partition-Table + App-Partitionen → automatisch.
  - **`littlefs`-Datenpartition** → nur mit `encrypted`-Flag in einer eigenen
    `partitions.csv`. Deckt `accounts.json` ab.
  - **NVS** (WLAN-Daten, PIN-Hash) → über separate **NVS-Encryption** mit
    Schlüssel in der `nvs_keys`-Partition (die wiederum flash-verschlüsselt ist).
- **Effekt:** `esptool read_flash` liefert nur **Ciphertext**. `pio run -t
  upload` bleibt im Dev-Modus möglich (Chip re-verschlüsselt beim Flashen).
- **Bewusst Dev- statt Release-Modus:** Dev deckt den Threat („Dieb macht
  `read_flash`") vollständig ab und lässt normales USB-Flashen zu. Release
  (irreversibler Lockdown, Updates nur noch per OTA) ist erst zum „Versiegeln"
  gedacht — nicht während der Entwicklung.

### Teil C — Gerätesperre: PIN nach Kaltstart

Ergänzt Flash Encryption (at rest) um Schutz **in Benutzung nach Stromverlust**:
ein gestohlenes Gerät zeigt nach dem nächsten Kaltstart keine Codes mehr.

- **Wann:** bei **jedem Kaltstart** (Power-on/Reset). Da das Dial normalerweise
  durchgehend versorgt ist, wird die PIN im Alltag selten verlangt.
- **Eingabe:** über den Drehring — Ziffer drehen, Klick bestätigt, 4 Stellen.
- **UI-Sperre:** die PIN blockiert nur die Anzeige; die Firmware entschlüsselt
  intern weiter (eFuse-Key). Gespeichert wird **kein Klartext**, sondern ein
  **PBKDF2-HMAC-SHA1**-Hash (viele Iterationen) mit Zufalls-Salt. HMAC-SHA1 wird
  aus der bestehenden `lib/totp` wiederverwendet.
- **Speicherort:** Hash + Salt im **NVS-verschlüsselten** Speicher.
- **Brute-Force-Bremse:** nach mehreren Fehlversuchen wachsende Verzögerung.
- **Opt-in:** PIN wird im Setup (oder bei Erststart) gesetzt; ohne gesetzte PIN
  bootet das Gerät wie bisher direkt ins Karussell.
- **Hardwarefreier Kern:** `pinHash(pin, salt)` / `pinVerify(...)` in `lib/`,
  **nativ testbar** gegen PBKDF2-Vektoren (RFC 6070). Rotary-Eingabe und
  NVS-Zugriff liegen in `src/`.

**Restlücken (ehrlich):**

- Ein *laufendes, bereits entsperrtes* Gerät, das nie stromlos wird, zeigt weiter
  Codes (wie ein schon entsperrtes Handy). Gegenmittel wäre eine Idle-Auto-Sperre
  — bewusst nicht gefordert.
- Da der **Dev-Modus USB-Reflashen erlaubt**, ist die UI-PIN durch Neu-Flashen
  umgehbar (derselbe Angreifer-Grenzfall wie beim Flash-Encryption-Dev-Modus).
  Für den casual-Dieb-Threat ausreichend; echter Bypass-Schutz käme erst mit
  Release-Modus + Secure Boot. Dieser Weg ist zugleich die **PIN-Reset-Option**
  für den legitimen Besitzer (Accounts überstehen ein App-Reflash im Dev-Modus).

## Fehlerfälle

| Situation | Verhalten |
|---|---|
| Falsches Aegis-Passwort | GCM-Tag-Fehler → Meldung im Browser, nichts gesendet |
| Vault hat nur Biometrie-Slots | Meldung „kein Passwort-Slot", kein Import |
| Kaputtes / kein Vault-JSON | Meldung im Browser, kein Import |
| Nicht-`totp`/Nicht-SHA1-Eintrag | wird übersprungen (Rest wird importiert) |
| Erststart nach Flash-Encryption-Aktivierung | Gerät verschlüsselt den Flash (ein zusätzlicher Reboot, dauert kurz) — im README festhalten |
| Fehlkonfiguration Flash Encryption | Brick-Risiko → vorher Spike + kein Release-Bit, im Plan abgesichert |
| Falsche PIN am Kaltstart | Zugriff verweigert, wachsende Verzögerung; kein Karussell ohne korrekte PIN |
| PIN vergessen | Reset nur über USB-Reflash (Dev-Modus); Accounts bleiben erhalten — im README dokumentieren |

## Testen

- **Teil A (JS-Entschlüsselung):** eigenständig testbar. Ein **Dummy-Test-Vault**
  (mit RFC-/Dummy-Secret und bekanntem Dummy-Passwort) wird eingecheckt; ein
  **Node-Test** (Node kann WebCrypto) entschlüsselt ihn und prüft die
  erwarteten Secrets. **Kein echtes Secret, kein echtes Passwort** im Repo.
  Dies ist eine **neue Test-Oberfläche** neben dem bestehenden PlatformIO-
  `native`-Env (das C++-only bleibt).
- **Teil A (Gerät):** POST-Handler unverändert → bestehendes Verhalten;
  End-to-End-Import einmal manuell am Gerät. Zufälliges AP-Passwort: Anzeige und
  Beitritt manuell prüfen.
- **Teil B (nur Gerät, manuell):** `esptool read_flash` zeigt Ciphertext;
  Accounts überstehen Reboot; `pio run -t upload` funktioniert weiterhin.
- **Teil C (PIN):** `pinHash`/`pinVerify` **nativ** gegen PBKDF2-Vektoren
  (RFC 6070); Rotary-Eingabe, Lockout-Verzögerung und NVS-Persistenz manuell am
  Gerät.

## Meilensteine

Reihenfolge: erst Teil A (reversibel, testbar, löst die Headline), dann Teil B
(irreversibler eFuse-Schritt), dann Teil C (Gerätesperre).

1. **S2-M1** Portal-Umbau: verschlüsselte-Vault-Entschlüsselung im Browser
   (self-contained Seite), Klartext-Upload entfernen, otpauth-Textfeld behalten,
   **zufälliges SoftAP-Passwort je Sitzung** (on-screen) statt `dial-setup`.
2. **S2-M2** Node-Test der JS-Entschlüsselung gegen den Dummy-Vault (Dummy-Vektor
   inkl. erwarteter Secrets).
3. **S2-M3** Flash-Encryption-Spike: verifizieren, wie Flash Encryption unter
   Arduino/PlatformIO auf dem Dial praktisch aktiviert wird — **bevor** etwas
   Irreversibles passiert.
4. **S2-M4** Flash Encryption (Dev) + NVS-Encryption + `littlefs` als `encrypted`
   scharf schalten; Geräteverifikation (Ciphertext-Dump, Reboot, Upload).
5. **S2-M5** Gerätesperre: `lib/`-PIN-Kern (nativ, RFC 6070) + Rotary-Eingabe,
   Lockout, NVS-Persistenz, Kaltstart-Gate, PIN-Setzen im Setup.

## Bewusst NICHT in diesem Design (YAGNI / spätere Stufe)

- **Dauernde Idle-Display-Sperre** und **RFID-Entsperrung** — die Kaltstart-PIN
  (Teil C) deckt den priorisierten Fall ab.
- **PIN in den Schlüssel mischen** — Teil C nutzt eine UI-Sperre; die
  krypto-mischende Variante ist mögliche spätere Härtung.
- **HTTPS / TLS auf dem Setup-Portal** — ohne Hostname/CA nur self-signed
  (Browser-Warnung, keine Authentifizierung); schützt nur gegen einen bereits im
  WPA2-Netz befindlichen Angreifer, und das Aegis-Passwort verlässt den Browser
  ohnehin nie. Kosten (eingebetteter Private Key, langsamer Handshake) > Nutzen.
  Statt TLS wird der Zugang über das **zufällige AP-Passwort** verengt (Teil A).
- Release-Modus / Secure Boot / signierte OTA (erst zum „Versiegeln"; erst damit
  wäre auch die UI-PIN gegen Reflash-Bypass echt geschützt).
- On-Device-Entschlüsselung eines Aegis-Vaults (Hardware-unmöglich, s. o.).
- SHA256/512-TOTP, Steam-Guard.

## Offene Detailfragen für den Implementierungsplan

- **scrypt-Lib im Browser:** welche kleine, vertrauenswürdige JS-/wasm-scrypt
  einbetten (Größe vs. Wartbarkeit; z. B. scrypt-js oder @noble/hashes).
- **PlatformIO + Flash Encryption:** genauer Aktivierungsweg (pioarduino /
  ESP-IDF-als-Component / manuelles esptool-Setup + eigene sdkconfig) — im
  S2-M3-Spike verifizieren.
- **Node-Test-Setup:** minimaler Node-Testrunner (`node:test`) als neue
  Dev-Abhängigkeit nur für den JS-Krypto-Test.
- **PIN-Format & KDF-Iterationen:** Stellenzahl (Default 4) und
  PBKDF2-Iterationszahl (Boot-Latenz vs. Bremse) festlegen.
- **AP-Passwort:** Länge/Alphabet (Lesbarkeit vs. Entropie) festlegen.

## Sicherheits-Leitplanken (bleiben in Kraft)

- **Niemals echte Secrets** in Code, Tests oder Commits — nur RFC-/Dummy-Werte.
- **WLAN-Zugangsdaten niemals committen.**
- Der Aegis-Test-Vault im Repo enthält ausschließlich Dummy-Secret + Dummy-
  Passwort.
- Die **PIN** wird nur als gesalzener PBKDF2-Hash gespeichert, nie im Klartext;
  im Repo/Tests nur Dummy-PINs.

## Verweise

- Stufe-1-Design: `docs/superpowers/specs/2026-07-08-2fa-dial-design.md`
- Aegis-Vault-Format: https://github.com/beemdevelopment/Aegis/blob/master/docs/vault.md
- ESP32-S3 Flash Encryption (Espressif-Doku)
- arduino-esp32 Update/OTA: https://github.com/espressif/arduino-esp32/blob/master/libraries/Update/README.md
- PBKDF2-Testvektoren: RFC 6070
