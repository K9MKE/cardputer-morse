# Cardputer Morse

An open source Morse code trainer, keyer and decoder for the
[M5Stack CardputerZero](https://docs.m5stack.com/en/CardputerZero).

![Home screen](docs/screenshots/home.png)

**Status: early skeleton (v0.1).** The Morse engine, keyer, settings and app
layout work. Training modes arrive next; see the roadmap below.

## What works now

- **Morse engine:** PARIS timing, Farnsworth and Wordsworth spacing, extra
  character and word gaps, adjustable weight, click-free tone with adjustable
  rise time.
- **Keyer:** Iambic A, Iambic B, Ultimatic and straight key, paddle swap,
  paddle memory. It runs inside the audio callback, so timing is
  sample-accurate.
- **Key decoder:** decodes what you send, adapting to your speed.
- **App shell:** home screen, menus, full settings screen (saved to
  `~/.config/cardputer-morse/settings.json`), status bar, hint bar, and
  speed shortcuts everywhere.
- **Keyboard keying:** key with two keyboard keys as a paddle, or Space as a
  straight key.
- **Send > Free keying:** key with the paddle and see it decoded, or type on
  the keyboard to hear it sent.

## Roadmap

| Version | Adds |
| --- | --- |
| v0.2 | Koch lessons, Hear and press, Hear and key, Hear and say, Morse + voice, copy practice, head copy, send practice, progress tracking, recorded voice clips |
| v0.3 | Mic and line-in decoding, phrase and callsign library, custom lists, callsign sprint |
| Later | QSO simulator, games, two-device practice, radio keying output |

## Install on the CardputerZero

Download the `.deb` from the latest build or release, copy it over, and
install it:

```sh
scp cardputer-morse_0.1.2-1_arm64.deb pi@<device-ip>:/tmp/
ssh pi@<device-ip> 'sudo dpkg -i /tmp/cardputer-morse_0.1.2-1_arm64.deb'
```

It appears in the launcher as **Morse**.

## Paddle and straight key

Wire a 3.5 mm stereo jack to the Grove port: tip to G14 (dit), ring to G15
(dah), sleeve to GND. Never connect the red 5 V wire. Details and checks are
in [docs/wiring.md](docs/wiring.md).

## Keys

| Key | What it does |
| --- | --- |
| F, Z, X, C | Arrow keys (up, left, down, right) in menus and settings, as in the stock launcher; no Fn needed |
| Enter | Open, next, or submit |
| Esc (`) | Back |
| Tab | Replay (training) or clear (free keying) |
| 1 to 9 | Jump to a menu item |
| [ and ] | Character speed down and up, anywhere |
| { and } | Effective (Farnsworth) speed down and up, anywhere |
| Fn+S | Settings |

**Keyboard keying.** On keying screens you can key without a paddle. Pick
the keys in **Settings > Keyboard keying**: a paddle on **Q** (dit) and
**P** (dah), a paddle on **A** and **L**, or a straight key on **Space**.
Hold a paddle key for a stream of dits or dahs, just like a real paddle.

## Build

Desktop simulator (Linux, needs SDL2):

```sh
sudo apt install cmake g++ libsdl2-dev
cmake -S . -B build -DCM_TARGET=DESKTOP
cmake --build build -j
./build/cardputer-morse
```

In the simulator, the real arrow keys work too, Left and Right Ctrl are an
extra paddle, and Alt stands in for Fn.

On the device, or on any arm64 Debian bookworm machine:

```sh
sudo apt install cmake g++ libasound2-dev
cmake -S . -B build -DCM_TARGET=DEVICE
cmake --build build -j
bash packaging/pack-deb.sh build dist
```

Unit tests: `ctest --test-dir build`. GitHub Actions builds the arm64 `.deb`
on every push.

Headless screenshots (also used for the App Store listing):
`./build/cardputer-morse --snapshot home home.ppm`.

## Environment overrides

| Variable | Default | Purpose |
| --- | --- | --- |
| `CM_ALSA_DEVICE` | `default` | ALSA output device |
| `CM_GPIO_CHIP` | `/dev/gpiochip0` | GPIO chip for the paddle |
| `CM_GPIO_DIT` / `CM_GPIO_DAH` | `14` / `15` | Paddle GPIO lines |
| `CM_INPUT_DEV` | auto | Keyboard evdev device |
| `CM_DEBUG_KEYS` | off | `1` logs raw key codes (same as Settings > Debug logging) |

## About and logs

**Settings > About and log** shows the version, git revision, audio,
paddle and keyboard status, and the most recent log lines. The full log is
at `~/.local/state/cardputer-morse/cardputer-morse.log`. Turn on
**Settings > Debug logging** to also log every key code and paddle edge.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
