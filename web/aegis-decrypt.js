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
function bytesToHex(bytes) {
  let h = '';
  for (let i = 0; i < bytes.length; i++) h += bytes[i].toString(16).padStart(2, '0');
  return h;
}

// AES-256-GCM via SJCL (reines JS) statt WebCrypto: crypto.subtle gibt es im
// Browser nur im Secure Context (HTTPS/localhost), das Setup-Portal laeuft aber
// ueber http://192.168.4.1 -> dort waere crypto.subtle undefined. SJCL braucht
// keinen Secure Context. tag ist separat; SJCL erwartet ciphertext||tag und
// wirft sjcl.exception.corrupt bei falschem Tag/Passwort.
function aesGcmDecrypt(sjcl, keyBytes, nonce, ciphertext, tag) {
  const prf = new sjcl.cipher.aes(sjcl.codec.hex.toBits(bytesToHex(keyBytes)));
  const iv = sjcl.codec.hex.toBits(bytesToHex(nonce));
  const ct = sjcl.codec.hex.toBits(bytesToHex(concat(ciphertext, tag)));
  const ptBits = sjcl.mode.gcm.decrypt(prf, ct, iv, [], 128);
  return hexToBytes(sjcl.codec.hex.fromBits(ptBits));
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

async function decryptAegisVault(vaultText, password, scryptFn, sjcl) {
  const vault = JSON.parse(vaultText);
  if (typeof vault.db !== 'string') {
    throw new Error('Vault ist nicht verschluesselt (db ist kein String)');
  }
  const slots = (vault.header && vault.header.slots) || [];
  const slot = slots.find(s => s.type === 1);
  if (!slot) throw new Error('kein Passwort-Slot im Vault');

  const pw = new TextEncoder().encode(password);
  const slotKey = await scryptFn(pw, hexToBytes(slot.salt), slot.n, slot.r, slot.p, 32);

  const masterKey = aesGcmDecrypt(sjcl,
    slotKey, hexToBytes(slot.key_params.nonce),
    hexToBytes(slot.key), hexToBytes(slot.key_params.tag));

  const contentBytes = aesGcmDecrypt(sjcl,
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
