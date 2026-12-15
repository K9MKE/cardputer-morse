# Decode {#decode}

**Decode > Decode now** listens through the built-in microphone, or to a
radio connected to the headset jack, and prints the Morse it hears.

![Decoding](images/decodenow.png){.screen}

It locks onto the strongest steady tone between 300 and 1200 Hz, works
out the speed by itself (5 to 45 WPM, Farnsworth spacing too), and follows
drift and fading. When a tone is first found, the last two seconds are
decoded again, so the start of a call is not lost.

## On screen

| Item | Meaning |
| --- | --- |
| `700 Hz auto` | The tone being decoded; `man` once you tune by hand |
| `22 WPM` | Speed of the station being copied |
| `SNR 15/4` | Signal over noise in dB, then the squelch setting. Green when decoding |
| `Auto R` | Input channel |
| `.-` | Character in progress |
| Dot at the right | Lights while the tone is on |
| Strip below | Spectrum, 300 to 1200 Hz; the amber mark is the locked tone |

## Keys

| Key | Action |
| --- | --- |
| <kbd>Z</kbd> / <kbd>C</kbd> | Tune down or up 10 Hz (manual) |
| <kbd>Enter</kbd> | Back to automatic tuning |
| <kbd>F</kbd> / <kbd>X</kbd> | Squelch up or down. Lower copies weaker signals but may print noise |
| <kbd>Tab</kbd> | Input channel: Auto, Left, Right |
| <kbd>L</kbd> | Start or stop saving to a log |
| <kbd>Backspace</kbd> | Clear the screen |

## Getting good copy

**From the built-in microphone:** hold the Cardputer near the radio's
speaker. Keep the volume moderate. A clean tone a little above the room
noise decodes better than a loud, distorted one.

**From a radio through the jack:** see **Connecting a radio** in the
hardware chapter. A direct connection gives the best copy by far.

**If it prints noise between signals,** raise the squelch with
<kbd>F</kbd>. **If it misses a weak station,** lower it with <kbd>X</kbd>.
**If two stations are close together,** tune by hand to the one you want
with <kbd>Z</kbd> and <kbd>C</kbd>.

The codec records two channels; the built-in mic and the jack's mic
contact normally arrive on different ones. In **Auto**, the app decodes
both and shows whichever hears the signal best. <kbd>Tab</kbd> forces Left
or Right.

## Saving what you decode

Press <kbd>L</kbd>. `REC` shows in the title bar and the text is saved to
`~/morse-decodes/decode-YYYYMMDD-HHMMSS.txt`. After a pause of 10 seconds
or more, a new line starts with the time, tone and speed:

```
[14:02:31 700 Hz 22 WPM] CQ CQ CQ DE K9MKE K9MKE K9MKE PSE K
[14:03:05 640 Hz 18 WPM] K9MKE DE W1AW GM UR RST 579 579 ...
```

Logging stays on the next time you open the decoder until you press
<kbd>L</kbd> again. Read saved logs on the device in **Decode > Saved
decodes**, or copy them to a computer with `scp`.
