"""Single source of truth for the keypad PCB: parts, nets and placement.

Used by gen_sch.py (schematic) and gen_pcb.py (board). Python 3.9 compatible,
because gen_pcb.py runs under the interpreter bundled with KiCad.
"""

PROJECT = "keypad_pcb"
TITLE = "2fa-dial keypad dock"
REV = "2"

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
# left to right GND, 5V, then the two signal contacts. The M5Dial schematic
# (Sch_M5Dial.pdf) wires PORT.A as connector pin 4 GND, 3 5V, 2 SDA (G13),
# 1 SCL (G15): the contact next to 5V is SDA, the outer one SCL, as in the
# Grove I2C standard. Wire colours differ between cable makers, so only the
# position counts; the cable is 1:1.
GROVE_PINS = {"1": "GND", "2": "+5V", "3": "SDA", "4": "SCL", "MP": "GND"}

# Second Grove socket for the key LEDs (M5Dial PORT.B: GND, 5V, G2, G1). The
# data comes in on the outer contact (Grove pin 1, G1); the other stays open.
GROVE_LED_PINS = {"1": "GND", "2": "+5V", "3": NC, "4": "LED_IN", "MP": "GND"}

# Order of the keys along the LED data chain (serpentine, keeps tracks short).
# LED index i in the firmware lights key LED_CHAIN[i].
LED_CHAIN = (1, 2, 3, 6, 5, 4, 7, 8, 9)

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
         "keypad:SW_Kailh_HotSwap_MX", {"1": "KEY%d" % (i + 1), "2": "GND"}, "C41430893",
         at=(215.9 + 27.94 * (i % 3), 50.8 + 20.32 * (i // 3)))
for i in range(4):
    part("H%d" % (i + 1), "Mechanical", "MountingHole", "M3",
         "MountingHole:MountingHole_3.2mm_M3", {}, at=(215.9 + 12.7 * i, 124.46),
         mechanical=True)

# --- key LEDs: SK6812MINI-E, reverse mount, one per key ----------------------
part("J3", "Connector_Generic_MountingPin", "Conn_01x04_MountingPin", "Grove HY2.0-4P",
     "keypad:HY2.0-4P_SMD_Horizontal", GROVE_LED_PINS, "C7429571", at=(45.72, 165.1))
part("R3", "Device", "R", "4k7", "Resistor_SMD:R_0603_1608Metric",
     {"1": "LED_IN", "2": "GND"}, "C23162", at=(68.58, 185.42))   # keeps the LEDs dark without a cable
part("U3", "74xGxx", "74AHCT1G125", "74AHCT1G125",
     "Package_TO_SOT_SMD:SOT-23-5",
     {"1": "GND", "2": "LED_IN", "3": "GND", "4": "LED_D1", "5": "+5V"}, "C7484",
     at=(96.52, 167.64))                                          # 3.3 V data -> 5 V
part("C13", "Device", "C", "100n", "Capacitor_SMD:C_0603_1608Metric",
     {"1": "+5V", "2": "GND"}, "C14663", at=(116.84, 185.42))
part("C14", "Device", "C", "10u", "Capacitor_SMD:C_0805_2012Metric",
     {"1": "+5V", "2": "GND"}, "C15850", at=(129.54, 185.42))
for pos, key in enumerate(LED_CHAIN):
    i = key - 1
    dout = "LED_D%d" % (pos + 2) if pos + 1 < len(LED_CHAIN) else NC
    part("D%d" % key, "LED", "SK6812MINI-E", "SK6812MINI-E",
         "LED_SMD:LED_SK6812MINI-E_3.2x2.8mm_P1.5mm_ReverseMount",
         {"1": "GND", "2": "LED_D%d" % (pos + 1), "3": "+5V", "4": dout}, "C5149201",
         at=(210.82 + 40.64 * (i % 3), 157.48 + 30.48 * (i // 3)))
    part("C%d" % (3 + key), "Device", "C", "100n", "Capacitor_SMD:C_0603_1608Metric",
         {"1": "+5V", "2": "GND"}, "C14663", at=(210.82 + 12.7 * i, 243.84))

# power flags: +5V and GND enter through a passive connector pin
FLAGS = [("#FLG01", "+5V", (45.72, 78.74)), ("#FLG02", "GND", (58.42, 78.74))]

POWER_NETS = ("GND", "+5V", "+3V3")

# --- board geometry (mm, top view, origin = centre of key 5, y towards user) -
BOARD_X = (-34.29, 34.29)
BOARD_Y = (-45.72, 34.29)
CORNER_R = 2.0
MOUNT_HOLES = [(-30.48, -41.91), (30.48, -41.91), (-30.48, 30.48), (30.48, 30.48)]
ORIGIN = (100.33, 100.33)   # where the board origin sits on the KiCad sheet


GROVE_X = {"J1": 6.35, "J3": 19.685}   # socket centres along the rear edge

LED_OFFSET = (0.0, 5.08)    # LED centre relative to the key centre (front side of the key)
LED_CAP_OFFSET = (5.08, 5.08)


def key_center(n):
    """Top-view centre of key n (1..9); key 1 is rear left, like a phone keypad."""
    i = n - 1
    return ((i % 3 - 1) * KEY_PITCH, (i // 3 - 1) * KEY_PITCH)
