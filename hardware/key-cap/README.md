# Key cap: a 3.5 mm key jack on the top header

A small cap that plugs into the 14-pin EXT header on top of the
CardputerZero and gives you a 3.5 mm jack for a paddle, straight key, bug or
sideswiper. It is built on a 2 x 8 cm protoboard and held in a 3D-printed
plate and cover, fastened like M5Stack's own caps.

Files here:

| File | What it is |
| --- | --- |
| `images/protoboard-layout.png` | Where every part and wire goes |
| `key-jack-cap-plate.stl` | The plate (bottom part) |
| `key-jack-cap-plate-noposts.stl` | The plate without the LEGO-hole posts, like M5Stack's own caps |
| `key-jack-cap-cover.stl` | The cover (top part) |
| `key-jack-cap.scad` | OpenSCAD source for both, with the sizes to adjust |
| `images/` | Step pictures. They are renders of a model, not photos, and part sizes are typical |

## What we learned about the header

These came from testing a real CardputerZero. They decide which pins the
cap uses.

- **G14, G15 and G9 do not reach the EXT header** on the unit we tested.
  Shorting them straight to ground in the socket changed nothing, while G14
  and G15 work fine on the Grove port. So the cap cannot use the Grove pins.
- **G26, G23 and G22 do work** on the header. The cap uses G26 for dit,
  G23 for dah and G22 for plug detect.
- G26 and G23 are plain GPIO unless the CardputerZero's HAT switch (on its
  I/O expander) turns them into the header's USB data pair. Nothing in the
  app or the cap turns that switch on, so leave it alone.
- Other pins are taken: G7 is held as an output, G13 is the IR receiver,
  G10 and G11 drive the display, and G2 and G3 are I2C.
- **Pin positions.** Looking down on the device with the screen toward
  you, read the label beside the socket as a map: G26 (pin 1) is at the
  front right and 5V IN (pin 2) behind it, G7 (pin 13) is at the front left
  and G15 (pin 14) behind it. So the odd pins are in the row nearer the
  screen, and pins 1 and 2 are at the end away from the jack.

The full header, as M5Stack documents it:

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | **G26 (dit)** | 2 | 5V IN |
| 3 | **G23 (dah)** | 4 | **GND** |
| 5 | **G22 (plug detect)** | 6 | 5V OUT |
| 7 | G11 (SPI clock, display) | 8 | G2 (I2C SDA) |
| 9 | G10 (SPI MOSI, display) | 10 | G3 (I2C SCL) |
| 11 | G9 (SPI MISO) | 12 | G14 (UART TX) |
| 13 | G7 (SPI CS1) | 14 | G15 (UART RX) |

## Parts

- 2 x 8 cm protoboard, 6 x 28 holes (lettered A to Z, then A, B), numbered 1 to 6. This guide calls the column by the cut edge A
- A 5-pin 3.5 mm stereo jack
- Two 7-pin strips of male header, side by side, to make the 2 x 7
- R1, R2, R3: 1 k (470 to 2.2 k works)
- C1, C2: 1 nF ceramic (1 to 10 nF; not 100 nF, which slows the edges)
- Hookup wire, and a bare wire for the ground bus
- The two printed parts
- 2 M2 heat-set inserts (M2 x 3, 3.2 mm outside), 2 x M2 x 5 flat-head (countersunk) screws and 2 x M2 x 6 pan-head screws for the device's own cap inserts

The circuit is the same as a Grove key adapter: 1 k in series with each
contact and 1 nF to ground at the jack end. The app turns on the internal
pull-ups, and a key press pulls the line to ground.

## 1. Identify the jack's pins

Use a meter in continuity mode with a stereo plug pushed in. Find the pins
that beep to the plug's tip (T), ring (R) and sleeve (S). Then pull the
plug and check the other two pins:

- **Case A (most common):** one extra pin beeps to T and the other to R
  with no plug in, and both open when a plug goes in. These are the tip
  switch (TS) and ring switch (RS). Wire it as drawn.
- **Case B:** the two extra pins connect only to each other (or to S) and
  change state when you plug in. That is an isolated detect switch: wire
  one to the ground bus and the other to R3, in place of TS.

The common XUGERIP 5-pin breakout is Case A:

| Jack pin | What it is | Goes to |
| --- | --- | --- |
| 1 | Sleeve | Ground bus (H3), then header pin 4 |
| 2 | Ring | R at F5: C2, then R2 to header pin 3 (G23, dah) |
| 3 | Ring switch | Nothing |
| 4 | Tip switch | TS at E6: R3 to header pin 5 (G22), plug detect |
| 5 | Tip | T at E1: C1, then R1 to header pin 1 (G26, dit) |

The jack's legs usually miss the 2.54 mm grid. Bend them, or use a short
clipping or wire from each leg to its hole.

## 2. Trim the board and fit the header

![Cut line and header holes](images/01-trim-and-header-spots.png)

1. Cut 4 mm off the A end, leaving a 76 mm board.
2. Power the CardputerZero off. M5Stack caps are not hot-swappable.
3. Press the printed plate onto the device: its two tabs go into the slots
   in the top edge, and the posts (if your plate has them) into the LEGO holes.
4. Push the two 7-pin strips, long ends down, through the plate's slot into
   the header socket.
5. Lay the board over them with the header at columns L to R, rows 2 and 3,
   and the A end at the jack end. Row 1 is the screen side. What matters is
   that the header's middle pin sits 14 holes in from the hole column nearest
   the cut edge (O here). If your board is lettered the other way, count from
   the cut end: on a 28-column A to Z, A, B board cut at the B end, that puts
   the header at K to Q. Mirror every other hole in this guide the same way
   (on that board, ground is L3, not Q3), or just relabel the board so the
   column by the cut edge is A.
6. Tack one pin at each end, lift the board off, and solder the rest away
   from the device.

With the board that way round, the header holes are:

| Hole | Pin | Hole | Pin |
| --- | --- | --- | --- |
| R2 | 1, G26 (dit) | R3 | 2, 5V IN |
| Q2 | 3, G23 (dah) | Q3 | 4, GND |
| P2 | 5, G22 (detect) | P3 | 6, 5V OUT |
| O2 to L2 | 7 to 13, unused | O3 to L3 | 8 to 14, unused |

Before you solder wires, confirm with a meter that Q3's socket hole beeps
to the USB-C shell. That one is ground.

## 3. Solder the parts

![Protoboard layout](images/protoboard-layout.png)

1. **Header** at columns L to R, rows 2 and 3. Leave rows 1 and 4 empty
   from L to R so nothing sits next to the 5 V pins.
2. **Jack** at columns A to E, rows 2 to 5, its front sticking out 2 mm
   past the cut edge (the case expects this; see `jack_front`).
   Its legs go to T at E1, S at H3, R at F5 and TS at E6.
3. **Ground bus:** bare wire on the underside along row 3, from F to J. S
   joins it at H3.
4. **C1** from F1 to F3 (T to the bus). **C2** from G5 to G3 (R to the bus).
5. **R1** on row 1 from G1 to K1. **R2** on row 5 from H5 to M5. **R3** on
   row 6 from F6 to J6.
6. **Insulated wires,** soldered to the tops of the header pins:
   - DIT: K1 to pin 1 (G26) at R2
   - DAH: M5 to pin 3 (G23) at Q2
   - DET: J6 to pin 5 (G22) at P2
   - Ground: the end of the bus at J3 to pin 4 at Q3
7. The 5 V pins (R3 and P3) connect to nothing. Solder them for strength
   only, and keep the solder on pin 4 (Q3) and pin 6 (P3) apart.
8. Trim leads short on the underside so they stay clear of the plate.

![All parts fitted](images/04-all-parts.png)
![Underside](images/06-underside-joints.png)

## 4. Check it with a meter

With the cap off the device and nothing in the jack:

| Between | Should read |
| --- | --- |
| Pin 1 (R2) and jack T | About 1 k |
| Pin 3 (Q2) and jack R | About 1 k |
| Pin 4 (Q3) and jack S | 0 |
| Pin 5 (P2) and jack TS | About 1 k |
| Pin 2 or 6 and anything | Open |
| Pin 1 or 3 and pin 4, paddle plugged in, nothing pressed | Open (may beep for an instant as the caps charge) |
| Pin 1 and pin 4, dit paddle held | About 1 k |

## 5. Print and assemble the case

Print both parts top face down, without supports, in PETG or PLA.

- **Plate:** a 2.4 mm floor that sits flat on the device's top edge, no
  thicker than the header's plastic spacer. It thins to 1 mm under the
  board to clear the joints. Underneath it has:
  - **Two tabs** that drop into the slots in the device's top edge, 14 mm
    in from each end. This is how M5Stack's own caps are held. Each slot
    is open to the top and the back, and ends at a small M2 insert set
    about 12 mm into the case, 3.7 mm below the top. The tab sits against
    it, and a screw from the back holds it there.
  - **Two posts** for the LEGO holes, plain close-fit pins (4.72 mm in a
    4.85 mm hole) with no bead or split, so nothing can snap off. They're
    optional: M5Stack's caps have none. `key-jack-cap-plate-noposts.stl`
    leaves them off (`use_posts = false`).
- **Cover:** a shell over the board that comes down to the device on three
  sides. The jack end is open just enough for the board edge and the jack,
  which stand 0.5 mm proud. Four posts inside press the board onto the
  plate. Two bosses at the far end take M2 heat-set inserts. There are no
  clips: the plate and cover just sit together until they're screwed.

![Plate](images/07-plate-posts.png)
![Cover](images/08-cover-inside.png)

To assemble:

1. Press the two heat-set inserts into the cover's bosses with a soldering
   iron, flush with the end of the boss.
2. Set the board in the plate with the header through the slot, and lay
   the cover over it.
3. Turn it over and drive the two M2 x 5 flat-head screws up through the
   plate into the inserts. Plate, board and cover are now one unit.
4. With the device off, push the cap straight down. The header goes into
   the socket and the tabs drop into the slots.
5. From the back, put an M2 x 6 pan-head screw down each slot, through the
   tab and into the insert. A long, thin screwdriver helps.

![Tab in its slot, seen from the back](images/13-pocket-tab.png)

To take it off, undo the two back screws and lift the cap straight up in
one piece.

![Exploded view](images/14-exploded.png)
![Finished cap](images/11-cover-on.png)

If your parts differ, adjust the numbers at the top of `key-jack-cap.scad`
and export again: `header_gap`, `board_l` (76.4), `board_w` (19.0),
`jack_front` (-2.0, the jack overhangs the board edge by 2 mm), `jack_proud`,
`jack_body_w`/`jack_body_h`, `jack_axis_h`, `parts_h` (raise to 8 if your
disc caps are taller than 5 mm), `post_d`/`post_flats` for the pin fit (lower them if the pins are
tight), `insert_hole` for your inserts, `pocket_tab_*` for the tabs, `slip` for the plate-to-cover fit, and `jack_side` to mirror it.

## 6. Use it

1. Turn the device on with the cap fitted.
2. In **Settings > Keyer and keys > Key input**, choose **Key cap**. The
   change takes effect at once.
3. Open **Send > Free keying**. The top line should say
   `Paddle on key cap (G26/G23)`. Key a few characters.
4. Pick the **Keyer mode**: Iambic A or B or Ultimatic for a paddle,
   Straight key for a key, bug or sideswiper. If dits and dahs are swapped,
   turn on **Swap paddles**.

Switch **Key input** back to **Grove port** to use a Grove cable instead.
Don't use both at once.

The app debounces both lines by 2 ms. That filters contact bounce and the
short blips a plug makes going in or out, but a plug held half in can
still key.

To test the lines without the app, close the app first (it holds the
lines), then run:

```sh
gpiomon --num-events=10 gpiochip0 26 23 22
```

Each paddle should move only its own line.

## Plug detect

R3 and G22 let the app see whether a key is plugged in. The app doesn't
use it yet, and the cap works without it. With a Case A jack, the tip
spring touches TS when nothing is plugged in. Driving G22 low and reading
G26 then shows low with no plug and high with a plug in. We confirmed this
on the real cap.
