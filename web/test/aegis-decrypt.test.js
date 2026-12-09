const test = require('node:test');
const assert = require('node:assert');
const { readFileSync } = require('node:fs');
const { scryptSync } = require('node:crypto');
const { decryptAegisVault, paletteIndexFromPixels, iconColorIndex, buildOtpauthUris } = require('../aegis-decrypt.js');
const sjcl = require('../vendor/sjcl.js');  // exakt dieselbe Krypto wie im Browser (kein crypto.subtle)

const vaultText = readFileSync(__dirname + '/dummy-vault.json', 'utf8');

// Node-scrypt als scryptFn-Adapter (Browser injiziert scrypt-js).
const nodeScrypt = (pw, salt, N, r, p, dk) =>
  Promise.resolve(new Uint8Array(
    scryptSync(Buffer.from(pw), Buffer.from(salt), dk, { N, r, p, maxmem: 128 * N * r * 2 })));

test('entschluesselt Dummy-Vault, nur TOTP/SHA1 wird zu otpauth-URIs', async () => {
  const uris = await decryptAegisVault(vaultText, 'dummy-password', nodeScrypt, sjcl);
  assert.deepStrictEqual(uris, [
    'otpauth://totp/ACME:alice%40example.com?secret=JBSWY3DPEHPK3PXP&algorithm=SHA1&digits=6&period=30&issuer=ACME',
  ]);
});

test('falsches Passwort wirft (GCM-Tag-Fehler)', async () => {
  await assert.rejects(() => decryptAegisVault(vaultText, 'falsch', nodeScrypt, sjcl));
});

// Baut ein RGBA-Array aus [r, g, b, a, anzahl]-Bloecken.
function px(...blocks) {
  const out = [];
  for (const [r, g, b, a, n] of blocks) for (let i = 0; i < n; i++) out.push(r, g, b, a);
  return new Uint8ClampedArray(out);
}

test('pure red gives 1', () => assert.strictEqual(paletteIndexFromPixels(px([255, 0, 0, 255, 100])), 1));
test('pure green gives 5', () => assert.strictEqual(paletteIndexFromPixels(px([0, 255, 0, 255, 100])), 5));
test('pure blue gives 9', () => assert.strictEqual(paletteIndexFromPixels(px([0, 0, 255, 255, 100])), 9));
test('orange 255,128,0 gives 2', () => assert.strictEqual(paletteIndexFromPixels(px([255, 128, 0, 255, 100])), 2));

test('grey icon gives no colour', () => {
  assert.strictEqual(paletteIndexFromPixels(px([128, 128, 128, 255, 100])), 0);
  assert.strictEqual(paletteIndexFromPixels(px([0, 0, 0, 255, 100])), 0);
  assert.strictEqual(paletteIndexFromPixels(px([255, 255, 255, 255, 100])), 0);
});

test('transparent pixels are ignored', () => {
  assert.strictEqual(paletteIndexFromPixels(px([255, 0, 0, 0, 1000], [0, 0, 255, 255, 100])), 9);
});

test('majority hue wins', () => {
  assert.strictEqual(paletteIndexFromPixels(px([0, 0, 255, 255, 70], [255, 0, 0, 255, 30])), 9);
});

test('white logo on coloured ground', () => {
  assert.strictEqual(paletteIndexFromPixels(px([255, 255, 255, 255, 60], [255, 0, 0, 255, 40])), 1);
});

test('few coloured pixels give no colour', () => {
  assert.strictEqual(paletteIndexFromPixels(px([128, 128, 128, 255, 97], [255, 0, 0, 255, 3])), 0);
});

test('empty input gives 0', () => {
  assert.strictEqual(paletteIndexFromPixels([]), 0);
  assert.strictEqual(paletteIndexFromPixels(px([255, 0, 0, 0, 10])), 0);
});

test('uri carries colour', () => {
  const e = { type: 'totp', name: 'a', issuer: 'X', info: { secret: 'JBSWY3DPEHPK3PXP' } };
  assert.ok(buildOtpauthUris([e], [7])[0].includes('&color=7'));
  assert.ok(!buildOtpauthUris([e], [0])[0].includes('color='));
  assert.ok(!buildOtpauthUris([e])[0].includes('color='));
});

test('colours stay aligned when entries are filtered out', () => {
  const ok = n => ({ type: 'totp', name: n, info: { secret: 'JBSWY3DPEHPK3PXP' } });
  const entries = [{ type: 'hotp', name: 'skip', info: { secret: 'AAAA' } }, ok('b'), ok('c')];
  const uris = buildOtpauthUris(entries, [3, 4, 0]);
  assert.strictEqual(uris.length, 2);
  assert.ok(uris[0].includes('color=4'));
  assert.ok(!uris[1].includes('color='));
});

test('iconColorIndex without document resolves 0', async () => {
  assert.strictEqual(await iconColorIndex({ icon: 'AAAA', icon_mime: 'image/png' }), 0);
  assert.strictEqual(await iconColorIndex({}), 0);
  assert.strictEqual(await iconColorIndex(null), 0);
});
