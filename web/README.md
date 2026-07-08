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
node --test web/test/*.test.js
```
