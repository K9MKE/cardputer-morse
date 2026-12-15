# Troubleshooting {#troubleshooting}

| Problem | What to try |
| --- | --- |
| No sound | Press <kbd>Fn</kbd>+<kbd>A</kbd> in case it is muted, then <kbd>Fn</kbd>+<kbd>D</kbd> to raise the volume. Check **Settings > About and log** for the audio device. |
| Clicks on the tone | Raise **Settings > Rise and fall** to 6 to 8 ms. |
| Paddle does nothing | Check **About and log** for the paddle status. See **If it says "Grove pins busy"**. Check that **Keyer mode** is not **Straight key** for a paddle. |
| Dits and dahs swapped | Turn on **Settings > Swap paddles**. |
| Keyboard keying does nothing | Check **Settings > Keyboard keying** is not **Off**. It works only on keying screens. |
| Lesson never passes | You need 25 answers at the pass mark in Hear and press or Hear and key. Lower **Koch pass mark** if you want, or try a focus lesson. |
| Decoder prints noise | Raise the squelch with <kbd>F</kbd>, or turn the radio's volume down. |
| Decoder misses weak signals | Lower the squelch with <kbd>X</kbd>, get closer to the speaker, or connect the radio by cable. |
| Decoder shows wrong speed or garbage | Tune by hand with <kbd>Z</kbd> and <kbd>C</kbd> to the station you want, then wait a few characters for it to learn the speed. |
| Something else | Turn on **Settings > Debug logging**, reproduce the problem, and send the log from `~/.local/state/cardputer-morse/cardputer-morse.log` with your report at github.com/K9MKE/cardputer-morse/issues. |
