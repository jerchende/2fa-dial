const test = require('node:test');
const assert = require('node:assert');
const { readFileSync } = require('node:fs');
const { scryptSync } = require('node:crypto');
const { decryptAegisVault } = require('../aegis-decrypt.js');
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
