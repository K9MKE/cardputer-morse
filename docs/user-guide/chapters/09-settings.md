# Settings {#settings}

![Settings](images/settings.png){.screen}

Open **Settings** from the home screen, or press <kbd>Fn</kbd>+<kbd>G</kbd>
from anywhere. Settings come in groups: **Speed and spacing**, **Sound**,
**Keyer and keys** and **Training**, then **Debug logging**, **Bluetooth
audio**, **My station**, **Exchanges** and **About and log**. Press
<kbd>Enter</kbd> to open a group. Inside, move with <kbd>F</kbd> and
<kbd>X</kbd> (the list wraps around), change a value with <kbd>Z</kbd> and
<kbd>C</kbd>, and press <kbd>Enter</kbd> to hear "PARIS PARIS" with the new
setting. Every change is saved at once.

## Speed and spacing

| Setting | Default | Range | What it does |
| --- | --- | --- | --- |
| Character speed | 20 WPM | 5 to 60 | How fast each character is sent. Also your keyer speed. |
| Effective speed | 12 WPM | 3 to character speed | Overall speed, by stretching the gaps. Equal to character speed for standard timing. |
| Spacing style | Farnsworth | Farnsworth, Wordsworth | Farnsworth stretches the gaps between characters and words. Wordsworth keeps characters tight and stretches only the gaps between words, which is good for word copy. |
| Extra character gap | 0 ms | 0 to 2000, steps of 20 | Adds time between characters, on top of the spacing style |
| Extra word gap | 0 ms | 0 to 5000, steps of 50 | Adds time between words |
| Weight (dah:dit) | 3.0 : 1 | 2.5 to 4.5 | Length of a dah compared with a dit. 3.0 is standard. |

<kbd>Fn</kbd>+<kbd>1</kbd>/<kbd>2</kbd> and <kbd>Fn</kbd>+<kbd>3</kbd>/<kbd>4</kbd>
change character and effective speed from any screen.

**Suggested path:** start at 20/12 WPM. When copying gets easy, raise the
effective speed a step at a time until it reaches the character speed.
Then raise both together.

All timing uses the standard PARIS word: 50 dit units per word.

## Sound

| Setting | Default | Range | What it does |
| --- | --- | --- | --- |
| Tone | 600 Hz | 300 to 1200, steps of 10 | Pitch of the tone |
| Rise and fall | 5 ms | 2 to 10 | Shapes each element so it starts and stops without clicks |
| Volume | 70% | 0 to 100, steps of 5 | Also <kbd>Fn</kbd>+<kbd>S</kbd> and <kbd>Fn</kbd>+<kbd>D</kbd>; <kbd>Fn</kbd>+<kbd>A</kbd> mutes |
| Sidetone while keying | On | On, Off | The tone you hear as you key |
| Audio buffer | Auto | Auto, 10, 20, 40, 80, 160 ms | How much sound is queued for the speaker. Auto uses 40 ms straight to the speaker, 100 ms through the sound server, 150 ms for Bluetooth, and doubles it by itself if the sound breaks up, keeping the larger size until the app closes. Shorter keeps sidetone tight; longer is smoother. |

![Settings > Sound](images/settingsound.png){.screen}

## Keyer and keys

| Setting | Default | Choices |
| --- | --- | --- |
| Keyer mode | Iambic B | Iambic A, Iambic B, Ultimatic, Straight key |
| Swap paddles | Off | Swaps dit and dah |
| Paddle memory | On | Remembers a tap made during an element |
| Keyboard keying | Paddle: Q and P | Off; Paddle: Q and P; Paddle: A and L; Straight: Space |
| Key input | Grove port | Grove port (G14/G15); Key cap (G26/G23, the top header). Takes effect at once. |

See **Send** for what each keyer mode does.

## Training

| Setting | Default | Range | What it does |
| --- | --- | --- | --- |
| Answer timeout | 3 s | Off, 1 to 10 | Time to answer in drills. Keyed answers get 3 s more plus time for the length of the item. |
| Repeat on miss | 1x | 0 to 3 | How many times a missed item replays before it is spoken |
| Koch pass mark | 90% | 70 to 100, steps of 5 | Accuracy needed to pass a lesson |
| Show character | On | On, Off | In Morse + voice, On keeps the screen blank while an item plays; Off shows `?` |
| New char: plays | 3x | 1 to 10 | How often a new character plays in its introduction |
| New char: pause | 2.5 s | 0.5 to 8.0 | Pause between those plays |
| Focus review | On | On, Off | Offers focus lessons on characters you keep missing |
| Speak answers | Phonetic | Phonetic, Letter name, Off | How answers are spoken |

## Bluetooth audio

For silent practice with Bluetooth headphones:

1. Put the headphones in pairing mode.
2. Open **Settings > Bluetooth audio** and press <kbd>Tab</kbd> to scan.
3. Pick the headphones and press <kbd>Enter</kbd>. Pairing and connecting
   take up to 30 seconds.

![Bluetooth audio](images/bluetooth.png){.screen}

The app switches to the headphones only once they have a working audio
link, and a Bluetooth icon appears in the top bar. When the headphones
turn off, sound goes back to the speaker; when they come back, so does
the sound. They reconnect by themselves next time you start the app.
**Use the speaker** at the top of the list switches back by hand, and
<kbd>Backspace</kbd> forgets a device.

If the screen says Bluetooth audio isn't set up, press <kbd>I</kbd> to
install it (needs Wi-Fi, about a minute).

::: warning
Bluetooth adds a delay, so sidetone lags behind your paddle. Use the
speaker or wired headphones for fast keying.
:::

## My station and exchanges

**My station** holds your call, name and state or section for the POTA
and contest drills: type in each field, move with <kbd>F</kbd> and
<kbd>X</kbd>, and press <kbd>Enter</kbd> to save. **Exchanges** turns each
kind of contest exchange on or off for **Contest copy** and **Contest
send**.

## Other

| Setting | What it does |
| --- | --- |
| Debug logging | Logs every key code and paddle edge. Turn on only when tracking down a problem. |
| About and log | Version, audio, paddle, decoder input and keyboard status, and the most recent log lines. |
