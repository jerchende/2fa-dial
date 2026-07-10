# 2fa-dial

A hardware TOTP authenticator (2FA token) built on the **M5Stack Dial**:
your codes on a round always-visible display, account selection with the
rotary ring — no phone needed once provisioned.

<!-- TODO: add a photo, e.g. docs/images/2fa-dial.jpg -->

## Features

- **TOTP (RFC 6238, HMAC-SHA1)** for any number of accounts
- **Carousel UI** — one account fullscreen, remaining period as a colored
  arc around the display edge (green → yellow → red), smooth ease-out slide
  animation when switching accounts
- **On-device settings menu** — buzzer tick on code rotation, display
  dim/off timeouts; all settings survive reboots
- **Display auto-dim & sleep** after inactivity; wake by rotating, clicking
  or touching (the wake gesture itself is swallowed, so waking never
  switches accounts or triggers menu actions)
- **Phone-friendly provisioning** over a temporary Wi-Fi access point with
  a self-contained web portal: paste `otpauth://` URIs, or import an
  **encrypted Aegis vault export** — decryption runs client-side in your
  phone's browser, the vault password never leaves the phone
- **Battery-backed RTC** — codes are valid immediately after power-up even
  without Wi-Fi; NTP is only used to set the clock initially and re-sync
  once a day against drift
- **Natively tested core** — all crypto/parsing/state-machine logic is
  Arduino-free and covered by host-side unit tests

## Hardware

[M5Stack Dial](https://docs.m5stack.com/en/core/M5Dial) (K132):

- ESP32-S3 (StampS3) with Wi-Fi
- 1.28" round touch display, 240×240 (GC9A01)
- Detented rotary ring (encoder) + push button
- RTC BM8563, buzzer, RFID reader (WS1850S, unused so far)
- USB-C, 2× Grove port

No soldering, no extra parts — the stock device is all you need.

## Getting started

Requires [PlatformIO](https://platformio.org/).

```bash
# build and flash the firmware
pio run -e m5dial -t upload

# run the hardware-free unit tests on your computer
pio test -e native
```

The setup web page is generated: edit the sources under `web/` and run
`node web/build-portal.mjs` to regenerate `src/portal_html.h`
(JS tests: `node --test web/test/*.test.js`). See [web/README.md](web/README.md).

## Usage

- **Rotate** to switch accounts.
- **Click** to open the menu; rotate to move the selection, click to confirm:
  - *Setup starten* — start the Wi-Fi provisioning portal (see below)
  - *Buzzer* (on/off) — short tick at the end of each TOTP period
  - *Dimmen* (15s/30s/1min/5min/never) — idle time until the display dims
  - *Aus* (5min/30min/1h/never) — idle time until the display turns off
  - *Info* — firmware version, account count, clock status
  - *Zurueck* — back to the carousel

The on-device UI is currently German-only.

## Provisioning

Menu → *Setup starten*. The device opens a Wi-Fi access point and shows the
credentials on its display:

- **SSID:** `2fa-dial`
- **Password:** shown on the display, randomly generated per setup session
- **Portal:** `http://192.168.4.1`

Easiest path: scan the **Wi-Fi QR code on the display** with your phone's
camera. After joining, the setup page usually opens automatically (captive
portal); if not, browse to `http://192.168.4.1` — with explicit `http://`,
otherwise your browser may try HTTPS where nothing listens. On the page you
can:

1. Store your **home Wi-Fi credentials** (used only for NTP time sync).
2. Paste **`otpauth://` URIs**, one per line. Import is atomic — a single
   invalid line rejects the whole batch.
3. Import an **encrypted Aegis export** (the regular password-protected
   export). You enter the vault password on the setup page and decryption
   happens **in your phone's browser**; only the resulting TOTP entries are
   sent to the device. Entries other than SHA1 TOTP (Steam, HOTP, SHA256…)
   are skipped. The page is fully self-contained — no internet required.

Re-importing is safe: incoming entries are matched against what is already
on the device (first by decoded secret, then by issuer + label) and updated
in place instead of duplicated. The import summary shows how many entries
were new, updated or unchanged. Duplicates that already exist on the device
are not removed automatically — delete them via the portal.

Clicking the button on the device ends setup mode and applies new Wi-Fi
credentials. Accounts are stored in LittleFS and survive reboots.

Only HMAC-SHA1 TOTP is supported; `otpauth://` URIs with a different
`algorithm` are rejected.

## Time handling

Everything runs in UTC (TOTP needs no local time). On boot the firmware
reads the battery-backed RTC; if the buffered time is plausible it is used
immediately — codes work right away without any network. Otherwise (first
boot / empty battery) the clock is set via NTP over your home Wi-Fi and the
RTC is updated, then re-synced daily against drift.

## Project structure

```
lib/        Arduino-free core, natively testable
  totp/         Base32, SHA1/HMAC, TOTP generation
  accounts/     otpauth:// URI parser
  ap_password/  random AP password generation
  idle_dimmer/  display dim/off state machine
  easing/       animation easing
src/        device code: UI, setup portal, account store, time service
web/        source of the setup page (generates src/portal_html.h)
test/       native unit tests (pio test -e native)
docs/       design specs and implementation plans (in German)
```

## Security notes

This is a hobby / learning project. It has **not** been audited — use at
your own risk. What it does and doesn't protect against:

- TOTP secrets are stored **unencrypted** in the ESP32's flash
  (LittleFS `/accounts.json`). Anyone with physical access and a USB cable
  can extract them. Flash encryption and a boot PIN are planned hardening
  stages (see `docs/`).
- The provisioning endpoints exist **only on the device's own access
  point** (random per-session password) — never on your home network. There
  is no endpoint that reads secrets back out, on any interface.
- Aegis vault decryption runs entirely in your phone's browser; the vault
  password is never transmitted.
- The device never syncs or backs up secrets anywhere. Your Aegis vault /
  password manager remains the master copy — restoring a device means
  re-importing.

## Roadmap

- [ ] Encrypted secret storage (ESP32 flash encryption)
- [ ] Boot PIN and/or RFID unlock using the built-in reader
- [ ] English on-device UI

## License

[MIT](LICENSE)

Vendored third-party code: [`web/vendor/scrypt.js`](web/vendor/scrypt.js)
([scrypt-js](https://github.com/ricmoo/scrypt-js), MIT) and
[`web/vendor/sjcl.js`](web/vendor/sjcl.js)
([SJCL](https://github.com/bitwiseshiftleft/sjcl), BSD-2-Clause).
