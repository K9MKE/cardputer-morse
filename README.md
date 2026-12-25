# Cardputer Morse

An open source Morse code trainer, keyer and decoder for the
[M5Stack CardputerZero](https://docs.m5stack.com/en/CardputerZero).

![Home screen](docs/screenshots/home.png)

**Status: v1.1.3, in the CardputerZero app store as Morse (share code
DITS).** Koch training, a keyer, a decoder, news and books in Morse, POTA
and contest practice, and a QSO simulator.

**[User guide (PDF)](https://github.com/K9MKE/cardputer-morse/releases/latest/download/cardputer-morse-user-guide.pdf)**
covers every mode, key and setting. Its source is in
[docs/user-guide](docs/user-guide).

## What works now

**Learn (Koch method, LCWO order)**
- **Copy groups:** five-character groups from the letters of your current
  lesson; type what you hear.
- **Lesson picker:** 40 lessons, from K M up to all 41 characters.
- **Start lesson:** the first row of Learn is always your next lesson
  ("Start lesson 5, new: R"). It plays the new character with its name, with
  a pause between plays (count and pause are in Settings), then drills it.
- **Hear and press:** a character plays, you press its key. Reaction time
  is scored, and misses replay and are spoken. Passing a lesson (90% over 25
  answers by default) offers the next one.
- **Hear and key:** a character plays, you key it back on the paddle or
  keyboard, then it is shown and spoken.
- **Even, random order:** drills draw from a shuffled bag, so every
  character comes up about equally often (more if it is weak), never in a
  fixed back-and-forth pattern.
- **Focus review (on by default):** if you keep missing a character during
  a drill or copy practice, the app offers a focus lesson on just those
  characters: hear and press, copy groups, hear and key, and send practice.
  "Focus on weak letters" in Learn builds one from your long-term progress.
- **Progress:** accuracy and average response time for every character,
  weakest first. Weak and slow characters come up more often in drills.

**Practice**
- **Copy practice:** five-character groups; type what you heard and see each
  character marked.
- **Head copy:** common words or ham abbreviations; copy in your head, then
  Enter reveals and speaks the answer.
- **Hear and say:** a character plays, you say it aloud, then the app says it.
- **Callsign sprint:** 20 callsigns; each one right adds 2 WPM, each miss
  takes 2 off. Your best score is kept.
- **Your lists: head copy:** your own words, phrases and callsigns (see
  below).
- **POTA copy:** a park activator calls CQ; copy the call, then copy the
  exchange it sends you (RST and state). Each field is marked; 599 and 5NN
  both count.
- **Contest copy:** the same for the exchanges you turn on in Settings >
  Exchanges: POTA, SOTA, Field Day, CWops CWT, K1USN SST, NA QSO Party,
  CQ WW, Sweepstakes and ARRL DX. Random calls, names, states, sections,
  zones, serials and summits.

**Listen (screen-free, good with headphones)**
- **Morse + voice:** Morse, then the spoken letter, word or abbreviation, on
  a loop. Lesson characters, A-Z 0-9, common words, or ham words.

- **POTA QSOs, read along:** whole park activations to listen to: a CQ,
  three to five hunters (some repeats and park-to-parks), then QRT. Each
  station has its own tone and speed, and the text appears as it plays
  (Tab hides it for head copy). Activators and parks come from the live
  POTA spot list when online (`api.pota.app`), and the app keeps up to 500
  of them, most-spotted first, for offline use. POTA and contest copy are
  in this menu too.

**Your own lists and books**
- Make a list on the device (Practice, Listen or Send > Your lists > New
  list: type an item, Enter) or copy `.txt` files, one item per line, to
  `~/morse-lists`. Use them for head copy, Morse + voice, or send practice.
- Copy any `.txt` file into `~/morse-books` and it joins Books in Morse,
  titled from its file name.

**News and books in Morse** (Listen menu, needs Wi-Fi, all free with no account)
- **News in Morse:** ARRL W1AW bulletins (general, propagation, DX), ARRL
  news, and any RSS or Atom feed. Play one story or all of them, W1AW
  style. Add feeds in `~/.config/cardputer-morse/feeds.txt` as `name|url`.
- **Books in Morse:** public-domain books from Project Gutenberg. Pick from
  a starter list or search by title or author; books are saved to
  `~/morse-books` and remember where you stopped. Books start with the
  title and author, then go straight to chapter 1, past the contents and
  prefaces. Space pauses, Z and C go back or forward a sentence, Tab hides
  the text for head copy.
- **Offline:** every story you open is kept, so it plays later without
  Wi-Fi. "Save all for offline" fetches every feed and the newest W1AW
  bulletins in one go; "Save all suggested books" downloads the whole
  starter list.

**Send**
- **Free keying:** key and see it decoded.
- **Send practice:** key the prompt (characters, words or ham words); it is
  decoded and checked.
- **Fist analysis:** key anything and see your speed, dah:dit ratio, how
  even your dits and dahs are, and your element, letter and word gaps
  against 1 : 3 : 7, with a chart and the biggest thing to fix. Use a
  straight key (or Settings > Keyer and keys > Keyer mode: Straight) to
  measure your own timing.
- **QSO simulator:** call CQ with your key and a made-up station answers.
  Swap calls, RST, name and QTH, then rig, antenna and weather, then 73.
  The station answers what it copied from your sending:
  - if it copied your call wrong, send `DE` and your call again (as many
    times as it takes) and it answers with the new copy;
  - it corrects its own call if you got it wrong, asks `UR NAME?` or
    `MY RST?` if you left them out, and resends `NAME?`, `QTH?`, `RST?`
    or the whole over on `AGN?`;
  - it sends at your speed, slows down for `QRS` and speeds up for `QRQ`.

  Its words appear as they are sent; Tab hides them for head copy. An over
  ends on K, KN, BK, AR or SK and a short rest, or press Enter. At the end
  you see the log entry and what they copied from you.
- **POTA: hunt a park** and **Contest send:** hear a CQ, key your call, copy
  the reply, then key your exchange. Set your call, name and state under
  Settings > My station.

**Decode**
- **Decode now:** copy Morse from the built-in mic or a radio on the
  headset jack. Automatic tone lock, speed tracking (5 to 45 WPM), drift and
  fading tracking, squelch, both mic channels watched at once. See
  [docs/decoding.md](docs/decoding.md).
- **Decode log:** press L to save what you copy, with times, to
  `~/morse-decodes`. Read saved logs under Decode > Saved decodes.

**Engine and settings**
- PARIS timing, Farnsworth and Wordsworth spacing, extra gaps, weight,
  click-free tone. Iambic A/B, Ultimatic and straight keyer, sample-accurate.
- **Settings** come in groups: Speed and spacing, Sound, Keyer and keys,
  Training, then Bluetooth audio, My station, Exchanges and About. Every
  list wraps around at the ends.
- **Audio buffer** (Settings > Sound): Auto picks the shortest safe buffer
  (40 ms straight to the speaker, 100 ms through PipeWire or PulseAudio,
  150 ms for Bluetooth) and doubles it by itself if the sound starts
  breaking up. If the tone ever sounds raspy, set it to 80 or 160 ms.
- **If the speaker is busy** (another program has it), the app keeps trying
  and the sound starts once it is free; after a few seconds it says why there
  is none. Where PipeWire runs but the `pipewire-alsa` package is missing,
  ALSA programs like this one bypass it and compete for the sound card:
  `sudo apt install pipewire-alsa`, then restart the app. Sound then goes
  through PipeWire, with its longer buffer (see above).
- **Bluetooth headphones** for silent practice: Settings > Bluetooth audio
  scans, pairs and connects, and the app reconnects them at start. It uses
  PipeWire's Bluetooth support (on current CardputerZero images), or
  BlueALSA where there is no PipeWire; press I on that screen to set it up.
  Don't run BlueALSA and PipeWire together: they fight over the headphones
  (`sudo systemctl disable --now bluealsa` fixes it). The app only switches to
  Bluetooth once the headphones have a real audio link. Sidetone lags a little over
  Bluetooth, so use the speaker or wired headphones for fast keying.
- Every setting is adjustable and saved. Spoken answers as letter names,
  phonetics, or off.
- Voice clips are made by `tools/gen_voice.py`: letter names and short
  words (THE, OF, AS) with [Kokoro](https://github.com/hexgrad/kokoro)
  (Apache-2.0, voice "af_heart"), phonetics and longer words with Piper
  using the LJ Speech voice (public-domain recordings).
- **Status bar:** title on the left; speeds, tone, and icons for Bluetooth,
  volume and battery on the right. "Fn" appears while a tapped Fn waits.

## Roadmap

| Version | Adds |
| --- | --- |
| v1.0 | QSO simulator; first full release, in the app store |
| v1.1 | Key cap on the top header (G26/G23), Fn+1 to Fn+4 speed keys, Free keying spacing that follows your sending |
| Later | CW Academy lesson order, decode from the jack into training, live CW from a WebSDR, a GPIO touch-keyer cap, games, radio keying output |

More detail in [ROADMAP.md](ROADMAP.md).

## Install on the CardputerZero

Install **Morse** from the CardputerZero app store (share code DITS). Each
new version replaces the old one in the store once it is published there.
Or, on the device with a
network connection, install a release by hand:

```sh
wget https://github.com/K9MKE/cardputer-morse/releases/download/v1.1.3/cardputer-morse_1.1.3-1_arm64.deb
sudo dpkg -i cardputer-morse_1.1.3-1_arm64.deb
```

Or download the `.deb` on a computer and copy it over:

```sh
scp cardputer-morse_1.1.3-1_arm64.deb pi@<device-ip>:/tmp/
ssh pi@<device-ip> 'sudo dpkg -i /tmp/cardputer-morse_1.1.3-1_arm64.deb'
```

It appears in the launcher as **Morse**.

## Paddle and straight key

Wire a 3.5 mm stereo jack to the Grove port: tip to G14 (dit), ring to G15
(dah), sleeve to GND. Never connect the red 5 V wire. Details and checks are
in [docs/wiring.md](docs/wiring.md).

Or build the **key cap**, a 3.5 mm jack on a small board that plugs into the
top header, in a 3D-printed case. It uses G26 (dit) and G23 (dah), because
G14 and G15 don't reach that header. Set **Settings > Keyer and keys > Key
input** to **Key cap**. Build guide, layout and STL files:
[hardware/key-cap](hardware/key-cap/README.md).

## Keys

| Key | What it does |
| --- | --- |
| F, Z, X, C | Arrow keys (up, left, down, right) in menus and settings, as in the stock launcher; no Fn needed |
| Enter | Open, next, or submit |
| Esc (`) | Back |
| Tab | Replay (training), clear (free keying), or hide and show the text (QSO simulator, POTA QSOs, books) |
| 1 to 9 | Jump to a menu item |
| Fn+1 and Fn+2 | Character speed down and up, anywhere. Hold Fn, tap it first (it is sticky on the CardputerZero; "Fn" shows in the status bar while it waits), or lock it with a double tap and press 1 or 2 again and again |
| Fn+3 and Fn+4 | Effective (Farnsworth) speed down and up, anywhere |
| - and = | Character speed down and up, on screens where you are not typing |
| [ ] and { } | The same speeds, if you have Sym handy |
| Fn+A | Mute and unmute |
| Fn+S and Fn+D | Volume down and up |
| Fn+G | Settings, from anywhere |
| Fn+V | Spoken answers: phonetics, letter names, or off |
| Hold Esc 3 s | Leave the app (a pop-up shows the countdown) |

**Keyboard keying.** On keying screens you can key without a paddle. Pick
the keys in **Settings > Keyer and keys > Keyboard keying**: a paddle on **Q** (dit) and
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

Voice clips are not kept in git. Generate them before running or packaging:
`python3 tools/gen_voice.py --engine espeak` (quick) or
`--engine piper --model en_US-ljspeech-high.onnx` (what releases use).

Unit tests: `ctest --test-dir build`. GitHub Actions builds the arm64 `.deb`
on every push.

Headless screenshots (also used for the App Store listing):
`./build/cardputer-morse --snapshot home home.ppm`.

## Environment overrides

| Variable | Default | Purpose |
| --- | --- | --- |
| `CM_ALSA_DEVICE` | `default` | ALSA output device |
| `CM_GPIO_CHIP` | `/dev/gpiochip0` | GPIO chip for the paddle |
| `CM_GPIO_DIT` / `CM_GPIO_DAH` | from Settings > Key input (`14`/`15` Grove, `26`/`23` key cap) | Paddle GPIO lines |
| `CM_INPUT_DEV` | auto | Keyboard evdev device |
| `CM_CAPTURE_DEVICE` | `default` | ALSA capture device for the decoder |
| `CM_CAPTURE_WAV` | none | Decode a WAV file in a loop instead of the mic |
| `CM_MIXER_CARD` | `default` | Mixer whose capture controls are logged |
| `CM_DECODE_DIR` | `~/morse-decodes` | Where decode logs go |
| `CM_BOOK_DIR` | `~/morse-books` | Where downloaded books go |
| `CM_LISTS_DIR` | `~/morse-lists` | Your word and callsign lists |
| `CM_CACHE_DIR` | `~/.cache/cardputer-morse` | Offline copies of news and the POTA activator list |
| `CM_MODIFIER_STATE` | `/sys/bus/i2c/devices/1-0034/modifier_state` | Keyboard driver's Fn/Sym state |
| `CM_CHECK_LAYOUT` | off | `1` logs any overlapping or cut-off text (for development) |
| `CM_DEBUG_KEYS` | off | `1` logs raw key codes (same as Settings > Debug logging) |

## About and logs

**Settings > About and log** shows the version, git revision, audio,
paddle and keyboard status, and the most recent log lines. The full log is
at `~/.local/state/cardputer-morse/cardputer-morse.log`. Turn on
**Settings > Debug logging** to also log every key code and paddle edge.
Useful lines when reporting a problem: `audio:` (output device, buffer,
underruns), `bluetooth:`, `keys:` and `layout:`.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
