"""Single source of truth for the keypad PCB: parts, nets and placement.

Used by gen_sch.py (schematic) and gen_pcb.py (board). Python 3.9 compatible,
because gen_pcb.py runs under the interpreter bundled with KiCad.
"""

PROJECT = "keypad_pcb"
TITLE = "2fa-dial keypad dock"
REV = "1"

KEY_PITCH = 19.05

NC = None  # pin intentionally left open (gets a no-connect flag)

# MCP23017: GPA7 and GPB7 are output-only (Microchip datasheet rev. D), so the
# nine keys use GPA0..GPA6 (keys 1..7) and GPB0..GPB1 (keys 8..9).
MCP_PINS = {
    "21": "KEY1", "22": "KEY2", "23": "KEY3", "24": "KEY4",
    "25": "KEY5", "26": "KEY6", "27": "KEY7", "28": NC,
    "1": "KEY8", "2": "KEY9",
    "3": NC, "4": NC, "5": NC, "6": NC, "7": NC, "8": NC,
    "9": "+3V3", "10": "GND",
    "11": NC, "14": NC,
    "12": "SCL", "13": "SDA",
    "15": "GND", "16": "GND", "17": "GND",   # A0..A2 -> address 0x20
    "18": "+3V3",                             # RESET inactive
    "19": NC, "20": NC,                       # INTB, INTA unused
}

# Grove socket as seen looking into the opening with the latch on top:
# left to right GND, 5V, white wire, yellow wire. On the M5Dial PORT.A the
# yellow wire is G13 (SDA) and the white wire is G15 (SCL).
GROVE_PINS = {"1": "GND", "2": "+5V", "3": "SCL", "4": "SDA", "MP": "GND"}

PARTS = []


def part(ref, lib, sym, value, footprint, pins, lcsc="", at=(0, 0), **flags):
    PARTS.append(dict(ref=ref, lib=lib, sym=sym, value=value, footprint=footprint,
                      pins=pins, lcsc=lcsc, at=at, flags=flags))


# --- schematic positions are in mm on an A4 sheet, on a 1.27 mm grid ---------
part("J1", "Connector_Generic_MountingPin", "Conn_01x04_MountingPin", "Grove HY2.0-4P",
     "keypad:HY2.0-4P_SMD_Horizontal", GROVE_PINS, "C7429571", at=(45.72, 50.8))
part("U2", "Regulator_Linear", "XC6206PxxxMR", "XC6206P332MR",
     "Package_TO_SOT_SMD:SOT-23-3", {"1": "GND", "2": "+3V3", "3": "+5V"}, "C5446",
     at=(86.36, 45.72))
part("C1", "Device", "C", "1u", "Capacitor_SMD:C_0603_1608Metric",
     {"1": "+5V", "2": "GND"}, "C15849", at=(68.58, 55.88))
part("C2", "Device", "C", "1u", "Capacitor_SMD:C_0603_1608Metric",
     {"1": "+3V3", "2": "GND"}, "C15849", at=(104.14, 55.88))
part("C3", "Device", "C", "100n", "Capacitor_SMD:C_0603_1608Metric",
     {"1": "+3V3", "2": "GND"}, "C14663", at=(116.84, 55.88))
part("R1", "Device", "R", "4k7", "Resistor_SMD:R_0603_1608Metric",
     {"1": "+3V3", "2": "SDA"}, "C23162", at=(104.14, 86.36))
part("R2", "Device", "R", "4k7", "Resistor_SMD:R_0603_1608Metric",
     {"1": "+3V3", "2": "SCL"}, "C23162", at=(116.84, 86.36))
part("U1", "Interface_Expansion", "MCP23017x-x-SO", "MCP23017-E/SO",
     "Package_SO:SOIC-28W_7.5x17.9mm_P1.27mm", MCP_PINS, "C47023", at=(157.48, 104.14))
part("J2", "Connector_Generic", "Conn_01x05", "Debug (not fitted)",
     "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical",
     {"1": "+5V", "2": "+3V3", "3": "GND", "4": "SDA", "5": "SCL"},
     at=(45.72, 104.14), dnp=True)
for i in range(9):
    part("SW%d" % (i + 1), "Switch", "SW_Push", "MX hot-swap socket",
         "keypad:SW_Kailh_HotSwap_MX", {"1": "KEY%d" % (i + 1), "2": "GND"}, "C5184526",
         at=(215.9 + 27.94 * (i % 3), 50.8 + 20.32 * (i // 3)))
for i in range(4):
    part("H%d" % (i + 1), "Mechanical", "MountingHole", "M3",
         "MountingHole:MountingHole_3.2mm_M3", {}, at=(215.9 + 12.7 * i, 124.46),
         mechanical=True)

# power flags: +5V and GND enter through a passive connector pin
FLAGS = [("#FLG01", "+5V", (45.72, 78.74)), ("#FLG02", "GND", (58.42, 78.74))]

POWER_NETS = ("GND", "+5V", "+3V3")

# --- board geometry (mm, top view, origin = centre of key 5, y towards user) -
BOARD_X = (-34.29, 34.29)
BOARD_Y = (-45.72, 34.29)
CORNER_R = 2.0
MOUNT_HOLES = [(-30.48, -41.91), (30.48, -41.91), (-30.48, 30.48), (30.48, 30.48)]
ORIGIN = (100.33, 100.33)   # where the board origin sits on the KiCad sheet


def key_center(n):
    """Top-view centre of key n (1..9); key 1 is rear left, like a phone keypad."""
    i = n - 1
    return ((i % 3 - 1) * KEY_PITCH, (i // 3 - 1) * KEY_PITCH)
