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
