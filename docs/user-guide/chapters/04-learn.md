# Learning Morse: the Learn menu {#learn}

![The Learn menu](images/learn.png){.screen}

## The method

Cardputer Morse teaches with the **Koch method**, the approach used by
LCWO (Learn CW Online) and most modern Morse courses:

- **Sound, not dots and dashes.** Each character is learned as a single
  rhythm at a real speed (20 WPM by default). You never count dits.
- **Two characters to start, one more at a time.** Lesson 2 has K and M.
  Each lesson adds one character, up to all 41 in lesson 41.
- **Move on at 90%.** When you copy the current set at 90% or better, you
  are ready for the next character.
- **Farnsworth spacing.** Characters are sent fast, with longer gaps between
  them (12 WPM effective by default), so you have time to recognise each
  one. Close the gaps as you improve.

The app also tracks every answer you give, and characters you miss or are
slow on come up more often.

## Lesson picker

**Learn > Lesson picker** lists all 40 lessons and the character each one
adds. Your current lesson is marked. Move with <kbd>F</kbd> and
<kbd>X</kbd> (or <kbd>Z</kbd> and <kbd>C</kbd> to jump five at a time) and
press <kbd>Enter</kbd> to choose it. If you already know some Morse, start
at a later lesson.

![Lesson picker](images/lessons.png){.screen}

The lessons follow the LCWO order:

| Lessons | Characters added |
| --- | --- |
| 2 to 10 | K M, U R E S N A P T |
| 11 to 20 | L W I . J Z = F O Y |
| 21 to 30 | , V G 5 / Q 9 2 H 3 |
| 31 to 41 | 8 B ? 4 7 C 1 D 6 0 X |

## Start lesson

The first row of the Learn menu is always your next step: **Start lesson
N**, with the character it adds on the right (for example **new: R**).
It introduces that character: it plays, then its name is spoken, several
times with a pause between plays. **Settings > Training > New char:
plays** and **New char: pause** set how many and how long. Press
<kbd>Enter</kbd> to go straight into a drill. When you pass a lesson, the
row moves on to the next one by itself.

![New character](images/newchar.png){.screen}

## Hear and press

**Learn > Hear and press** is the core drill. A character from your lesson
plays and the screen shows `?`. Press its key on the keyboard.

- **Right:** it turns green, shows your reaction time, and is spoken.
- **Wrong or too slow:** it turns red, shows what you pressed and the
  correct pattern, plays again, and is spoken.
- The score line shows right answers, percentage and average time.

<kbd>Tab</kbd> replays the character, <kbd>Enter</kbd> skips it.

![Hear and press](images/hearpress.png){.screen}

The time you have to answer is **Settings > Training > Answer timeout** (3 seconds by
default, or off). A short timeout trains instant recognition, which is what
lets you copy at speed later.

## Hear and key

**Learn > Hear and key** works the same way, but you answer by keying the
character back with your paddle, straight key or keyboard keying. It trains
your hand along with your ear.

## Passing a lesson

After 25 answers in **Hear and press** or **Hear and key**, if you are at or
above the pass mark (**Settings > Training > Koch pass mark**, 90% by default), the
status line says **Lesson passed!** Press <kbd>Enter</kbd> to move to the
next lesson, or <kbd>Tab</kbd> to keep drilling this one.

## Even, random order

Drills draw characters from a shuffled bag, so every character comes up
about equally often, never in a fixed back and forth pattern. Characters
you are weak on are added to the bag more often.

## Focus review

If you keep missing the same characters during a drill (checked every ten
answers) or in copy practice (every four groups), the status line offers a
focus lesson: **Trouble with U R. Enter: focus, Tab: go on.**

A focus lesson uses only those characters, plus a few you know well for
contrast, and offers four drills: Hear and press, Copy groups, Hear and
key, and Send practice. Turn the offers off with **Settings > Training > Focus
review**.

**Learn > Focus on weak letters** builds a focus lesson at any time, from
your long-term progress.

## Progress

**Learn > Progress** lists every character you have answered, weakest
first, with your accuracy, average response time and number of tries.
Green rows are characters you have down.

![Progress](images/progress.png){.screen}
