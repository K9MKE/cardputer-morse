# Troubleshooting {#troubleshooting}

| Problem | What to try |
| --- | --- |
| No sound | Press <kbd>Fn</kbd>+<kbd>A</kbd> in case it is muted, then <kbd>Fn</kbd>+<kbd>D</kbd> to raise the volume. Check **Settings > About and log** for the audio device. |
| "No sound, still trying" or a warning sign in the top bar | Another program is using the speaker. The app tries again every 2 seconds, so close the other program and wait. If it keeps happening, run `sudo apt install pipewire-alsa` and restart the app, so programs can share the speaker. |
| Clicks on the tone | Raise **Settings > Sound > Rise and fall** to 6 to 8 ms. |
| Tone sounds raspy or breaks up | Set **Settings > Sound > Audio buffer** to 40 or 80 ms. On Auto the app raises it by itself after a few breaks; the log shows `audio:` lines when it does. |
| Speed keys do nothing | Hold <kbd>Fn</kbd> while you press 1, 2, 3 or 4, or tap Fn first and watch for **Fn** at the top right. Outside typing screens, <kbd>-</kbd> and <kbd>=</kbd> also work. |
| Bluetooth headphones are silent | Check the Bluetooth icon is in the top bar. If not, open **Settings > Bluetooth audio**, press <kbd>I</kbd> if it asks to install, then pick the headphones again. The log's `bluetooth:` lines say what went wrong. |
| POTA QSOs say "made up" | The app has not been online yet. Connect to Wi-Fi and press <kbd>D</kbd> on the POTA QSOs screen. |
| Paddle does nothing | Check **About and log** for the paddle status. Check that **Settings > Keyer and keys > Key input** matches how it's connected: **Grove port** or **Key cap**. See **If it says "Grove pins busy"**. Check that **Keyer mode** is not **Straight key** for a paddle. |
| Key cap does nothing | Set **Key input** to **Key cap**; Free keying should then say `Paddle on key cap (G26/G23)`. A cap wired to G14/G15 on the top header won't work: those pins don't reach it. Rewire to G26 (dit) and G23 (dah). |
| Words run together in Free keying | Free keying learns your speed and spacing from what you key, so give it a few letters. Leave a full word gap (about 7 dits); a letter gap is 3. |
| Dits and dahs swapped | Turn on **Settings > Keyer and keys > Swap paddles**. |
| Keyboard keying does nothing | Check **Settings > Keyer and keys > Keyboard keying** is not **Off**. It works only on keying screens. |
| Lesson never passes | You need 25 answers at the pass mark in Hear and press or Hear and key. Lower **Koch pass mark** if you want, or try a focus lesson. |
| Decoder prints noise | Raise the squelch with <kbd>F</kbd>, or turn the radio's volume down. |
| Decoder misses weak signals | Lower the squelch with <kbd>X</kbd>, get closer to the speaker, or connect the radio by cable. |
| Decoder shows wrong speed or garbage | Tune by hand with <kbd>Z</kbd> and <kbd>C</kbd> to the station you want, then wait a few characters for it to learn the speed. |
| Something else | Turn on **Settings > Debug logging**, reproduce the problem, and send the log from `~/.local/state/cardputer-morse/cardputer-morse.log` with your report at github.com/K9MKE/cardputer-morse/issues. |
