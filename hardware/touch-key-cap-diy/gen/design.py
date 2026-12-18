"""Single source for the hand-solder (DIY) touch key cap: parts, nets and placement.

make_pcb.py and make_sch.py both read this file, so the schematic and the
board always agree.

Frame (mm): looking down on the CardputerZero's top edge with the screen
toward you. x runs along the device, 0 at the jack end (left). y runs across
it, 0 at the back face, 23.1 at the screen face. KiCad's X/Y are the same
numbers. The main board's top (F.Cu) faces up, away from the device.
"""

DEV_L, DEV_T = 84.0, 23.1

# Main board outline (inside the cover's walls)
BOARD = dict(x0=2.15, y0=2.6, x1=82.6, y1=20.5)

# 2x7 header, mounted on the underside. Pin n position.
HDR_X1 = 42.0 + 3 * 2.54          # pins 1 and 2 (away from the jack)
HDR_Y_ODD = 13.35 + 1.27          # odd pins: the row nearer the screen
HDR_Y_EVEN = 13.35 - 1.27
def hdr_pin(n):
    return (HDR_X1 - ((n - 1) // 2) * 2.54, HDR_Y_ODD if n % 2 else HDR_Y_EVEN)

# Touch boards: 1.0 mm thick, stand against the inside of the back and front
# walls (cover wall 1.2 mm). Their 3-pin plugs go into right-angle sockets.
PAD_BOARD_X0, PAD_BOARD_X1 = 57.5, 82.5
PAD_HDR_LCSC = "C41432921"      # XFCN PZ254VS-11-03P-B01, SMD vertical 1x3 male, 2.54 mm
PAD_HDR_FROM_END = 8.3           # header centre from the board's left end, seen from its plug side
PAD_T = 1.0
WALL = 1.2
SOCKET_GAP = 0.1                 # between the plug's plastic and the socket face
PLUG_BODY = 2.5                  # SMD header plastic thickness
SOCKET_DEPTH = 10.03             # footprint: pin row to socket face
BACK_SOCKET_X = PAD_BOARD_X0 + PAD_HDR_FROM_END              # 66.0
FRONT_SOCKET_X = PAD_BOARD_X1 - PAD_HDR_FROM_END             # 74.0
BACK_SOCKET_Y = WALL + PAD_T + PLUG_BODY + SOCKET_GAP + SOCKET_DEPTH          # pin row
FRONT_SOCKET_Y = DEV_T - WALL - PAD_T - PLUG_BODY - SOCKET_GAP - SOCKET_DEPTH

MCU_X, MCU_Y = 55.2, 11.6

# ---------------------------------------------------------------- parts
# Each part: ref -> dict(sym, fp, value, pins{pin: net}, at=(x, y, rot), side, lcsc, dnp)
# rot follows KiCad (degrees, counter-clockwise on screen).
#
# Everything here is sized for a soldering iron: 1206 passives on hand-solder
# pads, the MCU in SOP-16 (1.27 mm pitch), the regulator in SOT-23. No part
# needs a stencil, hot air or factory assembly.
P = {}
def part(ref, sym, fp, value, pins, at, side="F", lcsc="", note="", dnp=False):
    P[ref] = dict(sym=sym, fp=fp, value=value, pins=pins, at=at, side=side,
                  lcsc=lcsc, note=note, dnp=dnp)

R1206 = "Resistor_SMD:R_1206_3216Metric_Pad1.30x1.75mm_HandSolder"
C1206 = "Capacitor_SMD:C_1206_3216Metric_Pad1.33x1.80mm_HandSolder"

# --- MCU: WCH CH32V003A4M6, SOP-16 ------------------------------------
# Left column (pins 1-8, toward the header and jack), right column (9-16,
# toward the touch sockets). Touch uses the ADC on PA1 (A1) and PA2 (A0);
# I2C1 is on its default pins PC1/PC2; PD1 is the one-wire debug pin.
part("U1", "MCU_WCH_CH32V0:CH32V003AxMx", "Package_SO:SOP-16_3.9x9.9mm_P1.27mm", "CH32V003A4M6", {
    "1": "SDA_MCU",     # PC1
    "2": "SCL_MCU",     # PC2
    "3": "JACK_T_R",    # PC3
    "4": "JACK_R_R",    # PC4
    "5": "JACK_S_R",    # PC6
    "6": "JACK_SW_R",   # PC7
    "7": "SWIO",        # PD1
    "8": "OUT_DIT",     # PD4
    "9": "OUT_DAH",     # PD5
    "10": "OUT_DET",    # PD6
    "11": None,         # PD7 / NRST, unused
    "12": "TOUCH_DAH_R",  # PA1, ADC A1
    "13": "TOUCH_DIT_R",  # PA2, ADC A0
    "14": "GND", "15": "+3V3",
    "16": "LED",        # PC0
}, (MCU_X, MCU_Y, 0), lcsc="C5346357")

part("C1", "Device:C", C1206, "100n", {"1": "+3V3", "2": "GND"}, (60.3, 8.6, 90), lcsc="C24497",
     note="MCU decoupling, next to VDD/VSS")

# Touch: a series resistor at the MCU end of each pad line
part("R2", "Device:R", R1206, "1k", {"1": "TOUCH_DIT_R", "2": "TOUCH_DIT"}, (74.5, 4.6, 0), lcsc="C4410",
     note="Touch series, front pad")
part("R3", "Device:R", R1206, "1k", {"1": "TOUCH_DAH_R", "2": "TOUCH_DAH"}, (60.3, 14.0, 90), lcsc="C4410",
     note="Touch series, back pad")

# Status LED (lights when PC0 is low)
part("D1", "Device:LED", "LED_SMD:LED_1206_3216Metric_Pad1.42x1.75mm_HandSolder", "green",
     {"1": "LED", "2": "LED_A"}, (66.9, 19.25, 180), lcsc="C14641")
part("R4", "Device:R", R1206, "1k", {"1": "LED_A", "2": "+3V3"}, (61.8, 19.3, 180), lcsc="C4410")

# --- Power -----------------------------------------------------------
part("U2", "Regulator_Linear:XC6206PxxxMR", "Package_TO_SOT_SMD:SOT-23", "XC6206P332MR",
     {"1": "GND", "2": "+3V3", "3": "+5V"}, (45.0, 7.2, 0), lcsc="C5446")
part("C7", "Device:C", C1206, "1u", {"1": "+5V", "2": "GND"}, (48.6, 7.2, 90), lcsc="C1848")
part("C8", "Device:C", C1206, "1u", {"1": "+3V3", "2": "GND"}, (41.2, 4.2, 0), lcsc="C1848")

# --- Header to the CardputerZero (underside) --------------------------
hdr = {str(n): None for n in range(1, 15)}
hdr.update({"1": "G26_DIT", "3": "G23_DAH", "4": "GND", "5": "G22_DET", "6": "+5V",
            "8": "SDA", "10": "SCL"})
part("J1", "Connector_Generic:Conn_02x07_Odd_Even", "Connector_PinHeader_2.54mm:PinHeader_2x07_P2.54mm_Vertical",
     "EXT 2x7", hdr, (None, None, None), side="B", lcsc="C71397",
     note="Male 2x7, 2.54 mm, standard 2.5 mm spacer, on the underside")

# Outputs: open-drain from the MCU, 100 R in series
part("R5", "Device:R", R1206, "100", {"1": "OUT_DIT", "2": "G26_DIT"}, (49.6, 18.0, 90), lcsc="C17901")
part("R6", "Device:R", R1206, "100", {"1": "OUT_DAH", "2": "G23_DAH"}, (47.1, 18.0, 90), lcsc="C17901")
part("R7", "Device:R", R1206, "100", {"1": "OUT_DET", "2": "G22_DET"}, (44.6, 18.0, 90), lcsc="C17901")

# I2C to the device's bus, through solder jumpers that are bridged by default
part("JP1", "Jumper:SolderJumper_2_Bridged", "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm", "SDA",
     {"1": "SDA_MCU", "2": "SDA"}, (41.4, 8.6, 0), note="Cut to take the MCU off the I2C bus")
part("JP2", "Jumper:SolderJumper_2_Bridged", "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm", "SCL",
     {"1": "SCL_MCU", "2": "SCL"}, (37.9, 8.6, 0), note="Cut to take the MCU off the I2C bus")

# --- Key jack ----------------------------------------------------------
# The tip and ring switches share one MCU pin: they are only ever driven
# together (plug detect), and with a plug in both are open.
JX, JY = 6.3, 11.55
part("J2", "Connector_Audio:AudioJack3_SwitchTR", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3525N_Horizontal",
     "SJ1-3525N", {"T": "JACK_T", "TN": "JACK_SW", "R": "JACK_R", "RN": "JACK_SW", "S": "JACK_S"},
     (JX, JY, 270), lcsc="C20182915", note="CUI SJ1-3525N stereo jack with tip and ring switches")
part("C9", "Device:C", C1206, "1n", {"1": "JACK_T", "2": "GND"}, (16.8, 16.6, 0), lcsc="C153290", note="C0G or X7R")
part("C10", "Device:C", C1206, "1n", {"1": "JACK_R", "2": "GND"}, (16.8, 6.5, 0), lcsc="C153290", note="C0G or X7R")
part("C11", "Device:C", C1206, "1n", {"1": "JACK_S", "2": "GND"}, (16.8, 11.5, 0), lcsc="C153290", note="C0G or X7R")
part("R8", "Device:R", R1206, "330", {"1": "JACK_T", "2": "JACK_T_R"}, (23.0, 15.0, 0), lcsc="C17930")
part("R9", "Device:R", R1206, "330", {"1": "JACK_R", "2": "JACK_R_R"}, (23.0, 6.6, 0), lcsc="C17930")
part("R10", "Device:R", R1206, "330", {"1": "JACK_S", "2": "JACK_S_R"}, (23.0, 12.2, 0), lcsc="C17930")
part("R11", "Device:R", R1206, "1k", {"1": "JACK_SW", "2": "JACK_SW_R"}, (23.0, 9.4, 0), lcsc="C4410")

# --- Touch board sockets ----------------------------------------------
part("J4", "Connector_Generic:Conn_01x03", "Connector_PinSocket_2.54mm:PinSocket_1x03_P2.54mm_Horizontal",
     "Front pad (dit)", {"1": "GND", "2": "TOUCH_DIT", "3": "GND"}, (None, None, None),
     lcsc="C22373927", note="Right-angle female 1x3, 2.54 mm, 2.5 mm body")
part("J5", "Connector_Generic:Conn_01x03", "Connector_PinSocket_2.54mm:PinSocket_1x03_P2.54mm_Horizontal",
     "Back pad (dah)", {"1": "GND", "2": "TOUCH_DAH", "3": "GND"}, (None, None, None),
     lcsc="C22373927", note="Right-angle female 1x3, 2.54 mm, 2.5 mm body")

# --- Programming -------------------------------------------------------
# Three through-hole pads for a WCH-LinkE: 3V3, SWIO, GND. They sit where
# the first three SWD pads were on the factory-assembled board, so the
# case's plate already clears them.
part("J3", "Connector_Generic:Conn_01x03", "Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
     "SWIO", {"1": "+3V3", "2": "SWIO", "3": "GND"},
     (80.9, 5.0, 0), dnp=True, note="Pads only; hold or tack a header to flash")

# Fixings for the case: two M2 screws up through the plate and board
HOLES = [(29.6, 18.6), (29.6, 4.4)]

# ---------------------------------------------------------------- touch board
# Socket hole centre above the main board's top face. Right-angle 2.54 mm
# sockets have a 2.54 mm square body sitting on the board, so 1.27 mm.
SOCKET_HOLE_Z = 1.27
HEADER_GAP = 2.5                 # main board underside above the device's top edge
MAIN_T = 1.6
PAD_BOTTOM_Z = 0.5               # touch board's lower edge (in the plate's groove)
PAD_TOP_Z = 11.5
PAD_L = PAD_BOARD_X1 - PAD_BOARD_X0
PAD_H = PAD_TOP_Z - PAD_BOTTOM_Z
PAD_PIN_FROM_BOTTOM = HEADER_GAP + MAIN_T + SOCKET_HOLE_Z - PAD_BOTTOM_Z
