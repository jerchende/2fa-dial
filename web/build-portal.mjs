import { readFileSync, writeFileSync } from 'node:fs';

const base = new URL('./', import.meta.url);
const html = readFileSync(new URL('portal.html', base), 'utf8');
const scrypt = readFileSync(new URL('vendor/scrypt.js', base), 'utf8');
const sjcl = readFileSync(new URL('vendor/sjcl.js', base), 'utf8');
const aegis = readFileSync(new URL('aegis-decrypt.js', base), 'utf8');

// Function-Replacer: die eingebetteten JS-Bundles duerfen $-Sequenzen enthalten
// (z. B. minifiziertes sjcl) -> als String-Argument wuerde String.replace $&/$$ deuten.
const inject = code => () => '<script>\n' + code + '\n</script>';
const page = html
  .replace('<!--SCRYPT-->', inject(scrypt))
  .replace('<!--SJCL-->', inject(sjcl))
  .replace('<!--AEGIS-->', inject(aegis));

const header =
  '#pragma once\n\n' +
  '// GENERIERT aus web/portal.html via web/build-portal.mjs - nicht von Hand editieren.\n' +
  '// Regenerieren: node web/build-portal.mjs\n' +
  '// %LIST% wird serverseitig durch Meldung + Account-Liste ersetzt.\n' +
  'static const char PORTAL_HTML[] = R"html(\n' + page + ')html";\n';

writeFileSync(new URL('../src/portal_html.h', base), header);
console.log('src/portal_html.h regeneriert');

// Schlanke Captive-Hinweisseite (statisch, keine Marker) -> eigener Header.
const hint = readFileSync(new URL('portal-hint.html', base), 'utf8');
writeFileSync(new URL('../src/portal_hint.h', base),
  '#pragma once\n\n' +
  '// GENERIERT aus web/portal-hint.html via web/build-portal.mjs - nicht von Hand editieren.\n' +
  'static const char SETUP_HINT_HTML[] = R"html(\n' + hint + ')html";\n');
console.log('src/portal_hint.h regeneriert');
