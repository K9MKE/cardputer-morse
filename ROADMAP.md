# Roadmap

What is planned, roughly in order. Ideas and requests are welcome as
GitHub issues.

## Before the store

- [ ] **Submit to the CardputerZero AppBuilder store** (Andy, K9MKE) once
      the major bugs from device testing are fixed. Share code **DITS**
      (DAHS as a backup). Steps: `git clone
      https://github.com/CardputerZero/AppBuilder`, `./czdev login`, then
      `./czdev publish --deb cardputer-morse_<version>-1_arm64.deb`. A first
      release needs a short video of the app on a real device.
- [ ] Confirm on the device: built-in and headset mic routing (the
      `mixer:` lines in the log), Fn+letter key codes, Bluetooth audio
      through BlueALSA.

## Next (v0.7)

- CW Academy lesson order as an option beside Koch (LCWO).
- Feed the decoder into training (copy a radio, score yourself).

## Future

### Live CW from a WebSDR

Decode real on-air CW from a web SDR, so you can copy live contacts and
POTA activators with no radio.

- Sources: KiwiSDR receivers (open WebSocket audio stream, many public
  receivers on kiwisdr.com), and WebSDR.org servers (no public API, so
  KiwiSDR first). OpenWebRX is another option.
- Pick a receiver and a band (the CW parts of 160 to 10 m), tune with the
  arrow keys, and feed the audio straight into the existing decoder
  (`CwDecoder`), which already handles tone search, speed tracking and
  fading.
- Show a small waterfall so you can pick a signal, and keep the decode log.
- Respect each receiver's limits: one connection, a time limit, and the
  receiver's terms of use.

### GPIO touch-keyer cap

Designed in `hardware/touch-key-cap` (not yet built): a custom PCB with an
STM32F042 that reads the key jack (any wiring, plug detect) and two touch
pads on plug-in boards, and drives G26/G23 like a paddle, so the app needs
no changes. Next: build and test it, then a Settings screen for its I2C
options (wiring, touch sensitivity) and plug detect in the app.

- Optional: an opto-isolated keying output (for example a PC817 or a small
  MOSFET) on a second jack to key a radio, which the roadmap also lists.

### Other ideas

- QSO simulator: done in v0.7 (Send > QSO simulator). Next: let the other
  station call CQ, QSB and QRM, and slower or faster partners on request.
- Games and two-device practice over Wi-Fi.
- Radio keying output.
