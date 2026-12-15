# Listen: screen-free practice {#listen}

![The Listen menu](images/listen.png){.screen}

The Listen modes need no keys and no screen. Put on headphones, pick a
mode, and put the Cardputer in your pocket for a walk or a commute.

## Morse + voice

Each item is sent in Morse, then spoken, then the next one follows, on a
loop. Hearing the answer right after the sound links the two without any
effort on your part.

| Mode | What it plays |
| --- | --- |
| **Morse + voice: lesson** | Characters from your current Koch lesson |
| **Morse + voice: A-Z 0-9** | All letters and numbers |
| **Morse + voice: words** | Common English words |
| **Morse + voice: ham** | Ham abbreviations, Q codes and prosigns, each explained ("A R, end of message") |

There is a short pause between the Morse and the voice, so you have a
moment to name it yourself. Try to say the answer before the voice does. <kbd>Space</kbd> pauses and
resumes, <kbd>Tab</kbd> replays the last item, <kbd>Esc</kbd> stops.

The screen shows each item as it is spoken, so you can glance at it when
you want to, but nothing on screen is needed.

## POTA QSOs: read along

**Listen > POTA QSOs: read along** plays whole park activations: the
activator calls CQ, three to five hunters answer one by one (some ask
for a repeat, some are park-to-park), and the activator signs QRT. Each
station has its own tone and speed, as on the air. The text appears line
by line as it is sent, the activator's lines in white and the hunters' in
grey, so you can read along until you can copy without it.

![POTA QSOs](images/potaqso.png){.screen}

| Key | What it does |
| --- | --- |
| <kbd>Space</kbd> | Pause and resume |
| <kbd>Tab</kbd> | Hide the line being sent, for head copy |
| <kbd>Z</kbd> / <kbd>C</kbd> | Back or forward a line |
| <kbd>Enter</kbd> | Next park |
| <kbd>D</kbd> | Download the activator list now |

The activators and parks are real: the app reads the live POTA spot list
(api.pota.app) whenever it is online and keeps up to 500 activators, the
most-spotted first, so it works offline later. The app also comes with a
list saved when it was built. The hunters are made up.

## News in Morse

**Listen > News in Morse** plays ARRL W1AW bulletins (general,
propagation and DX), ARRL news and other free news feeds in Morse, one
story or all of them, W1AW style. It needs Wi-Fi the first time.

- Every story you open is kept, so it plays later without Wi-Fi; an
  offline copy is marked **offline** with the time it was saved.
- **Save all for offline**, the first row, fetches every feed and the
  newest W1AW bulletins in one go.
- Add your own feeds to `~/.config/cardputer-morse/feeds.txt`, one
  `name|url` per line.

## Books in Morse

**Listen > Books in Morse** plays public domain books from Project
Gutenberg. Pick one from the suggested list or search by title or author.
A book starts with its title and author, then goes straight to chapter 1,
past the contents and prefaces. It remembers where you stopped.

| Key | What it does |
| --- | --- |
| <kbd>Space</kbd> | Pause and resume |
| <kbd>Z</kbd> / <kbd>C</kbd> | Back or forward a sentence |
| <kbd>Tab</kbd> | Hide the text, for head copy |

Books are saved to `~/morse-books`, so they play without Wi-Fi.
**Save all suggested books** downloads the whole list at once.

## Your own lists and books

**Your lists** (in Listen, Practice and Send) uses your own words,
phrases and callsigns: Morse + voice in Listen, head copy in Practice,
send practice in Send.

- **Make one on the device:** choose **New list**, type an item and press
  <kbd>Enter</kbd>, then the next. <kbd>Backspace</kbd> on an empty line
  removes the last item. <kbd>Esc</kbd> when you are done. <kbd>E</kbd>
  edits a list.
- **Or copy files:** put `.txt` files in `~/morse-lists`, one item per
  line. Lines starting with `#` are ignored.

Any `.txt` file you copy into `~/morse-books` joins **Books in Morse**,
titled from its file name.

## Hear and say: A-Z 0-9

The hear and say drill with all letters and numbers: Morse plays, you say
it aloud, then the app says it.

## How letters are spoken

**Settings > Sound > Speak answers** chooses how answers are spoken everywhere in
the app:

| Setting | Example for K |
| --- | --- |
| **Phonetic** (default) | "Kilo" |
| **Letter name** | "K" |
| **Off** | Nothing is spoken |
