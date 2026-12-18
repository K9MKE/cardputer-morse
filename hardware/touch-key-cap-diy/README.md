# Touch key cap, hand-solder version

This is the [touch key cap](../touch-key-cap/README.md) redesigned so you can
build all of it at home with an ordinary soldering iron. It's the same cap:
same case, same touch pad boards, same jack, header and socket positions,
same behaviour, and the same I2C registers. Two things change:

- **No factory assembly.** You order bare boards and solder every part
  yourself. The smallest parts are 1206 resistors and capacitors (3.2 x 1.6
  mm, on enlarged hand-solder pads), a SOT-23 regulator, and the MCU in
  SOP-16 with 1.27 mm pin spacing. Nothing needs hot air, paste or a stencil.
- **A much cheaper chip.** A WCH CH32V003A4M6 (about $0.15 at LCSC)
  replaces the STM32F042K6 (about $5). It reads touch through its ADC
  in microseconds, so keying is as fast as before.

> **Status: designed, not yet built.** The board passes KiCad's design-rule
> check with no unrouted or clearance errors, the schematic's netlist matches
> the board, the firmware builds (about 4.7 KB of the chip's 16 KB) and the
> key-logic tests pass. Nothing has been made or run on hardware yet, and
> this firmware is new code for a new chip, so expect a little tuning on the
> first build. See [Check on the first build](#check-on-the-first-build).

![Main board, top: where every part goes](images/main-top.png)

![Assembled boards](images/boards-assembled-front.png)

## What's different from the factory-assembled cap

| | Factory-assembled cap | This version |
| --- | --- | --- |
| MCU | STM32F042K6T6, LQFP-32 (0.8 mm pitch), ~$5 | CH32V003A4M6, SOP-16 (1.27 mm pitch), ~$0.15 |
| Passives | 0603, placed by JLCPCB | 1206 on hand-solder pads, by you |
| Assembly | JLCPCB fits the SMD parts (~$15 in fees) | Bare boards only; you fit everything |
| Touch sensing | STM32 TSC block with two 22 nF sampling caps | ADC on the pad's charging curve; no sampling caps |
| Jack switches | Tip and ring switches on separate pins | Both on one pin (they are only ever read together) |
| Programmer | ST-Link (4 wires) | WCH-LinkE (3 wires: 3V3, SWIO, GND) |
| Main board parts | 26 SMD parts and 4 connectors | 19 SMD parts and 4 connectors |
| Case, touch pad boards | | Unchanged: print and order the same ones |

The app needs no changes. Choose **Settings > Keyer and keys > Key input >
Key cap**, as for the other caps. The wiring table in the
[touch key cap README](../touch-key-cap/README.md#how-it-works) (paddles,
bugs, straight keys, mono plugs, any common) applies exactly.

## Files

| Path | What it is |
| --- | --- |
| `main/touch-key-cap-diy.kicad_sch`, `.kicad_pcb` | Main board, KiCad 7 |
| `schematic.pdf` | Main board schematic |
| `fab/touch-key-cap-diy-gerbers.zip` | Main board gerbers and drill files |
| `fab/touch-key-cap-diy-bom.csv` | Every part, with LCSC numbers, in fitting order |
| `firmware/` | MCU firmware (C, no libraries), with `prebuilt/keycap-diy-v1.bin` and `.hex` |
| `gen/` | The scripts that generate the board, schematic, gerbers, BOM and renders from `gen/design.py` |
| `images/` | Board renders and the part placement map |
| `../touch-key-cap/fab/touch-pad-gerbers.zip` | Touch pad boards (shared with the factory-assembled cap) |
| `../touch-key-cap/case/` | Case parts (shared) |

## What to order

### Boards (bare, no assembly)

At jlcpcb.com (or any board house), two orders in one cart:

1. **Main board:** drop in `fab/touch-key-cap-diy-gerbers.zip`. It should
   read 2 layers, 80.45 x 17.9 mm. Leave the defaults: FR-4, **1.6 mm**,
   HASL, any colour. Quantity 5. **Leave PCB Assembly off.**
2. **Touch pad boards:** drop in `../touch-key-cap/fab/touch-pad-gerbers.zip`.
   Change **PCB thickness to 1.0 mm** (the case and socket height depend on
   it). Quantity 5. No assembly.

At the time of writing that's about $2 per design for 5 boards, plus
shipping. One build uses one main board and two pad boards, so one order
makes five keyers' worth of boards.

### Parts

`fab/touch-key-cap-diy-bom.csv` lists every part with its LCSC number; paste
it into LCSC's BOM tool, or buy the equivalents anywhere. One build:

| Qty | Part | Where | LCSC |
| --- | --- | --- | --- |
| 1 | CH32V003A4M6 MCU, SOP-16 | U1 | C5346357 |
| 1 | XC6206P332MR 3.3 V regulator, SOT-23 | U2 | C5446 |
| 1 | 100 nF capacitor, 1206 | C1 | C24497 |
| 2 | 1 uF capacitor, 1206 | C7, C8 | C1848 |
| 3 | 1 nF capacitor, 1206 | C9, C10, C11 | C153290 |
| 4 | 1 k resistor, 1206 | R2, R3, R4, R11 | C4410 |
| 3 | 100 R resistor, 1206 | R5, R6, R7 | C17901 |
| 3 | 330 R resistor, 1206 | R8, R9, R10 | C17930 |
| 1 | Green LED, 1206 | D1 | C14641 |
| 1 | CUI SJ1-3525N 3.5 mm stereo jack with tip and ring switches | J2 | C20182915 |
| 1 | 2x7 male header, 2.54 mm | J1 | C71397 |
| 2 | Right-angle 1x3 female socket, 2.54 mm, 2.5 mm body | J4, J5 | C22373927 |
| 2 | 1x3 male header, 2.54 mm, SMD vertical | one per touch pad board | C41432921 |

LCSC sells passives in strips of 50 or 100, so the parts for one cap come to
a few dollars and cover several more. The resistor and capacitor values
aren't critical: any 1206 part of that value works, and 0805 parts also fit
the 1206 pads. Prices move; check the live ones.

Also for the case: 2 M2 heat-set inserts (M2 x 3, 3.2 mm outside), 2 M2 x 8
flat-head screws, and 2 M2 x 6 pan-head screws, as in the
[touch key cap README](../touch-key-cap/README.md#parts-you-solder).

### Tools

- A temperature-controlled soldering iron with a small chisel or bevel tip.
- Thin solder (0.5 to 0.6 mm), flux (a pen or gel), fine tweezers, and
  solder wick for clearing bridges on the MCU.
- A **WCH-LinkE** programmer (about $5 to $8; make sure it is the "E"
  model) and three jumper wires, to flash the MCU once.
- A magnifier or a phone camera helps when checking the MCU's joints.

## Soldering

Work from the smallest, flattest parts to the tallest, so nothing gets in
the way of the iron. Use `images/main-top.png` as the placement map: every
part sits on the top side except the 2x7 header.

1. **U2, the regulator (SOT-23).** Tin one pad, slide the part in with
   tweezers while reheating it, check it's square, then solder the other
   two pins.
2. **U1, the MCU (SOP-16).** Pin 1 is marked by a dot or notch on the chip;
   it goes to the corner with the triangle on the silk (toward the header,
   on the back-pad side). Tin one corner pad, place the chip, reheat that
   pad, and check every pin sits on its pad before going on. Solder the
   opposite corner, then the rest. Flux and drag the iron along each row if
   you prefer; clear any bridge with wick and flux. Check under a magnifier
   that no two pins are joined.
3. **The 1206 resistors and capacitors.** Tin one pad, place the part,
   reheat, then solder the other end. None of them have a polarity. Values:
   1 uF at C7 and C8, 100 nF at C1, 1 nF at C9 to C11, 1 k at R2, R3, R4
   and R11, 100 R at R5 to R7, 330 R at R8 to R10.
4. **D1, the LED.** It has a polarity: the cathode (usually marked with a
   green line or a T on the underside) goes to the pad on the right in the
   placement map, toward the board's far end.
5. **J4 and J5, the right-angle sockets.** Sit them flat, openings toward
   the long edges (each toward its own pad board's wall), and solder from
   the underside. Trim the leads short so they clear the case plate.
6. **J2, the jack.** Sit it flat with its nose at the board's left end;
   solder from the underside and trim.
7. **J1, the 2x7 header, on the underside.** Long pins down, plastic spacer
   against the board, soldered from the top.
8. **Touch pad boards.** Solder each one's SMD 1x3 header on the side marked
   "plug side faces in", as for the factory-assembled cap: tack one end pad,
   check the header is square, then solder the other two.

The two solder jumpers (JP1, JP2) come bridged by copper: leave them alone.
The three pads at the right end (J3) are for the programmer and stay empty.

Before you power it, check with a meter that +5V (header pin 6) and the 3V3
pad of J3 aren't shorted to GND (header pin 4).

## Flashing the firmware

The three pads at the right end of the board, labelled on the silk, are
**3V3, DIO, GND** from the square pad. Connect the WCH-LinkE's 3V3, SWDIO
and GND to them (hold a 3-pin header in the holes, or tack wires on). The
LinkE powers the board from its 3V3 pin, so the cap doesn't need to be on
the device.

Use either:

- **minichlink**, from [ch32fun](https://github.com/cnlohr/ch32fun) (Linux,
  macOS, Windows): `minichlink -w firmware/prebuilt/keycap-diy-v1.bin flash -b`.
  From `firmware/`, `make flash` does the same with a fresh build.
- **WCH-LinkUtility** (Windows, from WCH): pick CH32V003, open
  `firmware/prebuilt/keycap-diy-v1.hex`, and program.

To build it yourself you need a RISC-V GCC (`sudo apt install
gcc-riscv64-unknown-elf` on Debian or Ubuntu):

```sh
cd firmware
make            # build/keycap.bin and .hex
make test       # the wiring and touch logic tests, on your PC
make flash      # minichlink with a WCH-LinkE
```

Flash before you close the case: the programming pads are inside it.

## The case

Print the shared case from `../touch-key-cap/case/` and assemble it as in
the [touch key cap README](../touch-key-cap/README.md#assembly), step 4
onward. This board keeps the same outline, screw holes, header, jack,
socket and LED positions, and its through-hole pins all sit where the
plate already has relief, so nothing in the case changes. The LED is 0.25
mm nearer the middle than on the factory-assembled board, still under the
cover's light hole.

## Settings over I2C

The register map, address (`0x5B`) and commands are the same as the
[factory-assembled cap's](../touch-key-cap/README.md#settings-over-i2c), so
the same `i2cget`/`i2cset` commands work. Two differences:

- **Touch counts** (registers 0x04 to 0x0B) are sums of 24 ADC readings of
  the pad's charging curve, from 0 to 24552. As before, a touch lowers the
  count, and the thresholds (0x12, 0x13) are in tenths of a percent of the
  baseline.
- **Clock stretching.** The CH32V003's I2C holds the clock for a couple of
  microseconds after its address and each byte, where the STM32 version
  never did. The Raspberry Pi's I2C has a known problem with some clock
  stretching. The handler is kept very short to stay clear of it, and
  nothing in the app needs I2C. If the cap ever upsets the device's I2C bus
  (keyboard, RTC, codec), cut the trace between the pads of JP1 and JP2 to
  take it off the bus. Keying still works.

Saving (0xA5 to 0x1F) erases and writes one 64-byte flash page, which pauses
the chip for about 6 ms. As before, it waits until nothing has been keyed
for 0.3 s, and a read during the pause may fail: just retry.

## Pins and signals

| MCU pin | Signal | Goes to |
| --- | --- | --- |
| 8, PD4 | Dit out, open drain | Header pin 1, G26, through 100 R |
| 9, PD5 | Dah out, open drain | Header pin 3, G23, through 100 R |
| 10, PD6 | Key plugged in, open drain | Header pin 5, G22, through 100 R |
| 1, PC1 / 2, PC2 | I2C1 SDA / SCL | Header pins 8 / 10 (G2 / G3), through JP1 / JP2 |
| 3, PC3 / 4, PC4 / 5, PC6 | Jack tip, ring, sleeve | Through 330 R, with 1 nF at the jack |
| 6, PC7 | Jack tip and ring switches, together | Through 1 k |
| 13, PA2 | Front pad (dit), ADC A0 | J4, through 1 k |
| 12, PA1 | Back pad (dah), ADC A1 | J5, through 1 k |
| 16, PC0 | Status LED (low = on) | Blinks every 2 s while a key is plugged in, lights while keying |
| 7, PD1 | SWIO, one-wire debug | J3 |
| 11, PD7 | Not used | |

Power is the header's 5V OUT (pin 6), through the XC6206 3.3 V regulator.

## Check on the first build

The same mechanical checks as the factory-assembled cap (socket height, jack
height, I2C address, see its
[list](../touch-key-cap/README.md#check-on-the-first-build)), plus these,
which are new with this chip:

1. **Flashing.** The WCH-LinkE should find the chip at once. If it doesn't,
   check the MCU's joints first, then that the LinkE is in RISC-V mode
   (WCH-LinkUtility can switch it).
2. **Keying with the jack.** Plug in a paddle: G22 should go low and the
   LED blink every 2 s; each paddle contact should key in the app.
3. **Touch counts.** Read registers 0x04 and 0x08 (see the factory cap's
   README for the `i2ctransfer` line) with and without a finger on each pad,
   through the case. The untouched count should sit well below 24552 with a
   pad board plugged in. Set register 0x12 to about half the drop, as a
   percentage of the baseline in tenths. If the drop is very small, the ADC
   sample timing (`SAMPLE_TIME` and the delays in `firmware/src/touchadc.c`)
   is the thing to tune.
4. **A missing pad.** With a pad board unplugged, status bit 7 should be 0.
   This uses a reading above 97 % of full scale, which hasn't been checked
   on a real pin.
5. **I2C under load.** Run `i2cdetect -y 1` and a few reads while keying,
   and check the keyboard still works. If anything misbehaves, cut JP1/JP2.

## Regenerating

Everything is generated from `gen/design.py` (parts, nets and positions):

```sh
python3 gen/make_sch.py          # schematic
gen/build_main.sh                # place, route with Freerouting, pour, DRC
gen/make_fab.sh                  # gerbers and the BOM
python3 gen/make_render.py       # images/boards-assembled-*.png
```

Needs KiCad 7 (its Python module and libraries), Java 25 and Freerouting
2.6 for the routing step, and OpenSCAD for the renders.
