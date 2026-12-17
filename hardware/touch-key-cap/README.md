# Touch key cap: key jack and touch paddle on a custom PCB

A cap for the CardputerZero's top EXT header, on a custom PCB in a printed
case. It has a 3.5 mm key jack on the left and a touch paddle on the right:
one touch pad on the front face (dit) and one on the back face (dah), so you
pinch the right end of the cap like a paddle.

> **Status: designed, not yet built.** The boards pass KiCad's electrical
> design-rule check, the schematic's netlist matches the board, the firmware
> builds and its logic tests pass. No board has been made or tested yet. See
> [Check on the first build](#check-on-the-first-build).

![Main board, top](images/main-top.png)

## How it works

A small microcontroller (STM32F042K6) sits between the jack, the pads and the
device:

- **Touch.** The STM32's touch-sensing block reads each pad in under 1 ms.
  Stand-alone touch chips take 60 to 100 ms to respond, which is too slow
  for keying.
- **Any wiring.** Tip, ring and sleeve each have their own MCU pin, so any of
  the three can be the key's common. The usual cases are found on their own
  (table below), and the rest can be set over I2C.
- **Plug detect.** The jack's two switch contacts tell the MCU whether a plug
  is in. With no plug, the jack's lines are ignored.
- **To the device** it looks exactly like a paddle: G26 low = dit, G23 low =
  dah, as with the protoboard cap. Touch and jack are combined, so either one
  works at any time. G22 goes low while a key is plugged in.
- **Settings and status** over I2C at address `0x5B` (G2/G3). The app doesn't
  need this; it is there for wiring overrides and touch tuning.

So the app needs no changes: choose **Settings > Keyer and keys > Key input >
Key cap**, as for the protoboard cap.

| Plugged in | What the cap does |
| --- | --- |
| Paddle, stereo plug, sleeve common (the usual) | Tip = dit, ring = dah |
| Paddle wired the other way round | Works; turn on **Swap paddles** in the app (or the jack swap bit below) |
| Straight key, bug or sideswiper on a stereo plug | Works. Use the app's **Straight key** mode for all three: it keys on either contact for as long as it is closed, which is what a bug's mechanical dits and a sideswiper need. The paddle modes would replace them with timed elements |
| Straight key on a **mono** plug (ring shorted to sleeve) | Found when you plug in: the shorted ring is ignored and the tip keys |
| Key wired across tip and ring only | Counts as dit |
| A paddle held closed while you plug in | That contact is ignored until you let go, then works |
| Common on the tip or the ring | Set `common` (register 0x10) to 2 (tip) or 3 (ring) |
| Nothing plugged in | Jack ignored; touch pads still work |

## Files

| Path | What it is |
| --- | --- |
| `main/touch-key-cap.kicad_sch`, `.kicad_pcb` | Main board, KiCad 7 |
| `pad/touch-pad.kicad_pcb` | Touch pad board (make two) |
| `schematic.pdf` | Main board schematic |
| `fab/touch-key-cap-gerbers.zip` | Main board gerbers and drill files |
| `fab/touch-pad-gerbers.zip` | Touch pad board gerbers and drill files |
| `fab/touch-key-cap-bom-jlc.csv`, `-cpl-jlc.csv` | JLCPCB assembly files for the main board (every part) |
| `fab/touch-pad-bom-jlc.csv`, `-cpl-jlc.csv` | JLCPCB assembly files for a touch pad board (its plug) |
| `case/touch-key-cap-case.scad` | Case source (OpenSCAD) |
| `case/touch-key-cap-plate.stl`, `-cover.stl` | Case parts, ready to print |
| `firmware/` | MCU firmware (C, no libraries), with `prebuilt/keycap-v1.hex` |
| `gen/` | The scripts that generate everything above from `gen/design.py` |
| `images/` | Board and case renders |

## Ordering the boards

**JLCPCB fits every part, so you don't solder anything.** The small SMD parts
go on by machine. The jack, the 2x7 header and the two sockets go on by JLC's
hand-soldering service, and each touch pad board gets its plug the same way.
All you do is flash the chip and put the case together.

JLCPCB is the cheaper choice for this. Its Economic assembly costs about $8 to
set up plus $1.50 for the stencil, every passive here is one of its "basic"
parts (no loading fee), and the through-hole parts add about $4 of labour plus
about $3 to load each "extended" part. PCBWay quotes assembly per job and
usually comes out well above that for boards this small. Expect roughly $50
to $70 at JLC for 5 main boards (2 assembled) and 5 touch pad boards (4
assembled), before shipping and import duty. Check the live quote; prices move.

### Main board (JLCPCB)

1. Go to jlcpcb.com, sign in, and click **Order now**. Drop in
   `fab/touch-key-cap-gerbers.zip`. It should read 2 layers, 80.45 x 17.9 mm.
2. PCB options: leave the defaults (FR-4, **1.6 mm**, HASL, any colour; green
   is cheapest). Quantity 5. Leave "Remove order number" at its default
   unless you'd like it off the board (a small fee).
3. Scroll down and switch on **PCB Assembly**. Choose **Economic**, **Top
   side**, PCBA quantity **2** (or 5). Tooling holes: "Added by JLCPCB" is
   fine. Click **Next**.
4. Upload `fab/touch-key-cap-bom-jlc.csv` as the BOM and
   `fab/touch-key-cap-cpl-jlc.csv` as the CPL. Click **Process BOM & CPL**.
5. The parts list: all 31 parts across 17 lines should be matched and ticked.
   U1 (STM32F042K6T6), U3 (SRV05-4), the jack and the headers are "extended"
   parts, at about $3 each to load. If a part shows as out of stock, see
   "If a part is out of stock" below. Ask me first if it's U1.
   Ignore a warning that JP1 and JP2 aren't in the BOM: they're jumper pads,
   copper only.
6. **The placement preview: check this one carefully.** For each part, the
   pin 1 marker on the part should line up with the pin 1 dot on the silk:
   - U1 (LQFP-32): the dot on the chip goes to the silk dot by pin 1.
   - U2 and U3 (SOT-23, SOT-23-6): the single-pin side faces as the silk shows.
   - D1 (LED): the cathode mark faces the silk bar.
   - J2 (jack): its opening faces the left edge of the board.
   - J4, J5 (sockets): J4's opening faces the screen-side long edge, J5's
     the back edge. They point in opposite directions.
   - J1 (2x7 header): on the **bottom** side, body against the board.
   If one is off, click it and rotate it by 90 or 180 degrees. Passives can
   go either way round. Through-hole parts drop into their holes anyway, so
   for them the preview only has to show the right side and direction.
7. If JLC says Economic assembly can't fit J1 on the bottom, either switch
   that order to Standard assembly (dearer), or delete the J1 line from the
   BOM and solder that one header yourself: 14 ordinary through-hole joints.
8. Add to cart. For product description choose something like "DIY /
   Hobby > Electronic module".

### Touch pad boards (same cart)

1. **Order now** again, drop in `fab/touch-pad-gerbers.zip` (25 x 11 mm,
   2 layers).
2. Change **PCB thickness to 1.0 mm**. That matters: the case slots and the
   socket height assume 1.0 mm. Quantity 5.
3. Switch on **PCB Assembly**: Economic, **Top side**, PCBA quantity **4**
   (two builds) or 2. Upload `fab/touch-pad-bom-jlc.csv` and
   `fab/touch-pad-cpl-jlc.csv`.
4. In the preview the plug sits near one end of the side with the "plug side
   faces in" text, pins standing straight up. It's ground, pad, ground, so
   it can't be the wrong way round.
5. Add to the same cart, so both ship together, and check out. JLC can take
   shipping and US duties at checkout ("DDP"), which avoids a bill at the
   door.

A build uses one main board and two pad boards.

### If a part is out of stock

| Part | Where | LCSC | Substitute |
| --- | --- | --- | --- |
| CUI SJ1-3525N 3.5 mm stereo jack, with tip and ring switches | J2 | C20182915 | Must match the footprint; ask me before swapping |
| 2x7 male header, 2.54 mm, 2.5 mm plastic spacer | J1 | C71397 | Any 2x7 straight male header, 2.54 mm |
| Right-angle 1x3 female socket, 2.54 mm, 2.5 mm body | J4, J5 | C22373927 | Any right-angle 1x3 female with a 2.5 mm body, 8.5 mm long |
| 1x3 male header, 2.54 mm, **SMD vertical** | J1 on each pad board | C41432921 | Samtec TSM-103-01-L-SV (C6886650) |

Order these too:

- An ST-Link V2 clone and four jumper wires, to flash the chip once.
- For the case: 2 M2 heat-set inserts (M2 x 3, 3.2 mm outside), 2 M2 x 8
  flat-head screws, and 2 M2 x 6 pan-head screws for the device's own inserts.

## Assembly

![Assembled boards, screen side](images/boards-assembled-front.png)
![Assembled boards, back](images/boards-assembled-back.png)

![Each touch pad board slides straight into its socket](images/touch-pads-assembly.gif)

![Main board, underside](images/main-bottom.png)

1. **Check the boards.** The main board's 2x7 header should be on the
   underside, long pins down. The jack and the two sockets are on top; trim
   their leads short on the underside if JLC left them long, so they clear
   the plate. Each touch pad board has its plug on the side marked "plug
   side faces in". The other side is the touch electrode, under solder mask.
2. **Touch pad boards.** The pinout is ground, pad, ground, so a board can't
   go in the wrong way round, and the same board fits front and back.
3. **Flash the firmware** (next section) before you close the case.
4. **Case.** Press the two heat-set inserts into the cover's bosses. Put the
   plate on the device (power off: caps aren't hot-swappable), with the tabs
   in the top-edge slots and the header through the slot. Push the main
   board's header into the socket. Plug a touch pad board into each socket,
   with its lower edge in the plate's groove, against the wall. Lower the
   cover over everything, then drive the two M2 x 8 screws up through the
   plate and board into the inserts. Last, the two M2 x 6 screws from the
   back through the tabs into the device.

Print both case parts top face down, without supports, in PETG or PLA. The
walls over the touch pads are 0.8 mm thick, with a shallow recess so you can
find each pad by feel. Thinner (`pad_wall`) is more sensitive.

![Case](images/case-assembly.png)

## Flashing the firmware

The SWD pads (J3, a row of six at the right end of the board) are, from the
square pad at the back: **3V3, BOOT0, SWDIO, SWCLK, NRST, GND**. Use any ST-Link (a $5 clone
works) with 4 wires: SWDIO, SWCLK, GND, NRST. Power the board from the
CardputerZero (cap fitted, device on) or from the ST-Link's 3.3 V pin.

```sh
cd firmware
make            # needs arm-none-eabi-gcc; or use prebuilt/keycap-v1.bin
make flash      # st-flash --reset write build/keycap.bin 0x08000000
```

STM32CubeProgrammer works too: write `prebuilt/keycap-v1.hex`. `make test`
runs the wiring and touch logic tests on your PC.

## Settings over I2C

From a shell on the CardputerZero (i2c-tools: `sudo apt install i2c-tools`):

```sh
i2cdetect -y 1                       # 5b should appear
i2cget -y 1 0x5b 0x02                # status
i2cset -y 1 0x5b 0x10 2              # common on the tip
i2cset -y 1 0x5b 0x1f 0xa5           # save settings (kept after power-off)
i2ctransfer -y 1 w1@0x5b 0x04 r8     # touch counts and baselines, for tuning
```

| Reg | Name | Meaning |
| --- | --- | --- |
| 0x00 | ID | Always `0x4B` ("K") |
| 0x01 | Version | Firmware version |
| 0x02 | Status | Bit 0 plugged in, 1 jack dit, 2 jack dah, 3 front pad touched, 4 back pad touched, 5 dit out, 6 dah out, 7 both pads present |
| 0x03 | Wiring | 0 nothing plugged, 1 learning, 2 stereo, 3 mono plug, 4 a contact stuck closed |
| 0x04-0x07 | Front pad | Count, then baseline (16-bit, low byte first) |
| 0x08-0x0B | Back pad | Count, then baseline |
| 0x10 | Common | 0 auto (default), 1 sleeve, 2 tip, 3 ring |
| 0x11 | Flags | Bit 0 swap jack dit/dah, 1 swap touch pads, 2 touch on, 3 jack on, 4 LED on. Default `0x1C` |
| 0x12 | Touch on | Threshold, tenths of a percent of the baseline. Default 25 (2.5 %) |
| 0x13 | Touch off | Release threshold. Default 15 (1.5 %) |
| 0x1F | Command | `0xA5` save, `0x5A` back to defaults, `0xC1` recalibrate the pads. Reads `0xA5` while a save is pending, `0` otherwise |

Saving writes flash, which pauses the chip (I2C and keying) for up to about
40 ms. So the cap waits until nothing has been keyed for 0.3 s before it
saves. Read 0x1F until it returns 0, and expect a read during the pause
itself to fail or repeat the last value; just retry it.

A touch lowers the count. If touches are missed, lower register 0x12. If the
pads key by themselves, raise it. The baseline follows slow drift
(temperature, humidity) by itself.

The cap's MCU never stretches the I2C clock (the Raspberry Pi's I2C has a
known problem with that), and nothing in the app needs I2C. If the MCU ever
upsets the device's I2C bus (keyboard, RTC, codec), cut the trace between
the pads of JP1 and JP2 to take it off the bus. Keying still works.

## Pins and signals

| MCU pin | Signal | Goes to |
| --- | --- | --- |
| PA0 | Dit out, open drain | Header pin 1, G26, through 100 R |
| PA1 | Dah out, open drain | Header pin 3, G23, through 100 R |
| PA2 | Key plugged in, open drain | Header pin 5, G22, through 100 R |
| PB6 / PB7 | I2C1 SCL / SDA | Header pins 10 / 8 (G3 / G2), through JP2 / JP1 |
| PB5, PB4, PB3 | Jack tip, ring, sleeve | Through 330 R, with an SRV05-4 ESD clamp and 1 nF at the jack |
| PA15, PF0 | Jack tip and ring switches | Through 1 k |
| PA12 / PA11 | Front pad / its sampling cap (TSC group 4) | 10 k in series, 22 nF |
| PA7 / PA6 | Back pad / its sampling cap (TSC group 2) | 10 k in series, 22 nF |
| PB1 | Status LED (low = on) | Blinks every 2 s while a key is plugged in, lights while keying |
| PA13, PA14, NRST, PB8 (BOOT0) | SWD | J3 |
| PA9 | Debug serial TX | Test pad TP1, underside |

Power is the header's 5V OUT (pin 6), through an XC6206 3.3 V regulator. The
header has no 3.3 V pin.

## Check on the first build

These are the parts of the design that depend on real parts or on the
device, and haven't been checked on hardware:

1. **Socket height.** The touch pad boards' plug height assumes the
   right-angle socket's hole centre is 1.27 mm above the main board. If
   yours differs, change `SOCKET_HOLE_Z` in `gen/design.py` (it moves the
   plug on the pad board) or shim the pad boards in the groove.
2. **Jack height.** The case's jack hole assumes the barrel centre is 3.0 mm
   above the board (`jack_axis_h` in the case file). Measure the SJ1-3525N
   you get.
3. **I2C address.** `0x5B` is free on the unit M5Stack documents (the bus has
   0x10, 0x32, 0x34, 0x4F and 0x68). Run `i2cdetect -y 1` with the cap off
   first to confirm.
4. **Touch thresholds** through the printed wall: read the counts (above)
   with and without a finger, and set register 0x12 to about half the drop.
5. **JLC part rotations** in the assembly preview.
6. **Fit of the right end.** The two sockets sit 0.8 mm apart, and the back
   one is close to the MCU. Their bodies don't touch on the drawing, but check
   that yours seat flat before soldering.

## Regenerating

Everything is generated from `gen/design.py` (parts, nets and positions):

```sh
python3 gen/make_sch.py          # schematic
gen/build_main.sh                # main board: place, route with Freerouting, pour, DRC
python3 gen/make_pad.py          # touch pad board
python3 gen/make_case_params.py  # board positions for the case
gen/make_fab.sh                  # gerbers, BOM, CPL
```

Needs KiCad 7 (its Python module), Java 25 and Freerouting 2.6 for
the routing step, and OpenSCAD for the case.
