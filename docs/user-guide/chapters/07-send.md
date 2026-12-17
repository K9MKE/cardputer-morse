# Send {#send}

![The Send menu](images/send.png){.screen}

You can send with a paddle or straight key on the Grove port or the key cap
(see **Connecting a key or paddle**), or with keyboard keying (see **Keys at a
glance**).

## Free keying

**Send > Free keying** decodes whatever you key and shows it as text, with
the character in progress as dots and dashes at the bottom. The top line
shows the keyer mode, your measured sending speed and the paddle status.

![Free keying](images/freekey.png){.screen}

Type on the keyboard to hear a character played instead. <kbd>Tab</kbd>
clears the screen.

Free keying follows your own sending: it learns your speed and your gap
between letters from what you key, and a gap about halfway between a letter
gap and a word gap starts a new word. The speed and spacing settings don't
change that here, so you can key at any speed.

Free keying is the place to check a new paddle, try keyer modes, and
practise your fist. If what you send decodes cleanly here, your spacing
is good.

## Send practice

**Send > Send practice** shows a prompt and you key it. The app decodes
your sending and marks it right or wrong, then speaks the answer.

| Mode | Prompts |
| --- | --- |
| **Send practice: lesson** | Characters from your Koch lesson |
| **Send practice: words** | Common English words |
| **Send practice: ham** | Ham abbreviations and Q codes |

| **Send practice: your lists** | Your own words, phrases and callsigns |

![Send practice](images/sendpractice.png){.screen}

A prompt is checked when you have keyed as many characters as it has, or
when you leave a word gap. <kbd>Enter</kbd> skips a prompt.

## QSO simulator

**Send > QSO simulator** is a whole contact with a made-up station. You
call CQ with your key, and it answers. Set your call first in
**Settings > My station**, so it can tell you when it has copied your call
wrong.

1. **Call CQ:** `CQ CQ DE K9MKE K9MKE K`. A station answers with its call.
2. **Answer:** its call DE yours, then your report, name and QTH, and
   `KN`. For example `N8DN DE K9MKE GA UR 599 NAME ANDY QTH CHICAGO IL HW?
   N8DN DE K9MKE KN`. It sends its report, name and QTH back.
3. **Chat:** `R TNX`, then your rig, antenna and weather, and `HW? KN`.
   It tells you about its station and weather.
4. **Sign off:** `TNX FER QSO 73 <SK>`. It sends its 73.

![QSO simulator](images/qso.png){.screen}

The station answers what it copied from your sending, so its reply tells
you how clean your fist is:

- **Your call:** it answers with your call as it copied it. If that's
  wrong, send `DE` and your call again, as many times as it takes. Each
  time it answers with the new copy (`R R K9MKE DE N8DN`). Mid-contact,
  `DE` and your call puts it right too.
- **Its call:** if you send its call wrong, it sends `MY CALL ...`.
- **Missing pieces:** it greets you by the name it copied, or "OM" if it
  missed it, and asks `UR NAME?`. If you left out the report, it asks
  `MY RST?`.
- **Repeats:** send `NAME?`, `QTH?` or `RST?` and it sends just that
  again. `AGN?` repeats its whole last over.
- **Speed:** it sends at your speed, never faster than your setting, so
  it slows down for you. `QRS` slows it by 4 WPM and `QRQ` speeds it up.
  Each of its lines shows its speed.
- **The log:** at the end you see the log entry, and the call, name, QTH
  and report it copied from you.

Your over ends when you finish with `K`, `KN`, `BK`, `AR` or `SK` and rest
the key, after four seconds without keying, or when you press
<kbd>Enter</kbd>. <kbd>Backspace</kbd> clears what you have keyed so far.

The station has its own tone. Its words appear as it sends them, so you
can read along. Press <kbd>Tab</kbd> to hide them for head copy, and again
to show them. <kbd>Enter</kbd> starts a new contact at the end.

::: tip
Leave a full word gap between words, as long as the gaps you hear. If
your words run together, the station can't pick out your call or name.
:::

## Fist analysis

**Send > Fist analysis** measures how even your sending is. Key anything:
a CQ, your call, a sentence. Once it has five dits and five dahs it
shows:

- your speed, from the length of your dits;
- the dah to dit ratio (3 : 1 is standard);
- how even your dits and dahs are (100% is perfectly even);
- your gaps inside letters, between letters and between words, in dits
  (1, 3 and 7 are standard);
- a chart of how long each mark was, with lines at 1 and 3 dits;
- the biggest thing to work on, such as "Letters run together".

<kbd>Tab</kbd> starts over.

![Fist analysis](images/fist.png){.screen}

::: tip
A paddle's keyer times the dits and dahs for you, so only your gaps are
your own. To measure your whole fist, use a straight key, or set
**Settings > Keyer and keys > Keyer mode** to **Straight key**, or key
with <kbd>Space</kbd> (Keyboard keying: Straight).
:::

## POTA and contest sending

**POTA: hunt a park** and **Contest send** are described in **Parks on
the Air and contests**.

## Keyer modes

Choose in **Settings > Keyer and keys > Keyer mode**.

| Mode | How it behaves |
| --- | --- |
| **Iambic B** (default) | Squeeze both paddles for alternating dits and dahs. Releasing during an element adds one more of the opposite element. The most common mode. |
| **Iambic A** | Like B, but stops at the end of the current element when you release. Preferred by some operators who learned on older keyers. |
| **Ultimatic** | When you squeeze, the last paddle pressed wins and repeats. |
| **Straight key** | The tone follows the dit contact exactly. Use with a straight key, a bug, or a cootie (sideswiper) wired to tip. |

**Paddle memory** (on by default) remembers a paddle tap made during an
element, so a quick tap is never lost. **Swap paddles** swaps dit and dah
for left-handed operators. **Sidetone while keying** turns the tone you
hear on or off.

Your sending speed with a paddle is the **Character speed** setting. With a
straight key, you set the speed with your hand, and the decoder follows it.
