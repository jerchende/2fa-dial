# 2fa-dial Stufe 2 · Teil A — Provisioning ohne Klartext-Datei — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Der Aegis-Import läuft ohne unverschlüsselte Datei — der verschlüsselte Vault wird im Browser (auf dem Handy) entschlüsselt, nur die fertigen otpauth-URIs gehen ans Dial; zusätzlich nutzt der Setup-AP ein zufälliges, on-screen angezeigtes Passwort statt des hartkodierten `dial-setup`.

**Architecture:** Die schwere scrypt-KDF + AES-256-GCM-Entschlüsselung passiert im Browser (WebCrypto + vendored scrypt-js), weil der ESP dafür zu wenig RAM hat. Der Browser baut aus den entschlüsselten Aegis-Einträgen otpauth-URIs und postet sie an den **bestehenden** `/add`-Endpunkt — die Geräteseite braucht keinen neuen Handler, nur Aufräumen (alter `/aegis`-Klartext-Upload raus) und ein zufälliges AP-Passwort. Die Browser-Krypto liegt als eigenständiges JS-Modul (`web/aegis-decrypt.js`) vor, ist per Node-Test abgedeckt und wird durch einen Generator (`web/build-portal.mjs`) in `src/portal_html.h` eingebettet — eine Quelle der Wahrheit.

**Tech Stack:** C++17 (PlatformIO, Arduino/ESP32-S3 + native/Unity), Vanilla JS + WebCrypto (`crypto.subtle`, AES-256-GCM), vendored scrypt-js (Browser), Node ≥ 20 (`node:test`, `node:crypto` für Fixture + Test), ArduinoJson (unverändert).

## Global Constraints

- **Niemals echte Secrets oder Passwörter** in Code, Tests, Fixtures oder Commits — ausschließlich RFC-/Dummy-Werte. Der Test-Vault enthält nur ein Dummy-Secret + Dummy-Passwort.
- **WLAN-Zugangsdaten niemals committen.**
- **Commits:** Angular-Stil, kein Ticket (privates Repo ohne Tickets), **kein** Claude/Anthropic-Co-Author-Trailer. Erlaubte Typen: `feat`, `fix`, `refactor`, `docs`, `test`, `chore`.
- **Kernlogik hardwarefrei in `lib/`** (C++17 + ArduinoJson), Geräte-Code in `src/`.
- **Geräte-Checks liegen beim Nutzer:** Ich verifiziere native Tests (`pio test -e native`) und JS-Tests (`node --test`) und mache Compile-Checks (`pio run -e m5dial`, **kein** Upload). Flashen + Sichtprüfung übernimmt der Nutzer.
- **Node ≥ 20** vorausgesetzt (globales `crypto.subtle`, `atob`, eingebautes `node:crypto`-scrypt).
- Pro Task committen.

## Voraussetzungen (einmalig)

- PlatformIO (`pio`) verfügbar (wie in Stufe 1).
- Node ≥ 20 (`node --version`).
- Einmaliger Internetzugang, um scrypt-js zu vendoren (Task 3).

## File Structure

**Neu:**
- `lib/ap_password/ap_password.h` / `.cpp` — hardwarefreier Generator: Zufallsbytes → AP-Passwort aus eindeutigem Alphabet. Native testbar.
- `test/test_ap_password/test_ap_password.cpp` — Unity-Test dafür.
- `web/aegis-decrypt.js` — Browser/Node-Modul: Aegis-Vault entschlüsseln → otpauth-URIs. Einzige Quelle der Krypto-Logik.
- `web/test/make-fixture.mjs` — erzeugt den Dummy-Test-Vault (Node-`crypto`, unabhängig von der Decrypt-Logik → echte Kreuzvalidierung).
- `web/test/dummy-vault.json` — generierte Fixture (Dummy-Secret + Dummy-Passwort), eingecheckt.
- `web/test/aegis-decrypt.test.js` — `node:test`, entschlüsselt die Fixture, prüft URIs + Fehlerfall.
- `web/vendor/scrypt.js` — vendored scrypt-js (nur Browser).
- `web/portal.html` — HTML-Vorlage (Quelle der Wahrheit) mit Injektionsmarkern + `%LIST%`.
- `web/build-portal.mjs` — Generator: Vorlage + JS → `src/portal_html.h`.
- `web/README.md` — kurze Notiz, wie `src/portal_html.h` regeneriert wird.

**Geändert:**
- `src/portal_html.h` — wird ab jetzt **generiert** (nicht mehr von Hand editiert).
- `src/setup_portal.cpp` — `/aegis`-Route + `handleAegis` entfernen; zufälliges AP-Passwort via `esp_fill_random` + `apPasswordFromBytes`.
- `README.md` — Setup-Abschnitt (verschlüsselter Vault-Import, zufälliges AP-Passwort).

**Unverändert (bewusst):** `src/setup_portal.h` (Signaturen bleiben), `handleAdd`/`parseOtpauthUri` (der Browser postet an `/add`), `handleWifi`, `handleDelete`, `src/main.cpp` (zeigt via `portalApPassword()` automatisch das neue Passwort).

---

### Task 1: AP-Passwort-Generator (hardwarefrei, TDD nativ)

**Files:**
- Create: `lib/ap_password/ap_password.h`
- Create: `lib/ap_password/ap_password.cpp`
- Test: `test/test_ap_password/test_ap_password.cpp`

**Interfaces:**
- Produces: `std::string apPasswordFromBytes(const uint8_t* bytes, size_t len);` — bildet jedes Byte über die unteren 5 Bit auf ein Zeichen eines 32-stelligen, eindeutigen Alphabets ab (`ABCDEFGHJKLMNPQRSTUVWXYZ23456789`, ohne I/O/0/1). Ergebnislänge = `len`. Wird in Task 4 von `src/setup_portal.cpp` mit `esp_fill_random`-Bytes aufgerufen.

- [ ] **Step 1: Failing test schreiben**

`test/test_ap_password/test_ap_password.cpp`:

```cpp
#include <unity.h>
#include <cstdint>
#include <cstring>
#include <string>
#include "ap_password.h"

void setUp() {}
void tearDown() {}

void test_maps_bytes_to_unambiguous_alphabet() {
    const uint8_t b[] = {0, 1, 2, 3, 4, 5, 6, 7};
    TEST_ASSERT_EQUAL_STRING("ABCDEFGH", apPasswordFromBytes(b, 8).c_str());
}

void test_only_low_5_bits_used_and_length() {
    // 0x20 & 0x1f = 0 -> 'A', 0x21 & 0x1f = 1 -> 'B', 0xff & 0x1f = 31 -> '9'
    const uint8_t b[] = {0x20, 0x21, 0xff};
    std::string s = apPasswordFromBytes(b, 3);
    TEST_ASSERT_EQUAL_UINT(3, (unsigned)s.size());
    TEST_ASSERT_EQUAL_STRING("AB9", s.c_str());
}

void test_no_ambiguous_chars() {
    uint8_t all[32];
    for (int i = 0; i < 32; i++) all[i] = (uint8_t)i;
    std::string s = apPasswordFromBytes(all, 32);
    TEST_ASSERT_EQUAL_UINT(32, (unsigned)s.size());
    TEST_ASSERT_NULL(strpbrk(s.c_str(), "IO01"));  // keine mehrdeutigen Zeichen
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_maps_bytes_to_unambiguous_alphabet);
    RUN_TEST(test_only_low_5_bits_used_and_length);
    RUN_TEST(test_no_ambiguous_chars);
    return UNITY_END();
}
```

- [ ] **Step 2: Header + leere Implementierung anlegen, damit gelinkt werden kann**

`lib/ap_password/ap_password.h`:

```cpp
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// Bildet Zufallsbytes auf ein AP-Passwort ab (eindeutiges Alphabet, len Zeichen).
std::string apPasswordFromBytes(const uint8_t* bytes, size_t len);
```

`lib/ap_password/ap_password.cpp` (zunächst bewusst falsch, damit der Test rot ist):

```cpp
#include "ap_password.h"

std::string apPasswordFromBytes(const uint8_t*, size_t) {
    return "";
}
```

- [ ] **Step 3: Test laufen lassen, Rot bestätigen**

Run: `pio test -e native -f test_ap_password`
Expected: FAIL (erwartet `"ABCDEFGH"`, bekommt `""`).

- [ ] **Step 4: Minimal implementieren**

`lib/ap_password/ap_password.cpp`:

```cpp
#include "ap_password.h"

namespace {
// 32 Zeichen, ohne I, O, 0, 1 (Verwechslungsgefahr auf dem runden Display).
constexpr char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
}

std::string apPasswordFromBytes(const uint8_t* bytes, size_t len) {
    std::string s;
    s.reserve(len);
    for (size_t i = 0; i < len; i++) {
        s += ALPHABET[bytes[i] & 0x1f];  // untere 5 Bit, biasfrei (256 / 32 = 8)
    }
    return s;
}
```

- [ ] **Step 5: Test laufen lassen, Grün bestätigen**

Run: `pio test -e native -f test_ap_password`
Expected: PASS (3 Tests). Zur Sicherheit die Gesamt-Suite: `pio test -e native` (bestehende Tests bleiben grün).

- [ ] **Step 6: Commit**

```bash
git add lib/ap_password/ap_password.h lib/ap_password/ap_password.cpp test/test_ap_password/test_ap_password.cpp
git commit -m "feat: add random softap password generator"
```

---

### Task 2: Aegis-Vault-Entschlüsselung im Browser (JS-Modul, TDD via Node)

**Files:**
- Create: `web/aegis-decrypt.js`
- Create: `web/test/make-fixture.mjs`
- Create: `web/test/dummy-vault.json` (generiert)
- Test: `web/test/aegis-decrypt.test.js`

**Interfaces:**
- Produces (global/`module.exports`):
  - `async function decryptAegisVault(vaultText, password, scryptFn) -> string[]` — parst den verschlüsselten Aegis-Vault-JSON-Text, leitet mit `scryptFn` den Slot-Key ab, entschlüsselt Master-Key + `db` (AES-256-GCM via `crypto.subtle`) und liefert ein Array von `otpauth://totp/...`-URIs (nur `type==='totp'` & `algo==='SHA1'` mit nicht-leerem Secret). Wirft bei nicht-verschlüsseltem Vault, fehlendem Passwort-Slot oder falschem Passwort (GCM-Tag-Fehler).
  - `function buildOtpauthUris(entries) -> string[]` — reine Abbildung Aegis-`entries[]` → otpauth-URIs.
  - `scryptFn`-Vertrag: `(passwordBytes: Uint8Array, saltBytes: Uint8Array, N, r, p, dkLen) -> Promise<Uint8Array>`.
- Consumes: nichts aus früheren Tasks. Task 3 bettet dieses Modul in `src/portal_html.h` ein.

- [ ] **Step 1: Fixture-Generator schreiben (unabhängige Krypto zur Kreuzvalidierung)**

`web/test/make-fixture.mjs` (ESM; nutzt Node-`crypto`/OpenSSL, NICHT die Decrypt-Logik):

```js
import { scryptSync, randomBytes, createCipheriv } from 'node:crypto';
import { writeFileSync } from 'node:fs';

// NUR Dummy-Werte — niemals echte Secrets/Passwörter.
const PASSWORD = 'dummy-password';
const N = 32768, r = 8, p = 1;

const content = {
  version: 2,
  entries: [
    { type: 'totp', uuid: '11111111-1111-1111-1111-111111111111',
      name: 'alice@example.com', issuer: 'ACME',
      info: { secret: 'JBSWY3DPEHPK3PXP', algo: 'SHA1', digits: 6, period: 30 } },
    // wird übersprungen (SHA256):
    { type: 'totp', uuid: '22222222-2222-2222-2222-222222222222',
      name: 'bob', issuer: 'Beispiel',
      info: { secret: 'GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ', algo: 'SHA256', digits: 6, period: 30 } },
    // wird übersprungen (steam):
    { type: 'steam', uuid: '33333333-3333-3333-3333-333333333333',
      name: 'steamacct', issuer: 'Steam',
      info: { secret: 'JBSWY3DPEHPK3PXP', algo: 'SHA1', digits: 5, period: 30 } },
  ],
};
const contentBytes = Buffer.from(JSON.stringify(content), 'utf8');

const masterKey = randomBytes(32);
const dbNonce = randomBytes(12);
const dbCipher = createCipheriv('aes-256-gcm', masterKey, dbNonce);
const db = Buffer.concat([dbCipher.update(contentBytes), dbCipher.final()]);
const dbTag = dbCipher.getAuthTag();

const salt = randomBytes(32);
const slotKey = scryptSync(Buffer.from(PASSWORD, 'utf8'), salt, 32, { N, r, p, maxmem: 128 * N * r * 2 });
const keyNonce = randomBytes(12);
const keyCipher = createCipheriv('aes-256-gcm', slotKey, keyNonce);
const encMaster = Buffer.concat([keyCipher.update(masterKey), keyCipher.final()]);
const keyTag = keyCipher.getAuthTag();

const vault = {
  version: 1,
  header: {
    slots: [{
      type: 1, uuid: 'aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa',
      key: encMaster.toString('hex'),
      key_params: { nonce: keyNonce.toString('hex'), tag: keyTag.toString('hex') },
      n: N, r, p, salt: salt.toString('hex'), repaired: false,
    }],
    params: { nonce: dbNonce.toString('hex'), tag: dbTag.toString('hex') },
  },
  db: db.toString('base64'),
};
writeFileSync(new URL('./dummy-vault.json', import.meta.url), JSON.stringify(vault, null, 2) + '\n');
console.log('web/test/dummy-vault.json geschrieben');
```

- [ ] **Step 2: Fixture generieren**

Run: `node web/test/make-fixture.mjs`
Expected: legt `web/test/dummy-vault.json` an (Ausgabe „… geschrieben"). Datei kurz sichten: `header.slots[0].type === 1`, `db` ist ein Base64-String.

- [ ] **Step 3: Failing test schreiben**

`web/test/aegis-decrypt.test.js` (CommonJS):

```js
const test = require('node:test');
const assert = require('node:assert');
const { readFileSync } = require('node:fs');
const { scryptSync } = require('node:crypto');
const { decryptAegisVault } = require('../aegis-decrypt.js');

const vaultText = readFileSync(__dirname + '/dummy-vault.json', 'utf8');

// Node-scrypt als scryptFn-Adapter (Browser injiziert scrypt-js).
const nodeScrypt = (pw, salt, N, r, p, dk) =>
  Promise.resolve(new Uint8Array(
    scryptSync(Buffer.from(pw), Buffer.from(salt), dk, { N, r, p, maxmem: 128 * N * r * 2 })));

test('entschluesselt Dummy-Vault, nur TOTP/SHA1 wird zu otpauth-URIs', async () => {
  const uris = await decryptAegisVault(vaultText, 'dummy-password', nodeScrypt);
  assert.deepStrictEqual(uris, [
    'otpauth://totp/ACME:alice%40example.com?secret=JBSWY3DPEHPK3PXP&algorithm=SHA1&digits=6&period=30&issuer=ACME',
  ]);
});

test('falsches Passwort wirft (GCM-Tag-Fehler)', async () => {
  await assert.rejects(() => decryptAegisVault(vaultText, 'falsch', nodeScrypt));
});
```

- [ ] **Step 4: Test laufen lassen, Rot bestätigen**

Run: `node --test web/test/`
Expected: FAIL — `Cannot find module '../aegis-decrypt.js'`.

- [ ] **Step 5: Modul implementieren**

`web/aegis-decrypt.js` (läuft in Browser und Node ≥ 20; `crypto.subtle`, `atob`, `TextEncoder` sind in beiden global):

```js
'use strict';

function hexToBytes(hex) {
  const out = new Uint8Array(hex.length / 2);
  for (let i = 0; i < out.length; i++) out[i] = parseInt(hex.substr(i * 2, 2), 16);
  return out;
}
function base64ToBytes(b64) {
  const bin = atob(b64);
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}
function concat(a, b) {
  const out = new Uint8Array(a.length + b.length);
  out.set(a, 0); out.set(b, a.length);
  return out;
}

async function aesGcmDecrypt(keyBytes, nonce, ciphertext, tag) {
  const key = await crypto.subtle.importKey('raw', keyBytes, 'AES-GCM', false, ['decrypt']);
  const pt = await crypto.subtle.decrypt({ name: 'AES-GCM', iv: nonce }, key, concat(ciphertext, tag));
  return new Uint8Array(pt);
}

function buildOtpauthUris(entries) {
  const uris = [];
  for (const e of entries || []) {
    if (e.type !== 'totp') continue;
    const info = e.info || {};
    if ((info.algo || 'SHA1') !== 'SHA1') continue;
    const secret = info.secret;
    if (!secret) continue;
    const issuer = e.issuer || '';
    const label = e.name || '';
    const path = issuer
      ? encodeURIComponent(issuer) + ':' + encodeURIComponent(label)
      : encodeURIComponent(label);
    const q = new URLSearchParams({
      secret,
      algorithm: 'SHA1',
      digits: String(info.digits || 6),
      period: String(info.period || 30),
    });
    if (issuer) q.set('issuer', issuer);
    uris.push('otpauth://totp/' + path + '?' + q.toString());
  }
  return uris;
}

async function decryptAegisVault(vaultText, password, scryptFn) {
  const vault = JSON.parse(vaultText);
  if (typeof vault.db !== 'string') {
    throw new Error('Vault ist nicht verschluesselt (db ist kein String)');
  }
  const slots = (vault.header && vault.header.slots) || [];
  const slot = slots.find(s => s.type === 1);
  if (!slot) throw new Error('kein Passwort-Slot im Vault');

  const pw = new TextEncoder().encode(password);
  const slotKey = await scryptFn(pw, hexToBytes(slot.salt), slot.n, slot.r, slot.p, 32);

  const masterKey = await aesGcmDecrypt(
    slotKey, hexToBytes(slot.key_params.nonce),
    hexToBytes(slot.key), hexToBytes(slot.key_params.tag));

  const contentBytes = await aesGcmDecrypt(
    masterKey, hexToBytes(vault.header.params.nonce),
    base64ToBytes(vault.db), hexToBytes(vault.header.params.tag));

  const content = JSON.parse(new TextDecoder().decode(contentBytes));
  return buildOtpauthUris(content.entries);
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = { decryptAegisVault, buildOtpauthUris };
}
if (typeof window !== 'undefined') {
  window.decryptAegisVault = decryptAegisVault;
  window.buildOtpauthUris = buildOtpauthUris;
}
```

- [ ] **Step 6: Test laufen lassen, Grün bestätigen**

Run: `node --test web/test/`
Expected: PASS (2 Tests).

- [ ] **Step 7: Commit**

```bash
git add web/aegis-decrypt.js web/test/make-fixture.mjs web/test/dummy-vault.json web/test/aegis-decrypt.test.js
git commit -m "feat: decrypt aegis vault to otpauth uris in browser js"
```

---

### Task 3: Setup-Seite bauen (Vorlage + Generator → `src/portal_html.h`)

**Files:**
- Create: `web/portal.html`
- Create: `web/vendor/scrypt.js` (vendored)
- Create: `web/build-portal.mjs`
- Create: `web/README.md`
- Modify: `src/portal_html.h` (regeneriert)

**Interfaces:**
- Consumes: `web/aegis-decrypt.js` (`window.decryptAegisVault`) aus Task 2; `window.scrypt` aus dem vendored scrypt-js.
- Produces: `src/portal_html.h` mit `static const char PORTAL_HTML[]`, das weiterhin `%LIST%` enthält (serverseitig ersetzt) und den verschlüsselten-Vault-Import-Flow bereitstellt, der otpauth-URIs an `/add` postet.

- [ ] **Step 1: scrypt-js vendoren**

Run:
```bash
mkdir -p web/vendor
curl -L https://unpkg.com/scrypt-js@3.0.1/scrypt.js -o web/vendor/scrypt.js
```
Erwartung: `web/vendor/scrypt.js` existiert und ist nicht leer.
Hinweis (kein Platzhalter, sondern Robustheits-Seam): Der Browser-Glue (Step 2) ruft scrypt entweder als globale Funktion `window.scrypt(...)` oder als `window.scrypt.scrypt(...)` auf und deckt damit beide UMD-Varianten ab. Weicht die vendored Datei ab, muss sie ein `scrypt(pwUint8, saltUint8, N, r, p, dkLen) -> Promise<Uint8Array>` bereitstellen. Diese eine Naht wird beim Geräte-Ende-zu-Ende-Test verifiziert (Node-Test nutzt bewusst Node-scrypt, nicht diese Datei).

- [ ] **Step 2: HTML-Vorlage schreiben**

`web/portal.html` (Marker `<!--SCRYPT-->` und `<!--AEGIS-->` werden vom Generator durch `<script>`-Blöcke ersetzt; `%LIST%` bleibt für den Server):

```html
<!doctype html>
<meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>2fa-dial Setup</title>
<style>
body{font-family:sans-serif;max-width:32rem;margin:2rem auto;padding:0 1rem}
textarea,input{width:100%;box-sizing:border-box;margin:.3rem 0}
button{margin:.3rem 0}
#vmsg{color:#b00}
</style>
<h1>2fa-dial</h1>
<h2>Accounts</h2>
%LIST%
<h3>otpauth-URIs hinzuf&uuml;gen (eine pro Zeile)</h3>
<form method=post action=/add>
<textarea name=uris rows=4 placeholder="otpauth://totp/..."></textarea>
<button>Importieren</button>
</form>
<h3>Aegis-Export importieren (verschl&uuml;sselt, .json)</h3>
<form method=post action=/add id=vf>
<input type=file id=vfile accept=.json>
<input type=password id=vpass placeholder="Aegis-Passwort">
<textarea name=uris id=vuris hidden></textarea>
<button>Entschl&uuml;sseln &amp; importieren</button>
<p id=vmsg></p>
</form>
<!--SCRYPT-->
<!--AEGIS-->
<script>
vf.onsubmit = async e => {
  if (vuris.value) return;            // schon befuellt -> echter POST an /add
  e.preventDefault();
  vmsg.textContent = 'Entschluessele…';
  try {
    if (!vfile.files[0]) throw new Error('keine Datei gewaehlt');
    const text = await vfile.files[0].text();
    const s = window.scrypt;
    const scryptFn = (pw, salt, N, r, p, dk) =>
      (typeof s === 'function' ? s : s.scrypt)(new Uint8Array(pw), new Uint8Array(salt), N, r, p, dk);
    const uris = await decryptAegisVault(text, vpass.value, scryptFn);
    if (!uris.length) throw new Error('keine TOTP-SHA1-Eintraege gefunden');
    vuris.value = uris.join('\n');
    vf.submit();
  } catch (err) { vmsg.textContent = 'Fehler: ' + err.message; }
};
</script>
<h2>WLAN (f&uuml;r die Uhrzeit per NTP)</h2>
<form method=post action=/wifi>
<input name=ssid placeholder=SSID>
<input name=pass type=password placeholder=Passwort>
<button>Speichern</button>
</form>
```

- [ ] **Step 3: Generator schreiben**

`web/build-portal.mjs`:

```js
import { readFileSync, writeFileSync } from 'node:fs';

const base = new URL('./', import.meta.url);
const html = readFileSync(new URL('portal.html', base), 'utf8');
const scrypt = readFileSync(new URL('vendor/scrypt.js', base), 'utf8');
const aegis = readFileSync(new URL('aegis-decrypt.js', base), 'utf8');

const page = html
  .replace('<!--SCRYPT-->', '<script>\n' + scrypt + '\n</script>')
  .replace('<!--AEGIS-->', '<script>\n' + aegis + '\n</script>');

const header =
  '#pragma once\n\n' +
  '// GENERIERT aus web/portal.html via web/build-portal.mjs - nicht von Hand editieren.\n' +
  '// Regenerieren: node web/build-portal.mjs\n' +
  '// %LIST% wird serverseitig durch Meldung + Account-Liste ersetzt.\n' +
  'static const char PORTAL_HTML[] = R"html(\n' + page + ')html";\n';

writeFileSync(new URL('../src/portal_html.h', base), header);
console.log('src/portal_html.h regeneriert');
```

- [ ] **Step 4: `web/README.md` schreiben**

```markdown
# web/ — Quelle der Setup-Seite

`src/portal_html.h` wird **generiert**, nicht von Hand editiert.

- `portal.html` — HTML-Vorlage (Marker `<!--SCRYPT-->`, `<!--AEGIS-->`, Server-`%LIST%`).
- `aegis-decrypt.js` — Aegis-Vault-Entschlüsselung (Browser + Node), per `web/test/` getestet.
- `vendor/scrypt.js` — vendored scrypt-js (nur Browser).
- `build-portal.mjs` — bettet JS in die Vorlage ein → `../src/portal_html.h`.

## Regenerieren
```
node web/build-portal.mjs
```

## Tests
```
node --test web/test/
```
```

- [ ] **Step 5: Generator laufen lassen**

Run: `node web/build-portal.mjs`
Expected: Ausgabe „src/portal_html.h regeneriert".

- [ ] **Step 6: Ergebnis verifizieren (Marker ersetzt, altes Klartext-Upload weg)**

Run: `grep -c "decryptAegisVault" src/portal_html.h && grep -c "action=/aegis" src/portal_html.h`
Expected: erste Zahl ≥ 1 (Modul eingebettet), zweite Zahl `0` (kein `/aegis`-Formular mehr). Zusätzlich sollte `grep -c "unverschl" src/portal_html.h` `0` liefern (kein „unverschlüsselt"-Hinweis mehr).

- [ ] **Step 7: Gerät-Compile-Check (kein Upload)**

Run: `pio run -e m5dial`
Expected: SUCCESS (die neue, größere HTML-Konstante kompiliert; `setup_portal.cpp` referenziert weiterhin `PORTAL_HTML`).

- [ ] **Step 8: Commit**

```bash
git add web/portal.html web/vendor/scrypt.js web/build-portal.mjs web/README.md src/portal_html.h
git commit -m "refactor: generate setup portal html with in-browser aegis decryption"
```

---

### Task 4: Geräte-Portal aufräumen + zufälliges AP-Passwort + README

**Files:**
- Modify: `src/setup_portal.cpp`
- Modify: `README.md`

**Interfaces:**
- Consumes: `apPasswordFromBytes(const uint8_t*, size_t)` aus Task 1; `esp_fill_random` aus dem ESP-IDF.
- Produces: unveränderte öffentliche Schnittstelle (`portalStart`/`portalLoop`/`portalStop`/`portalApPassword` bleiben); `portalApPassword()` liefert jetzt das je Sitzung zufällige Passwort. `main.cpp` bleibt unverändert (zeigt es via `uiShowSetupScreen`).

- [ ] **Step 1: `/aegis`-Route + `handleAegis` entfernen, AP-Passwort randomisieren**

In `src/setup_portal.cpp`:

Includes anpassen — `#include "aegis_parser.h"` entfernen, dafür ergänzen:
```cpp
#include <esp_random.h>
#include "ap_password.h"
```

Konstante ersetzen — statt `const char* AP_PASS = "dial-setup";`:
```cpp
std::string apPass;  // je Setup-Sitzung neu erzeugt
```

Die gesamte Funktion `handleAegis()` löschen (Block `void handleAegis() { ... }`).

In `portalStart(...)` die AP-Zeile und die Routen anpassen — `WiFi.softAP("2fa-dial", AP_PASS);` ersetzen durch:
```cpp
    uint8_t rnd[8];
    esp_fill_random(rnd, sizeof(rnd));
    apPass = apPasswordFromBytes(rnd, sizeof(rnd));
    WiFi.softAP("2fa-dial", apPass.c_str());
```
und die Zeile `server.on("/aegis", HTTP_POST, handleAegis);` **entfernen**.

`portalApPassword()` ersetzen durch:
```cpp
const char* portalApPassword() { return apPass.c_str(); }
```

- [ ] **Step 2: Gerät-Compile-Check (kein Upload)**

Run: `pio run -e m5dial`
Expected: SUCCESS. Kein Verweis mehr auf `handleAegis`/`aegis_parser`/`AP_PASS`.

- [ ] **Step 3: README aktualisieren**

In `README.md`, Abschnitt „Setup / Provisioning": die Passwort-Zeile und den Aegis-Punkt ersetzen.

Ersetze:
```markdown
- **Passwort:** `dial-setup`
```
durch:
```markdown
- **Passwort:** wird **auf dem Display angezeigt** (je Setup-Sitzung zufällig neu)
```

Ersetze den Aegis-Import-Punkt:
```markdown
3. **Aegis-Export** hochladen — **unverschlüsselt**, Format JSON (Aegis:
   Einstellungen → Import & Export → Export, Verschlüsselung aus). Nur `totp`-
   Einträge mit SHA1 werden übernommen; Steam/HOTP/andere Algorithmen werden
   übersprungen.
```
durch:
```markdown
3. **Aegis-Export** importieren — **verschlüsselt** (normaler Aegis-Export mit
   Passwort). Die Entschlüsselung läuft **im Browser deines Handys**; du gibst
   dein Aegis-Passwort auf der Setup-Seite ein, es verlässt das Handy nie. Nur
   die fertigen Codes gehen ans Dial. Nur `totp`-Einträge mit SHA1 werden
   übernommen; Steam/HOTP/andere Algorithmen werden übersprungen. (Die Setup-
   Seite ist self-contained — kein Internet nötig.)
```

- [ ] **Step 4: Commit**

```bash
git add src/setup_portal.cpp README.md
git commit -m "feat: replace plaintext aegis upload with random-ap browser import"
```

- [ ] **Step 5: Geräte-Verifikation (Nutzer)**

Vom Nutzer am Gerät zu prüfen (ich kann das nicht):
1. `pio run -e m5dial -t upload`, dann Menü → *Setup starten*.
2. Display zeigt ein **zufälliges** AP-Passwort (nicht `dial-setup`), bei erneutem Setup ein anderes.
3. Mit dem AP verbinden (Passwort vom Display), `http://192.168.4.1` öffnen.
4. Einen **verschlüsselten** Aegis-Export wählen, Aegis-Passwort eingeben, „Entschlüsseln & importieren" → Accounts erscheinen; Codes stimmen mit Aegis überein.
5. Falsches Passwort → Fehlermeldung im Browser, kein Import.
6. otpauth-Textfeld und WLAN-Formular funktionieren weiterhin.

---

## Self-Review

**Spec-Abdeckung (Teil A der Spec):**
- „Self-contained Setup-Seite, scrypt im Browser, nur Secrets ans Gerät" → Task 2 (Modul) + Task 3 (Einbettung, self-contained). ✓
- „Klartext-JSON-Upload entfällt, otpauth-Textfeld bleibt" → Task 3 (HTML ohne `/aegis`-Formular) + Task 4 (Route weg). ✓
- „Passwort-Slot wählen, Biometrie-Slot-Fehler, falsches Passwort → nichts gesendet" → Task 2 (`decryptAegisVault` wirft; Glue postet nichts). ✓
- „Nicht-totp/Nicht-SHA1 übersprungen" → Task 2 (`buildOtpauthUris`, Fixture deckt SHA256 + steam ab). ✓
- „Zufälliges AP-Passwort, on-screen, je Sitzung, nicht persistiert" → Task 1 (Generator) + Task 4 (`esp_fill_random` + `apPasswordFromBytes`, `main.cpp` zeigt es). ✓
- „Node-Test gegen Dummy-Vault, kein echtes Secret/Passwort" → Task 2. ✓
- „Import atomar" → unverändert (`handleAdd` bleibt). ✓

**Platzhalter-Scan:** kein TBD/TODO; alle Code-Schritte enthalten vollständigen Code. Der scrypt-js-Vendor-Schritt ist eine explizit benannte, geräteverifizierte Naht (kein Platzhalter — konkreter Befehl + Fallback-Vertrag).

**Typ-Konsistenz:** `apPasswordFromBytes(const uint8_t*, size_t)` identisch in Task 1 (Definition) und Task 4 (Aufruf). `decryptAegisVault(text, password, scryptFn) -> string[]` / `buildOtpauthUris(entries)` identisch in Task 2 (Definition), Test und Task 3 (Glue-Aufruf). `scryptFn`-Signatur konsistent zwischen Node-Adapter (Test) und Browser-Adapter (Glue). `portalApPassword()`-Signatur unverändert.

## Verweise

- Spec: `docs/superpowers/specs/2026-07-08-2fa-dial-stufe2-security-design.md`
- Aegis-Vault-Format: https://github.com/beemdevelopment/Aegis/blob/master/docs/vault.md
- Nachfolgepläne (separat): Teil B (Flash Encryption, nach Spike), Teil C (Kaltstart-PIN).
