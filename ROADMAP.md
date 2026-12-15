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

## Next (v0.6)

- Callsign sprint: speed rises with each callsign you copy.
- Custom word, phrase and callsign lists.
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

A small board that plugs onto the CardputerZero's top GPIO header and adds
a built-in touch paddle plus a key jack, so no Grove adapter is needed.

- Two touch pads (dit and dah) on the top edge, read by a capacitive touch
  controller (for example an AT42QT1012 per pad, or one MPR121 on I2C), so
  the pads act as plain contacts to the app.
- A 3.5 mm key jack wired the same way as the Grove key adapter
  ([PR 2](https://github.com/K9MKE/cardputer-morse/pull/2),
  `hardware/key-adapter`): Tip is dit, Ring is dah, Sleeve is ground,
  1 kΩ series resistors, 1 nF C0G to ground and an ESD clamp at the jack.
  Contacts pull the GPIO to ground and the app turns on the pull-ups.
- Touch and jack inputs are wired-OR onto the same two GPIO lines, so the
  app needs no new code beyond choosing the GPIO numbers in Settings.
- Optional: an opto-isolated keying output (for example a PC817 or a small
  MOSFET) on a second jack to key a radio, which the roadmap also lists.
- Low profile, printed cover, no extra power beyond 3.3 V from the header.

### Other ideas

- QSO simulator with more back-and-forth than the contest exchanges.
- Fist analysis: dit to dah ratio and gap charts from your sending.
- Games and two-device practice over Wi-Fi.
- Radio keying output.
