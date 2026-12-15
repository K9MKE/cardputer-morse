# Settings {#settings}

![Settings](images/settings.png){.screen}

Open **Settings** from the home screen, or press <kbd>Fn</kbd>+<kbd>G</kbd>
from anywhere. Move with <kbd>F</kbd> and <kbd>X</kbd>, change a value
with <kbd>Z</kbd> and <kbd>C</kbd>, and press <kbd>Enter</kbd> to hear
"PARIS PARIS" with the new setting. Every change is saved at once.

## Speed and spacing

| Setting | Default | Range | What it does |
| --- | --- | --- | --- |
| Character speed | 20 WPM | 5 to 60 | How fast each character is sent. Also your keyer speed. |
| Effective speed | 12 WPM | 3 to character speed | Overall speed, by stretching the gaps. Equal to character speed for standard timing. |
| Spacing style | Farnsworth | Farnsworth, Wordsworth | Farnsworth stretches the gaps between characters and words. Wordsworth keeps characters tight and stretches only the gaps between words, which is good for word copy. |
| Extra character gap | 0 ms | 0 to 2000, steps of 20 | Adds time between characters, on top of the spacing style |
| Extra word gap | 0 ms | 0 to 5000, steps of 50 | Adds time between words |
| Weight (dah:dit) | 3.0 : 1 | 2.5 to 4.5 | Length of a dah compared with a dit. 3.0 is standard. |

<kbd>[</kbd> <kbd>]</kbd> and <kbd>{</kbd> <kbd>}</kbd> change character
and effective speed from any screen.

**Suggested path:** start at 20/12 WPM. When copying gets easy, raise the
effective speed a step at a time until it reaches the character speed.
Then raise both together.

All timing uses the standard PARIS word: 50 dit units per word.

## Tone and audio

| Setting | Default | Range | What it does |
| --- | --- | --- | --- |
| Tone | 600 Hz | 300 to 1200, steps of 10 | Pitch of the tone |
| Rise and fall | 5 ms | 2 to 10 | Shapes each element so it starts and stops without clicks |
| Volume | 70% | 0 to 100, steps of 5 | Also <kbd>Fn</kbd>+<kbd>S</kbd> and <kbd>Fn</kbd>+<kbd>D</kbd>; <kbd>Fn</kbd>+<kbd>A</kbd> mutes |
| Sidetone while keying | On | On, Off | The tone you hear as you key |

## Keyer

| Setting | Default | Choices |
| --- | --- | --- |
| Keyer mode | Iambic B | Iambic A, Iambic B, Ultimatic, Straight key |
| Swap paddles | Off | Swaps dit and dah |
| Paddle memory | On | Remembers a tap made during an element |
| Keyboard keying | Paddle: Q and P | Off; Paddle: Q and P; Paddle: A and L; Straight: Space |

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

## Other

| Setting | What it does |
| --- | --- |
| Debug logging | Logs every key code and paddle edge. Turn on only when tracking down a problem. |
| About and log | Version, audio, paddle, decoder input and keyboard status, and the most recent log lines. |
