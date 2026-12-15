# Key adapter: paddles, bugs and straight keys

A thumb-sized board that puts a standard 3.5 mm key jack on the
CardputerZero's Grove port. It takes an iambic paddle, a single-lever
paddle, a bug, a straight key or a sideswiper (cootie), with a stereo or a
mono plug.

![Wiring](images/wiring.svg)

There are two ways to build it:

| | Quick build | PCB build |
| --- | --- | --- |
| What it is | Grove cable soldered to a 3.5 mm jack, two resistors in heat-shrink | 22 x 28 mm board in a printed case |
| Parts cost | About $3 | About $5 (plus about $2 for five boards) |
| Protection | Current limiting | Current limiting, RF filter, ESD clamp |
| Time | 15 minutes | 30 minutes, plus PCB delivery |

Both are electrically the same to the app: Tip pulls G14 (dit) to ground,
Ring pulls G15 (dah) to ground, Sleeve is ground. The app turns on the
GPIO pull-ups, so no power is taken from the Grove port.

## Schematic

![Schematic](images/schematic.svg)

| Part | Why it is there |
| --- | --- |
| R1, R2: 1 kΩ | Limits current into the GPIO if a key cable picks up static or RF, or if something is plugged in the wrong jack. The GPIO's internal pull-up is about 50 kΩ, so 1 kΩ keeps a closed contact well under 0.1 V. |
| C1, C2: 1 nF C0G | With R1/R2 a low-pass filter (corner about 160 kHz) that keeps RF from a nearby transmitter out of the GPIO. The pull-up recharges it in about 0.1 ms, which is nothing at Morse speeds (a dit at 60 WPM is 20 ms). |
| D1: PESD5V0S2BT | Clamps static discharge from a hand on the paddle to ground, right at the jack. 5 nA leakage, so it does not load the weak pull-ups. |

The red 5 V wire is soldered to an isolated pad so it is anchored and
insulated. It connects to nothing.

## Bill of materials

| Ref | Qty | Part | Example part number | Notes |
| --- | --- | --- | --- | --- |
| J1 | 1 | 3.5 mm stereo jack, PCB, horizontal | CUI / Same Sky SJ1-3523N (Digi-Key CP1-3523N-ND) | Stereo (TRS) even for a straight key |
| J2 | 1 | Grove / HY2.0 4-pin cable, 10 or 20 cm | M5Stack or Seeed Grove cable | One end cut off; the other plugs into the CardputerZero |
| R1, R2 | 2 | 1 kΩ, 0805, 1 % | Any | |
| C1, C2 | 2 | 1 nF, 50 V, C0G, 0805 | Any | X7R also works |
| D1 | 1 | PESD5V0S2BT, SOT-23 | Nexperia PESD5V0S2BT,215 (LCSC C49338) | Optional: leave it off and the board still works |
| | 1 | Zip tie, 2.5 mm wide | | Strain relief through the two slots |
| | 1 | PCB, 22 x 28 mm, 2 layers, 1.6 mm | Gerbers in [pcb/fab](pcb/fab) | |
| | 1 | Printed case (base + lid) | STLs in [enclosure](enclosure) | |

Quick build only: a 3.5 mm stereo panel jack or an inline socket with solder
tags, two 1 kΩ through-hole resistors and heat-shrink.

## Quick build (no PCB)

1. Cut a Grove cable about 10 cm from one plug. Strip 3 mm off the yellow,
   white and black wires.
2. Cut the **red** wire short and cover it with heat-shrink or tape. It
   must not touch anything.
3. Solder a 1 kΩ resistor between the **yellow** wire and the jack's **Tip**
   tag, and another between the **white** wire and the **Ring** tag. Slide
   heat-shrink over each.
4. Solder the **black** wire to the **Sleeve** tag.
5. Test as described below.

You can leave the resistors out (wire straight through, as in
[docs/wiring.md](../../docs/wiring.md)), but they are cheap protection for
the CardputerZero.

## PCB build

### Ordering the board

Upload [pcb/fab/key-adapter-gerbers.zip](pcb/fab/key-adapter-gerbers.zip)
to any PCB service (JLCPCB, PCBWay, OSH Park, Aisler). The defaults are
fine: 2 layers, 1.6 mm, HASL or ENIG, any colour. The board passes KiCad's
design rule check with 0.2 mm track and space ([drc-report.txt](pcb/drc-report.txt)).

For factory assembly of the small parts, use the placement file
[pcb/fab/key-adapter-pos.csv](pcb/fab/key-adapter-pos.csv) with the LCSC
numbers from the bill of materials, then solder J1 and the cable yourself.

### Soldering

All the small parts are on the top, the side with the W B Y R labels.

1. Solder D1, R1, R2, C1 and C2. 0805 parts are easy with a fine tip and
   tweezers. R1 and R2 are the long ones beside the jack; C1 and C2 are at
   the outer edges.
2. Solder the jack J1. Its plastic pegs locate it; its opening faces off
   the bottom edge.
3. Cut the Grove cable about 10 cm from one plug and strip 2 mm. Push each
   wire into its hole **from the top** and solder from below:

   | Pad label | Wire | Signal |
   | --- | --- | --- |
   | W | White | G15, dah (ring) |
   | B | Black | Ground (sleeve) |
   | Y | Yellow | G14, dit (tip) |
   | R | Red | 5 V, not connected |

4. Thread a zip tie through the two slots above the pads and over the
   cable, pull it snug and trim it. This takes the strain off the joints.
5. Check with a meter before plugging in: Y to B and W to B should read
   open; with a plug from your paddle inserted and a paddle pressed, the
   matching pin should read near 1 kΩ to B. R should read open to every
   other pad.

### Case

[enclosure/key-adapter-case.scad](enclosure/key-adapter-case.scad) is an
OpenSCAD model; ready-made STLs are
[key-adapter-base.stl](enclosure/key-adapter-base.stl) and
[key-adapter-lid.stl](enclosure/key-adapter-lid.stl). Outside size is
about 26 x 32 x 11 mm.

![Case](images/case.png)

- Print both parts as oriented in the STLs (flat face down), PLA or PETG,
  0.2 mm layers, no supports.
- Drop the board into the base with the jack in the round notch and the
  cable in the square notch. Press the lid on: its lip is a friction fit
  and two pins hold the board down. A drop of glue or a turn of tape keeps
  it shut for good.
- The jack hole is split between base and lid at the height of the jack's
  axis (2.6 mm above the board for the SJ1-3523N). If you use a different
  jack, change `jack_axis` and `jack_d` at the top of the file.

![PCB, top and bottom](images/pcb.png)

## Using it

1. Plug the Grove plug into the CardputerZero's Grove port and your key
   into the jack.
2. Open **Settings > Keyer mode** and pick:
   - **Iambic B** (or A, or **Ultimatic**) for a twin-lever paddle.
   - **Iambic B** for a single-lever paddle as well (it never squeezes).
   - **Straight key** for a straight key, a bug or a sideswiper.
3. Open **Send > Free keying** and send a few letters. The top line shows
   "Paddle on Grove" when the pins are working.
4. If dits and dahs are the wrong way round, turn on **Settings > Swap
   paddles**.

### Bugs, straight keys and mono plugs

A bug makes its own dits mechanically, so electrically it is a straight
key: use **Straight key** mode.

Many straight keys and bugs come with a **mono** plug. In a stereo jack a
mono plug shorts Ring to Sleeve, which would hold the dah line closed. The
app handles this: in Straight key mode any contact that stays closed for
more than 2 seconds is ignored until it opens, so after a short tone when
you plug in, the key works normally. (The same rule means holding the key
down for more than 2 seconds stops the tone.)

In Straight key mode both Tip and Ring key the tone, so a sideswiper with
a stereo plug works too.

### Troubleshooting

| Symptom | Fix |
| --- | --- |
| "Grove pins busy" on the Free keying screen | A serial console holds G14/G15. See [docs/wiring.md](../../docs/wiring.md#freeing-the-grove-pins). |
| A tone that never stops in an Iambic mode | The plug is mono. Use Straight key mode, or a stereo plug. |
| Nothing at all | Check the Grove plug is fully seated, and that Y goes to Tip and B to Sleeve with a meter. |
| Dits and dahs swapped | **Settings > Swap paddles**. |

## Rebuilding the design files

Everything is generated from scripts, so a change is an edit plus a rerun.
It needs KiCad 7 and its footprint library (`apt install kicad
kicad-footprints`), and OpenSCAD for the case.

```sh
tools/make_fab.sh                 # PCB, DRC report, Gerbers, drill, placement
python3 tools/make_drawings.py images   # schematic.svg and wiring.svg
openscad -D 'part="base"' -o enclosure/key-adapter-base.stl enclosure/key-adapter-case.scad
openscad -D 'part="lid"'  -o enclosure/key-adapter-lid.stl  enclosure/key-adapter-case.scad
```

`pcb/key-adapter.kicad_pcb` opens in KiCad 7 or later if you want to edit
the board by hand instead.

## Not yet verified

The design passes DRC and the case renders, but no board has been built
yet. Before ordering many, build one and check:

- that the SJ1-3523N's axis height (2.6 mm) matches the case's jack hole;
- that a 20 cm Grove cable fits the case's cable notch (3 x 5.5 mm).
