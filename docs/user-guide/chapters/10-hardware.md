# Connecting a key, paddle or radio {#hardware}

## Paddle, bug or straight key

A Grove cable and a 3.5 mm stereo jack connect any standard paddle,
straight key, bug or cootie. The key contacts short each pin to ground; the
app turns on the internal pull-up resistors, so no other parts are needed.

| Grove wire | CardputerZero pin | 3.5 mm jack | Paddle | Straight key or bug |
| --- | --- | --- | --- | --- |
| Yellow | G14 | Tip | Dit | Key |
| White | G15 | Ring | Dah | Not used |
| Black | GND | Sleeve | Common | Common |
| Red | 5V | Not connected | Not connected | Not connected |

::: warning
**Never connect the red 5 V wire to the key.** The GPIO pins are 3.3 V only.
:::

For a straight key, set **Settings > Keyer and keys > Keyer mode** to **Straight key**. A bug
makes its own dits, so use **Straight key** mode for a bug too.
Left-handed? Turn on **Settings > Keyer and keys > Swap paddles** instead of rewiring.

### Test it

Open **Send > Free keying** and key a few characters. The decoded text
appears on screen, and the top line shows the keyer mode, your speed and
`Paddle on Grove`. If dits and dahs are swapped, turn on **Swap paddles**.

### If it says "Grove pins busy"

G14 and G15 are also the serial port (UART) pins. If a serial console holds
them, free them:

```sh
cat /boot/firmware/cmdline.txt   # look for console=serial0,115200
# If it is there, remove that console= entry, then reboot.
gpioinfo gpiochip0 | grep -E 'line +1[45]:'   # who holds the lines
```

## Connecting a radio

The headset jack is a 4-pole (TRRS) jack. The radio's audio goes into the
**microphone** contact through a small adapter:

1. **Level.** A radio's headphone or line output is about 100 times louder
   than a microphone. A 10 kΩ resistor in series and a 100 Ω resistor to
   ground (about 40 dB) is a good start.
2. **Mic bias.** The mic contact carries a few volts of bias. A 1 µF
   capacitor in series keeps it from reaching the radio.

```
Radio audio out ──[10k]──┬──||── TRRS mic contact
                         │  1µF
                       [100]
                         │
Radio ground ────────────┴────── TRRS ground
```

Most current headsets and adapters use the CTIA pin order (tip left, ring
right, ring ground, sleeve mic).
