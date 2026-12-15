# Paddle and straight key wiring

For a protected, boxed adapter (PCB, case and build guide), see
[hardware/key-adapter](../hardware/key-adapter/README.md). The plain wiring
below works too.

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

Straight keys and bugs often have a mono plug, which shorts the ring to
ground. In **Straight key** mode the app ignores any contact closed for more
than 2 seconds, so the key works after a short tone at plug-in.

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
the line numbers.
