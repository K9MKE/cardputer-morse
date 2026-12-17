# Paddle and straight key wiring

A Grove cable and a 3.5 mm stereo jack connect any standard paddle or
straight key. The key contacts short each pin to ground; the app turns on
the internal pull-up resistors, so no other parts are needed.

| Grove wire | CardputerZero pin | 3.5 mm jack | Paddle | Straight key |
| --- | --- | --- | --- | --- |
| Yellow | G14 | Tip | Dit | Key |
| White | G15 | Ring | Dah | Not used |
| Black | GND | Sleeve | Common | Common |
| Red | 5V | Not connected | Not connected | Not connected |

**Never connect the red 5 V wire to the key.** The GPIO pins are 3.3 V only.

Left-handed? Turn on **Settings > Swap paddles** instead of rewiring.

## Key cap on the top header

A key cap plugs into the 14-pin header on top of the CardputerZero. Build
instructions, the board layout and the printable case are in
[hardware/key-cap](../hardware/key-cap/README.md).

G14 and G15 work on the Grove port but never reach that header (nor does
G9), even when shorted to ground right in the socket, so the cap uses other
pins:

| Header pin | GPIO | Jack | Paddle |
| --- | --- | --- | --- |
| 1 | G26 | Tip | Dit |
| 3 | G23 | Ring | Dah |
| 4 | GND | Sleeve | Common |
| 5 | G22 | Tip switch (optional) | Plug detect |

Set **Settings > Keyer and keys > Key input** to **Key cap** and the app
reads G26/G23. Switch it back to **Grove port** for the Grove cable. The
change takes effect right away. G26 and G23 are plain GPIO unless the
CardputerZero's header USB switch is turned on, which nothing here does.

The app debounces both inputs by 2 ms. That filters contact bounce and the
short blips a plug makes going in or out (about 0.5 ms when measured), but a
plug held half in, shorting tip or ring to the sleeve for longer, can still key.

## Freeing the Grove pins

G14 and G15 are the Pi's UART pins (TXD and RXD). If a serial console or
another program holds them, the status line in **Send > Free keying** shows
"Grove pins busy". To check and free them:

```sh
# Is a serial console on the UART?
cat /boot/firmware/cmdline.txt   # look for console=serial0,115200
# If so, remove that console= entry, then reboot.

# Who holds the lines?
gpioinfo gpiochip0 | grep -E 'line +1[45]:'
```

The Grove port can also be switched between I2C and UART with G4; the app
does not need either mode, only plain GPIO.

## Test it

Open **Send > Free keying** and key a few characters. The decoded text
appears on screen, and the line at the top shows the keyer mode and your
speed. If dits and dahs are swapped, turn on **Swap paddles**.

To use other pins, start the app with `CM_GPIO_DIT` and `CM_GPIO_DAH` set to
the line numbers. They override the Key input setting.
