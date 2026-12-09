# web/ — Quelle der Setup-Seite

`src/portal_html.h` wird **generiert**, nicht von Hand editiert.

- `portal.html` — HTML-Vorlage des vollen Setup-Formulars (Marker `<!--SCRYPT-->`, `<!--SJCL-->`, `<!--AEGIS-->`, Server-`%MSG%`/`%COUNT%`/`%LIST%`) → `../src/portal_html.h`.
- `portal-hint.html` — schlanke Captive-Hinweisseite („im Browser öffnen") → `../src/portal_hint.h`; von `onNotFound` ausgeliefert.
- `aegis-decrypt.js` — Aegis-Vault-Entschlüsselung (Browser + Node), per `web/test/` getestet. Nutzt injiziertes scrypt + **SJCL** statt WebCrypto: `crypto.subtle` gibt es im Browser nur im Secure Context (HTTPS/localhost), das Portal läuft aber über `http://192.168.4.1`.
  Beim Entschlüsseln wird zusätzlich pro Eintrag das Aegis-Icon im Browser auf ein 32×32-Canvas gemalt, der vorherrschende Farbton als Zahl 1…12 bestimmt und als `&color=N` an die otpauth-URI gehängt (kein Icon, graues Icon oder Ladefehler → kein Parameter); das Icon verlässt den Browser nie.
- `vendor/scrypt.js` — vendored scrypt-js (Browser-scrypt).
- `vendor/sjcl.js` — vendored SJCL (Browser-AES-GCM, reines JS, kein Secure Context nötig).
- `build-portal.mjs` — bettet JS in die Vorlage ein → `../src/portal_html.h`.

## Regenerieren
```
node web/build-portal.mjs
```

## Tests
```
node --test web/test/*.test.js
```
