# Decoding Morse from audio

**Decode > Decode now** listens and prints what it hears. It locks onto the
strongest steady tone between 300 and 1200 Hz, works out the speed by
itself (5 to 45 WPM, Farnsworth spacing too), and follows drift and fading.

## On screen

| Item | Meaning |
| --- | --- |
| `700 Hz auto` | Tone being decoded; `man` once you tune by hand |
| `22 WPM` | Speed of the station being copied |
| `SNR 15/4` | Signal over noise in dB, then the squelch setting. Green when decoding |
| `Auto R` | Input channel (see below) |
| `.-` | Character in progress |
| Dot at the right | Lights while the tone is on |
| Strip below | Spectrum, 300 to 1200 Hz; the amber mark is the locked tone |

## Keys

| Key | Action |
| --- | --- |
| Z and C (left, right) | Tune down or up 10 Hz (manual) |
| Enter | Back to automatic tuning |
| F and X (up, down) | Squelch up or down. Lower copies weaker signals but may print noise |
| Tab | Input channel: Auto, Left, Right |
| L | Start or stop saving to a log |
| Backspace | Clear the screen |

## Inputs

The ES8389 codec records two channels. The built-in microphone and the
headset jack's microphone contact normally arrive on different channels, so
the app decodes both and, in **Auto**, shows whichever hears the signal
best. Pick **Left** or **Right** to force one.

At start, the app writes the codec's capture controls to its log
(**Settings > About and log**), which helps if a mixer setting needs
changing on your unit (`alsamixer -c 0`, F4 for capture).

### From the built-in microphone

Hold the Cardputer near the radio's speaker. Keep the volume moderate: a
clean tone a little above the room noise decodes better than a loud,
distorted one.

### From a radio through the jack

The jack is a 4-pole (TRRS) headset jack. The radio's audio goes into the
**microphone** contact. Two things matter:

1. **Level.** A radio's headphone or line output is about 100 times louder
   than a microphone. Use an attenuator: a 10 kΩ resistor in series and a
   100 Ω resistor to ground (about 40 dB) is a good start.
2. **Mic bias.** The mic contact carries a few volts of bias. Put a 1 µF
   capacitor in series so it does not reach the radio.

```
Radio audio out ──[10k]──┬──||── TRRS mic contact
                         │  1µF
                       [100]
                         │
Radio ground ────────────┴────── TRRS ground
```

TRRS headsets come in two pin orders: CTIA (tip L, ring R, ring
ground, sleeve mic) and OMTP (ground and mic swapped). The CardputerZero
can be set for either with its `PYG6_MIC_SW` line (low CTIA, high OMTP).
Most current headsets and adapters are CTIA.

## Saving what you decode

Press **L** on the decode screen. `REC` shows in the title bar, and the
text goes to `~/morse-decodes/decode-YYYYMMDD-HHMMSS.txt`. After a pause of
10 seconds or more, a new line starts with the time, tone and speed:

```
[14:02:31 700 Hz 22 WPM] CQ CQ CQ DE K9MKE K9MKE K9MKE PSE K
[14:03:05 640 Hz 18 WPM] K9MKE DE W1AW GM UR RST 579 579 ...
```

Read them on the device under **Decode > Saved decodes**, or copy them off
with `scp`. The setting is remembered, so logging carries on the next time
you open the decoder until you press L again.

## How it works

`src/core/cw_decoder.cpp` describes each stage. In short: an FFT tone finder
with peak hold; mixing to baseband and a matched filter about half a dit
long; noise and mark levels taken from percentiles of the last 8 seconds,
plus a fast mark-level follower for fading; deglitching; and timing learned
by clustering mark and gap lengths. When a tone is first found, the last
two seconds are decoded again, so the start of a call is not lost.

`tests/test_cw.cpp` scores it on synthetic signals. Run
`build/test_cw --table` for the error rate against noise. With 15% timing
jitter at 20 WPM, the character error rate stays under about 5% down to
-3 dB SNR in a 2500 Hz bandwidth, and is around 10% at -6 dB.

To try the decoder without a radio, point `CM_CAPTURE_WAV` at a 16-bit WAV
file; it plays in a loop as if it were the microphone.
