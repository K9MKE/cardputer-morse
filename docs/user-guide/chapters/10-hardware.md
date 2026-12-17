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

## Key cap on the top header

The key cap is a 3.5 mm jack on a small board that plugs into the 14-pin
header on top of the CardputerZero, in a 3D-printed case. Build it from the
guide in the project's `hardware/key-cap` folder, which has the board
layout, the parts list and the files to print.

The cap uses different pins from the Grove port, because G14 and G15 don't
reach the top header:

| Header pin | GPIO | 3.5 mm jack | Paddle | Straight key or bug |
| --- | --- | --- | --- | --- |
| 1 | G26 | Tip | Dit | Key |
| 3 | G23 | Ring | Dah | Not used |
| 4 | GND | Sleeve | Common | Common |
| 5 | G22 | Tip switch | Plug detect (optional) | Plug detect (optional) |

The header's 5 V pins (2 and 6) connect to nothing.

To use it, turn the device off, fit the cap, and turn it on. Set
**Settings > Keyer and keys > Key input** to **Key cap**. Free keying's top
line then shows `Paddle on key cap (G26/G23)`. Set it back to **Grove port**
to use a Grove cable, and don't use both at once.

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
