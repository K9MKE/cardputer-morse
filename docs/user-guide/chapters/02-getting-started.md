# Getting started {#getting-started}

## Install

On the CardputerZero, with a network connection, open a terminal and
install the latest release (change the version number to the newest one on
the [releases page](https://github.com/K9MKE/cardputer-morse/releases)):

```sh
wget https://github.com/K9MKE/cardputer-morse/releases/download/v{{VERSION}}/cardputer-morse_{{VERSION}}-1_arm64.deb
sudo dpkg -i cardputer-morse_{{VERSION}}-1_arm64.deb
```

Or download the `.deb` on a computer and copy it over:

```sh
scp cardputer-morse_{{VERSION}}-1_arm64.deb pi@<device-ip>:/tmp/
ssh pi@<device-ip> 'sudo dpkg -i /tmp/cardputer-morse_{{VERSION}}-1_arm64.deb'
```

The app appears in the launcher as **Morse**. Installing a newer `.deb` the
same way upgrades it and keeps your settings and progress.

## Find your way around

The home screen has six tiles. Move with the arrow keys and press
<kbd>Enter</kbd>, or press the tile's number, <kbd>1</kbd> to <kbd>6</kbd>.
<kbd>Esc</kbd> always goes back one screen.

The CardputerZero has no arrow keys of its own, so the app uses the same
keys as the stock launcher, with no <kbd>Fn</kbd> needed:

| Key | Arrow |
| --- | --- |
| <kbd>F</kbd> | Up |
| <kbd>X</kbd> | Down |
| <kbd>Z</kbd> | Left |
| <kbd>C</kbd> | Right |

The **title bar** at the top always shows the screen name, your character
and effective speed (for example `20/12 WPM`), the tone, and where the audio
goes. The **hint line** at the bottom lists the keys that work on the
current screen. When in doubt, read the hint line.

## Your first five minutes

1. Press <kbd>6</kbd> for **Settings**. Check **Volume** and press
   <kbd>Enter</kbd> to hear a sample. Press <kbd>Esc</kbd>.
2. Press <kbd>1</kbd> for **Learn**, then **Start lesson 2**. You hear K and
   M, each with its name. Press <kbd>Enter</kbd> to start the drill.
3. A character plays. Press its key on the keyboard. Keep going until the
   app tells you the lesson is passed, then take the next lesson.

That is the whole method: a few minutes a day, a new character whenever
you pass, and you will be copying real Morse within weeks.

## Where your data is kept

| What | Where |
| --- | --- |
| Settings | `~/.config/cardputer-morse/settings.json` |
| Log file | `~/.local/state/cardputer-morse/cardputer-morse.log` |
| Decode logs | `~/morse-decodes/` |
