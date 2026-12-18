"""Single source for the touch key cap: parts, nets and placement.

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

MCU_X, MCU_Y = 56.4, 11.6

# ---------------------------------------------------------------- parts
# Each part: ref -> dict(sym, fp, value, pins{pin: net}, at=(x, y, rot), side, lcsc, dnp)
# rot follows KiCad (degrees, counter-clockwise on screen).
P = {}
def part(ref, sym, fp, value, pins, at, side="F", lcsc="", note="", dnp=False):
    P[ref] = dict(sym=sym, fp=fp, value=value, pins=pins, at=at, side=side,
                  lcsc=lcsc, note=note, dnp=dnp)

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"

# --- MCU -------------------------------------------------------------
part("U1", "MCU_ST_STM32F0:STM32F042K6Tx", "Package_QFP:LQFP-32_7x7mm_P0.8mm", "STM32F042K6T6", {
    "1": "+3V3", "2": "JACK_RN_R", "3": None, "4": "NRST", "5": "+3V3",
    "6": "OUT_DIT", "7": "OUT_DAH", "8": "OUT_DET",
    "9": None, "10": None, "11": None, "12": "TSC_CS2", "13": "TSC_DAH_R",
    "14": None, "15": "LED", "16": "GND",
    "17": "+3V3", "18": None, "19": "DBG_TX", "20": None,
    "21": "TSC_CS4", "22": "TSC_DIT_R", "23": "SWDIO", "24": "SWCLK",
    "25": "JACK_TN_R", "26": "JACK_S_R", "27": "JACK_R_R", "28": "JACK_T_R",
    "29": "SCL_MCU", "30": "SDA_MCU", "31": "BOOT0", "32": "GND",
}, (MCU_X, MCU_Y, 0), lcsc="C69216")

part("C1", "Device:C", C0603, "100n", {"1": "+3V3", "2": "GND"}, (50.6, 3.6, 0), lcsc="C14663")
part("C2", "Device:C", C0603, "100n", {"1": "+3V3", "2": "GND"}, (60.4, 18.2, 0), lcsc="C14663")
part("C3", "Device:C", C0603, "4u7", {"1": "+3V3", "2": "GND"}, (51.3, 18.2, 0), lcsc="C19666")
part("C4", "Device:C", C0603, "100n", {"1": "NRST", "2": "GND"}, (53.7, 3.6, 0), lcsc="C14663",
     note="Reset filter")
part("R1", "Device:R", R0603, "10k", {"1": "BOOT0", "2": "GND"}, (56.8, 3.6, 0), lcsc="C25804",
     note="BOOT0 pull-down")

# Touch: series resistors next to the MCU, sampling capacitors
part("R2", "Device:R", R0603, "10k", {"1": "TSC_DIT_R", "2": "TOUCH_DIT"}, (60.6, 5.4, 0), lcsc="C25804",
     note="Touch series, front pad")
part("C5", "Device:C", C0603, "22n", {"1": "TSC_CS4", "2": "GND"}, (59.9, 3.6, 0), lcsc="C21122",
     note="TSC sampling cap, X7R or C0G")
part("R3", "Device:R", R0603, "10k", {"1": "TSC_DAH_R", "2": "TOUCH_DAH"}, (57.4, 18.2, 0), lcsc="C25804",
     note="Touch series, back pad")
part("C6", "Device:C", C0603, "22n", {"1": "TSC_CS2", "2": "GND"}, (54.4, 18.2, 0), lcsc="C21122",
     note="TSC sampling cap, X7R or C0G")

# Status LED
part("D1", "Device:LED", "LED_SMD:LED_0603_1608Metric", "green", {"1": "LED", "2": "LED_A"}, (66.9, 19.5, 180), lcsc="C72043")
part("R4", "Device:R", R0603, "1k", {"1": "LED_A", "2": "+3V3"}, (63.6, 19.5, 180), lcsc="C21190")

# --- Power -----------------------------------------------------------
part("U2", "Regulator_Linear:XC6206PxxxMR", "Package_TO_SOT_SMD:SOT-23", "XC6206P332MR",
     {"1": "GND", "2": "+3V3", "3": "+5V"}, (44.0, 7.0, 0), lcsc="C5446")
part("C7", "Device:C", C0603, "1u", {"1": "+5V", "2": "GND"}, (47.6, 7.0, 90), lcsc="C15849")
part("C8", "Device:C", C0603, "1u", {"1": "+3V3", "2": "GND"}, (41.0, 6.4, 90), lcsc="C15849")

# --- Header to the CardputerZero (underside) --------------------------
hdr = {str(n): None for n in range(1, 15)}
hdr.update({"1": "G26_DIT", "3": "G23_DAH", "4": "GND", "5": "G22_DET", "6": "+5V",
            "8": "SDA", "10": "SCL"})
part("J1", "Connector_Generic:Conn_02x07_Odd_Even", "Connector_PinHeader_2.54mm:PinHeader_2x07_P2.54mm_Vertical",
     "EXT 2x7", hdr, (None, None, None), side="B", lcsc="C71397",
     note="Male 2x7, 2.54 mm, standard 2.5 mm spacer, on the underside")

# Outputs: open-drain from the MCU, 100 R in series
part("R5", "Device:R", R0603, "100", {"1": "OUT_DIT", "2": "G26_DIT"}, (48.3, 17.6, 90), lcsc="C22775")
part("R6", "Device:R", R0603, "100", {"1": "OUT_DAH", "2": "G23_DAH"}, (45.8, 17.6, 90), lcsc="C22775")
part("R7", "Device:R", R0603, "100", {"1": "OUT_DET", "2": "G22_DET"}, (43.3, 17.6, 90), lcsc="C22775")

# I2C to the device's bus, through solder jumpers that are bridged by default
part("JP1", "Jumper:SolderJumper_2_Bridged", "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm", "SDA",
     {"1": "SDA_MCU", "2": "SDA"}, (39.8, 9.6, 0), note="Cut to take the MCU off the I2C bus")
part("JP2", "Jumper:SolderJumper_2_Bridged", "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm", "SCL",
     {"1": "SCL_MCU", "2": "SCL"}, (35.8, 9.6, 0), note="Cut to take the MCU off the I2C bus")

# --- Key jack ----------------------------------------------------------
JX, JY = 6.3, 11.55
part("J2", "Connector_Audio:AudioJack3_SwitchTR", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3525N_Horizontal",
     "SJ1-3525N", {"T": "JACK_T", "TN": "JACK_TN", "R": "JACK_R", "RN": "JACK_RN", "S": "JACK_S"},
     (JX, JY, 270), lcsc="C20182915", note="CUI SJ1-3525N stereo jack with tip and ring switches")
part("U3", "Power_Protection:SRV05-4", "Package_TO_SOT_SMD:SOT-23-6", "SRV05-4",
     {"1": "JACK_T", "2": "GND", "3": "JACK_R", "4": "JACK_S", "5": "+3V3", "6": "JACK_TN"},
     (18.0, 11.5, 90), lcsc="C85364", dnp=True,
     note="Optional ESD array; left off to save JLC's extended-part fee. The 330R/1nF on each jack line protect the MCU")
part("C9", "Device:C", C0603, "1n", {"1": "JACK_T", "2": "GND"}, (15.8, 16.6, 0), lcsc="C1588", note="C0G or X7R")
part("C10", "Device:C", C0603, "1n", {"1": "JACK_R", "2": "GND"}, (15.8, 6.5, 0), lcsc="C1588", note="C0G or X7R")
part("C11", "Device:C", C0603, "1n", {"1": "JACK_S", "2": "GND"}, (15.0, 11.5, 90), lcsc="C1588", note="C0G or X7R")
part("R8", "Device:R", R0603, "330", {"1": "JACK_T", "2": "JACK_T_R"}, (22.4, 16.0, 0), lcsc="C23138")
part("R9", "Device:R", R0603, "330", {"1": "JACK_R", "2": "JACK_R_R"}, (22.4, 7.0, 0), lcsc="C23138")
part("R10", "Device:R", R0603, "330", {"1": "JACK_S", "2": "JACK_S_R"}, (22.4, 11.5, 0), lcsc="C23138")
part("R11", "Device:R", R0603, "1k", {"1": "JACK_TN", "2": "JACK_TN_R"}, (22.4, 13.8, 0), lcsc="C21190")
part("R12", "Device:R", R0603, "1k", {"1": "JACK_RN", "2": "JACK_RN_R"}, (22.4, 9.2, 0), lcsc="C21190")

# --- Touch board sockets ----------------------------------------------
part("J4", "Connector_Generic:Conn_01x03", "Connector_PinSocket_2.54mm:PinSocket_1x03_P2.54mm_Horizontal",
     "Front pad (dit)", {"1": "GND", "2": "TOUCH_DIT", "3": "GND"}, (None, None, None),
     lcsc="C22373927", note="Right-angle female 1x3, 2.54 mm, 2.5 mm body")
part("J5", "Connector_Generic:Conn_01x03", "Connector_PinSocket_2.54mm:PinSocket_1x03_P2.54mm_Horizontal",
     "Back pad (dah)", {"1": "GND", "2": "TOUCH_DAH", "3": "GND"}, (None, None, None),
     lcsc="C22373927", note="Right-angle female 1x3, 2.54 mm, 2.5 mm body")

# --- Programming and test --------------------------------------------
part("J3", "Connector_Generic:Conn_01x06", "Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical",
     "SWD", {"1": "+3V3", "2": "BOOT0", "3": "SWDIO", "4": "SWCLK", "5": "NRST", "6": "GND"},
     (80.9, 5.0, 0), dnp=True, note="Pads only; hold or tack a header to flash")
part("TP1", "Connector:TestPoint", "TestPoint:TestPoint_Pad_D1.5mm", "TX", {"1": "DBG_TX"}, (60.0, 19.4, 0), side="B", dnp=True)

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
