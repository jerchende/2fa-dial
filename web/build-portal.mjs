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
