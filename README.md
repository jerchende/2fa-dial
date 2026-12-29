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
- **Optional keypad dock** — 9 mechanical keys with RGB LEDs as account
  shortcuts (see [Keypad dock](#keypad-dock-optional)); without it the Dial
  behaves exactly as before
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

No soldering, no extra parts — the stock device is all you need. The
optional [keypad dock](#keypad-dock-optional) is the only add-on.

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

## Keypad dock (optional)

An optional dock adds 9 mechanical keys (3×3) with an RGB LED under each
key. Each key can be bound to an account and jumps straight to it. Without
the dock the Dial behaves exactly as before; the keypad is detected
automatically, also when plugged in while running (hot-plug).

Status: the firmware is implemented and covered by native tests. Nothing has
been verified on the real board yet — the PCB is still to be delivered.

### Operation

- **Short press** jumps to the account bound to the key. On a free key a
  hint is shown ("Taste n frei — lang druecken zum Belegen").
- **Hold** (from 300 ms) shows a 3×3 grid (only a preview: releasing
  between 300 ms and 1 s still jumps to the bound account); **keep holding for 1 s** to bind
  the key to the account shown before (double beep, independent of the
  *Buzzer* setting).
- Bindings are stored on the device and survive re-imports, reordering and
  renaming of accounts. If an account can no longer be found, the key counts
  as free rather than pointing at a different account.
- A key press wakes a dimmed or switched-off display and jumps right away.
- Keys are ignored in the menu, the info screen and setup mode.

### Key LEDs and colours

- Free key: LED off. Bound key: dimmed in its colour. Key of the account
  currently shown: bright. While held: pulsing.
- The LEDs follow the display timeout (dimmed with the display, off when it
  is off) and are off in the menu, info screen and setup mode.
- **Colour:** taken from the account's Aegis icon. The dominant hue is
  determined in the phone's browser during import; only a number 1–12 is
  sent to the device, the icon never leaves the browser. Without an icon
  colour (no icon, grey icon, manually entered URI) the colour is derived
  from the issuer name.
- **Override:** right after binding, a colour ring appears (Auto, white, 12
  hues). Rotate to choose, click to store; 5 s without input stores as
  well. To change the colour later, tap the key first (its account is
  shown), then hold it for 1 s again; the binding and colour are kept and
  the ring opens. Holding a key while a different account is shown moves
  the binding to that account and resets the colour to Auto.

### Hardware

The PCB lives in [`hardware/keypad-pcb/`](hardware/keypad-pcb/) (KiCad,
generated by script via `build.sh`; fabrication files in `production/`).
It is meant to be ordered assembled; board size 68.58 × 80.01 mm, 1.6 mm
thick. You add:

- 9 MX-compatible switches (plugged into the hot-swap sockets; hand-solder
  the sockets if the fab did not) and keycaps
- 2 Grove cables, 20 cm

Wiring:

- Each dock socket goes to the Dial port with the same name (silkscreen
  "PORT A I2C" and "PORT B LED"). Swapped cables do no damage, but nothing
  works.

- **Grove Port A** — I²C to an MCP23017 at address `0x20` (SDA G13,
  SCL G15). The Grove 5 V is turned into 3.3 V by a regulator on the board.
- Keys 1–7 sit on GPA0–6, keys 8–9 on GPB0–1, each switching to GND (no
  matrix; internal pull-ups).
- **Grove Port B** — LED data on G1 to a chain of 9 SK6812MINI-E. The LED
  order differs from the key order; the firmware handles that.

The enclosure (one block: Dial tilted at the back, keypad in front) is
modelled in a separate repository, in
`~/coding/cad-playground/cad/m5dial-keypad-dock/` (build123d). Its README
has the print and assembly instructions.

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
  keypad/       key debouncer, press tracker, key bindings, LED logic
  easing/       animation easing
src/        device code: UI, setup portal, account store, time service,
            keypad driver (keypad_hw.*) and LEDs (keypad_leds.*)
web/        source of the setup page (generates src/portal_html.h)
test/       native unit tests (pio test -e native)
hardware/
  keypad-pcb/   KiCad project and fabrication files of the keypad dock
scripts/    text of the GitHub releases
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

- [ ] Keypad dock: verify firmware on the real board once the PCB is delivered
- [ ] Encrypted secret storage (ESP32 flash encryption)
- [ ] Boot PIN and/or RFID unlock using the built-in reader
- [ ] English on-device UI

## Releases

Pushing a tag `v1.2.3` creates a GitHub release (`.github/workflows/release.yml`).
Its text comes from the commits since the last release
(`scripts/release-text.sh`): `feat` as "New", `fix` as "Fixed". No firmware
file is attached.

## License

[MIT](LICENSE)

Vendored third-party code: [`web/vendor/scrypt.js`](web/vendor/scrypt.js)
([scrypt-js](https://github.com/ricmoo/scrypt-js), MIT) and
[`web/vendor/sjcl.js`](web/vendor/sjcl.js)
([SJCL](https://github.com/bitwiseshiftleft/sjcl), BSD-2-Clause).
