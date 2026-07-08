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
writeFileSync(new URL('./test/dummy-vault.json', import.meta.url), JSON.stringify(vault, null, 2) + '\n');
console.log('web/test/dummy-vault.json geschrieben');
