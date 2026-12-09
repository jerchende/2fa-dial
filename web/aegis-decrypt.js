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

// Palette: Index 0 = keine Farbe, 1..12 = Farbton (i - 1) * 30 Grad.
// rgba: RGBA je Pixel. Alpha < 128 zaehlt nicht; farbig ist, was Saettigung
// >= 0.25 und Helligkeit >= 0.2 (HSV) hat, gewichtet mit Saettigung * Helligkeit.
function paletteIndexFromPixels(rgba) {
  const weights = new Array(12).fill(0);
  let opaque = 0;
  let coloured = 0;
  for (let i = 0; i + 3 < rgba.length; i += 4) {
    if (rgba[i + 3] < 128) continue;
    opaque++;
    const r = rgba[i] / 255, g = rgba[i + 1] / 255, b = rgba[i + 2] / 255;
    const max = Math.max(r, g, b), min = Math.min(r, g, b);
    const d = max - min;
    const sat = max === 0 ? 0 : d / max;
    if (sat < 0.25 || max < 0.2) continue;
    let h;
    if (max === r) h = 60 * (((g - b) / d + 6) % 6);
    else if (max === g) h = 60 * ((b - r) / d + 2);
    else h = 60 * ((r - g) / d + 4);
    coloured++;
    weights[Math.round(h / 30) % 12] += sat * max;
  }
  if (opaque === 0 || coloured < opaque * 0.05) return 0;
  let best = 0;
  for (let k = 1; k < 12; k++) if (weights[k] > weights[best]) best = k;
  return 1 + best;
}

const ICON_LOAD_TIMEOUT_MS = 3000;

// Nur Browser. Das Icon wird lokal auf ein 32x32-Canvas gemalt und nie
// versendet; zurueck kommt nur die Palettenzahl. Loest immer auf (0 bei
// fehlendem DOM/Icon, Dekodier- oder Ladefehler, Timeout), wirft nie.
async function iconColorIndex(entry) {
  try {
    if (!entry || typeof entry.icon !== 'string' || !entry.icon) return 0;
    if (typeof document === 'undefined' || typeof Image === 'undefined') return 0;
    const mime = entry.icon_mime || 'image/jpeg';
    const src = 'data:' + mime + ';base64,' + entry.icon;
    const img = await new Promise((resolve) => {
      const im = new Image();
      const timer = setTimeout(() => { im.onload = im.onerror = null; resolve(null); },
        ICON_LOAD_TIMEOUT_MS);
      im.onload = () => { clearTimeout(timer); resolve(im); };
      im.onerror = () => { clearTimeout(timer); resolve(null); };
      im.src = src;
    });
    if (!img) return 0;
    const canvas = document.createElement('canvas');
    canvas.width = 32;
    canvas.height = 32;
    const ctx = canvas.getContext('2d');
    if (!ctx) return 0;
    ctx.drawImage(img, 0, 0, 32, 32);
    let data;
    try {
      data = ctx.getImageData(0, 0, 32, 32).data;
    } catch (e) {
      return 0;
    }
    return paletteIndexFromPixels(data);
  } catch (e) {
    return 0;
  }
}

// colors: optional, parallel zu entries (gleicher Index, auch fuer
// ausgefilterte Eintraege); 1..12 haengt &color=N an.
function buildOtpauthUris(entries, colors) {
  const uris = [];
  const list = entries || [];
  for (let idx = 0; idx < list.length; idx++) {
    const e = list[idx];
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
    let uri = 'otpauth://totp/' + path + '?' + q.toString();
    const c = colors ? colors[idx] : 0;
    if (Number.isInteger(c) && c >= 1 && c <= 12) uri += '&color=' + c;
    uris.push(uri);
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
  const entries = content.entries || [];
  const colors = [];
  for (const e of entries) colors.push(await iconColorIndex(e));
  return buildOtpauthUris(entries, colors);
}

if (typeof module !== 'undefined' && module.exports) {
  module.exports = { decryptAegisVault, buildOtpauthUris, paletteIndexFromPixels, iconColorIndex };
}
if (typeof window !== 'undefined') {
  window.decryptAegisVault = decryptAegisVault;
  window.buildOtpauthUris = buildOtpauthUris;
}
