"""The carrier board's parts and nets: the one place the circuit is written.

make_sch.py draws the schematic from it, make_pcb.py places the board from the
schematic's netlist. The plan is docs/plans/carrier-pcb.md (« Contract »).

A part is (ref, symbol, value, footprint, pins, extra fields). `pins` maps a pin
number to a net name; a pin left out is not connected (the schematic marks it).
"""

# The DevKitC's two rows, pin 1 at the end away from the USB connectors.
# Espressif's ESP32-S3-DevKitC-1 order; P0 checks the clone against it.
DEVKIT_LEFT = [  # the board's J1
    "+3V3", "+3V3", None, "RLY_V1", "RLY_V2", "RLY_V3", "RLY_RUN", "OW",
    "METER", "BTN", "LVL_HIGH", "LVL_TARGET", "LVL_LOW", None, "LCD_DC",
    "LCD_CS", "LCD_MOSI", "LCD_SCK", "RLY_DOSE4", "LCD_LED", "+5V", "GND",
]
DEVKIT_LEFT_GPIO = [
    "3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3",
    "46", "9", "10", "11", "12", "13", "14", "5V", "G",
]
DEVKIT_RIGHT = [  # the board's J3
    "GND", None, None, "I2C_SDA", "I2C_SCL", "RLY_DOSE2", "RLY_DOSE1",
    "RLY_LIGHT", "RLY_FILL", "IO38", None, None, None, None, None, "IO48",
    "RLY_DOSE3", "TOUCH_INT", None, None, "GND", "GND",
]
DEVKIT_RIGHT_GPIO = [
    "G", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35",
    "0", "45", "48", "47", "21", "20", "19", "G", "G",
]

# Distance between the DevKitC's two pin rows, in mm. Espressif's board: 22.86
# (0.9 in); the bench clone (P0, breadboard check): 25.4 (1 in). make_pcb.py
# reads it from here.
DEVKIT_ROW_SPACING = 25.4

R0805 = "Resistor_SMD:R_0805_2012Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
PITCH_381 = "Connector_Phoenix_MC:PhoenixContact_MC_1,5_{n}-G-3.81_1x{n:02d}_P3.81mm_Horizontal"

# LCSC numbers (2026-12-09), JLCPCB "basic" parts where one exists (no
# assembly fee); the others are "extended". Checked on lcsc.com / jlcpcb.com.
LCSC = {
    "10k": "C17414", "4.7k": "C17673", "330": "C17630", "100": "C17408",
    "1k": "C17513", "100n": "C49678", "1u": "C28323", "4.7u": "C1779",
    "AO3401A": "C15127",
}
# Connectors, by reference. The 3.81 mm and 5.08 mm headers are KANGNEX
# 15EDGRC / 2EDGRC, the usual pin-compatible clones of Phoenix MC / MSTBA.
CONN_LCSC = {
    "J1": "C3697",                                          # 5.08 mm, 2 pins
    "J2": "C158022", "J3": "C144400", "J4": "C144397",      # JST B14B / B10B / B6B-XH-A
    "J13": "C144395", "J14": "C144395",                     # JST B4B-XH-A
    "J5": "C8387", "J10": "C8387",                          # 3.81 mm, 2 pins
    "J6": "C8406", "J7": "C8406", "J8": "C8406", "J9": "C8406", "J12": "C8406",  # 3 pins
    "J11": "C7245",                                         # 3.81 mm, 4 pins
    "J15": "C7499337", "J16": "C7499337",                   # 1x22 female, 8.5 mm
}

PARTS = []


def part(ref, symbol, value, footprint, pins, **fields):
    PARTS.append(dict(ref=ref, symbol=symbol, value=value, footprint=footprint,
                      pins=pins, fields=fields, group=_group[0]))


_group = ["power"]
_counters = {"R": 0, "C": 0}


def group(name):
    _group[0] = name


def R(value, a, b, dnp=False, note="", ref=None):
    """A resistor; `ref` pins a reference added later, so the others keep theirs."""
    if not ref:
        _counters["R"] += 1
    part(ref or f"R{_counters['R']}", "Device:R", value, R0805, {"1": a, "2": b},
         LCSC=LCSC.get(value, ""), dnp=dnp, note=note)


def C(value, a, b, note=""):
    _counters["C"] += 1
    part(f"C{_counters['C']}", "Device:C", value, C0805, {"1": a, "2": b},
         LCSC=LCSC.get(value, ""), note=note)


def conn(ref, n, nets, footprint, label):
    part(ref, f"Connector_Generic:Conn_01x{n:02d}", label, footprint,
         {str(i + 1): net for i, net in enumerate(nets) if net}, LCSC=CONN_LCSC.get(ref, ""))


# --- 5 V input: fuse, reverse-polarity P-MOSFET, clamp, bulk capacitor ------
group("power")
conn("J1", 2, ["VIN", "GND"], "Connector_Phoenix_MSTB:PhoenixContact_MSTBA_2,5_2-G-5,08_1x02_P5.08mm_Horizontal", "5V IN")
part("F1", "Device:Polyfuse", "2.6A hold", "Fuse:Fuse_1812_4532Metric", {"1": "VIN", "2": "VIN_F"},
     LCSC="C16490")  # Littelfuse miniSMDC260F, 16 V; the board draws ~1.3 A at most
part("Q1", "Transistor_FET:AO3401A", "AO3401A", "Package_TO_SOT_SMD:SOT-23", {"1": "Q1_G", "2": "+5V", "3": "VIN_F"}, LCSC=LCSC["AO3401A"])
R("1k", "Q1_G", "GND", note="reverse-polarity FET gate")
part("D1", "Device:D_Zener", "SMBJ5.0A", "Diode_SMD:D_SMB", {"1": "+5V", "2": "GND"}, LCSC="C2758500")
part("C1", "Device:C_Polarized", "470u 16V", "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", {"1": "+5V", "2": "GND"},
     LCSC="C432444")  # Rubycon 16YXJ470M8X11.5, 11.5 mm tall
_counters["C"] = 1
C("100n", "+5V", "GND")
C("100n", "+3V3", "GND")
part("D2", "Device:LED", "green", "LED_SMD:LED_0805_2012Metric", {"1": "GND", "2": "PWR_LED"}, LCSC="C2297")
R("1k", "+5V", "PWR_LED", note="power LED")

# --- The DevKitC, on two female headers -------------------------------------
group("devkit")
part("J15", "Connector_Generic:Conn_01x22", "DevKitC left", "Connector_PinSocket_2.54mm:PinSocket_1x22_P2.54mm_Vertical",
     {str(i + 1): n for i, n in enumerate(DEVKIT_LEFT) if n}, LCSC=CONN_LCSC["J15"])
part("J16", "Connector_Generic:Conn_01x22", "DevKitC right", "Connector_PinSocket_2.54mm:PinSocket_1x22_P2.54mm_Vertical",
     {str(i + 1): n for i, n in enumerate(DEVKIT_RIGHT) if n}, LCSC=CONN_LCSC["J16"])
# Flow switch on GPIO 38 or 48, whichever doesn't drive the RGB LED. A copper
# strip bridges it to 38 (the clone's LED is on 48); for a DevKitC with the LED
# on 38, cut the strip and solder the « 48 » side.
part("JP1", "Jumper:SolderJumper_3_Bridged12", "FLOW 38|48", "Jumper:SolderJumper-3_P1.3mm_Bridged12_RoundedPad1.0x1.5mm",
     {"1": "IO38", "2": "FLOW", "3": "IO48"})

# --- Display and touch (the lid), with their power-up reset -----------------
group("display")
# The ribbons plug into polarised, latching JST-XH headers: a ribbon can't go on
# backwards (backwards, the display's VCC would meet 3V3 and the relay boards'
# supply would be reversed).
XH = "Connector_JST:JST_XH_B{n}B-XH-A_1x{n:02d}_P2.50mm_Vertical"
conn("J2", 14, ["+5V", "GND", "LCD_CS", "LCD_RST", "LCD_DC", "LCD_MOSI", "LCD_SCK", "LCD_LED", None,
                "I2C_SCL", "CTP_RST", "I2C_SDA", "TOUCH_INT", "SD_CS"],
     XH.format(n=14), "DISPLAY")
# SD_CS held high through a resistor rather than tied to 3V3, so nothing on the
# lid's cable can reach the 3V3 rail directly.
R("10k", "+3V3", "SD_CS", note="display SD card deselected", ref="R22")
# 10k and 4.7u hold reset low ~47 ms at power-up. Sized so any pull-up the
# display module adds (unmeasured) still leaves milliseconds: 1k in parallel
# gives ~4 ms, far above the ST7796's 10 us minimum. The firmware also resets
# the display in software, and the touch controller needs no reset line.
R("10k", "+3V3", "LCD_RST", note="power-up reset")
C("4.7u", "LCD_RST", "GND", note="power-up reset")
R("10k", "+3V3", "CTP_RST", note="power-up reset")
C("4.7u", "CTP_RST", "GND", note="power-up reset")

# --- Relay boards (ribbons) --------------------------------------------------
group("relays")
conn("J3", 10, ["GND", "RLY_V1", "RLY_V2", "RLY_V3", "RLY_RUN", "RLY_FILL", "RLY_LIGHT", None, None, "+5V"],
     XH.format(n=10), "RELAYS A")
conn("J4", 6, ["GND", "RLY_DOSE1", "RLY_DOSE2", "RLY_DOSE3", "RLY_DOSE4", "+5V"],
     XH.format(n=6), "RELAYS B")

# --- Field inputs: pull-up, series resistor, filter, ESD at the connector ---
# The 4.7k series resistor limits a mis-wired supply on an input (up to 24 V) to
# about 4 mA, which the ESD array's diodes clamp to the 3V3 rail indefinitely.
group("inputs")


def field_input(net):
    R("10k", "+3V3", f"{net}_EXT", note="pull-up")
    R("4.7k", f"{net}_EXT", net, note="series: limits a mis-wired supply")
    C("100n", net, "GND", note="filter")


# The 3V3 that leaves the box (probes, flow sensor, I²C boards) goes through
# resettable fuses: a crushed or mis-wired cable shorting it can't brown out
# the ESP32, and the fuse recovers once the fault is gone.
part("F2", "Device:Polyfuse", "0.2A hold", "Fuse:Fuse_1206_3216Metric", {"1": "+3V3", "2": "3V3_FIELD"}, LCSC="C20984",
     note="probes and flow switch 3V3")
part("F3", "Device:Polyfuse", "0.5A hold", "Fuse:Fuse_1206_3216Metric", {"1": "+3V3", "2": "3V3_I2C"}, LCSC="C43379",
     note="I2C ports 3V3")


conn("J5", 2, ["BTN_EXT", "GND"], PITCH_381.format(n=2), "AUTO BUTTON")
field_input("BTN")
conn("J10", 2, ["METER_EXT", "GND"], PITCH_381.format(n=2), "WATER METER")
field_input("METER")
conn("J11", 4, ["GND", "LVL_LOW_EXT", "LVL_TARGET_EXT", "LVL_HIGH_EXT"], PITCH_381.format(n=4), "LEVEL")
for n in ("LVL_LOW", "LVL_TARGET", "LVL_HIGH"):
    field_input(n)
conn("J12", 3, ["3V3_FIELD", "FLOW_EXT", "GND"], PITCH_381.format(n=3), "FLOW SWITCH")
field_input("FLOW")

# 1-Wire: one bus, four connectors.
group("onewire")
for i, ref in enumerate(("J6", "J7", "J8", "J9")):
    conn(ref, 3, ["3V3_FIELD", "OW_EXT", "GND"], PITCH_381.format(n=3), f"PROBE {i + 1}")
R("4.7k", "+3V3", "OW_EXT", note="1-Wire pull-up")
R("4.7k", "+3V3", "OW_EXT", dnp=True, note="second pull-up for long cables")
R("100", "OW_EXT", "OW", note="series")

# ESD arrays (SRV05-4: pins 1, 3, 4, 6 = I/O, 2 = GND, 5 = VCC). U1 sits by the
# left-hand connectors (button, meter, probes), U2 by the level and flow ones.
group("esd")
# TECH PUBLIC SRV05-4 (C558418), the standard pinout above; Semtech's own is C13612.
SRV05_4 = "C558418"
part("U1", "Power_Protection:SRV05-4", "SRV05-4", "Package_TO_SOT_SMD:SOT-23-6",
     {"1": "BTN_EXT", "2": "GND", "3": "METER_EXT", "4": "OW_EXT", "5": "+3V3"}, LCSC=SRV05_4)
part("U2", "Power_Protection:SRV05-4", "SRV05-4", "Package_TO_SOT_SMD:SOT-23-6",
     {"1": "LVL_LOW_EXT", "2": "GND", "3": "LVL_TARGET_EXT", "4": "LVL_HIGH_EXT", "5": "+3V3", "6": "FLOW_EXT"}, LCSC=SRV05_4)

# --- I²C expansion, on the touch bus ----------------------------------------
group("i2c")
conn("J13", 4, ["3V3_I2C", "I2C_SDA", "I2C_SCL", "GND"], "Connector_JST:JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical", "I2C 1")
conn("J14", 4, ["3V3_I2C", "I2C_SDA", "I2C_SCL", "GND"], "Connector_JST:JST_XH_B4B-XH-A_1x04_P2.50mm_Vertical", "I2C 2")
R("4.7k", "+3V3", "I2C_SDA", dnp=True, note="only if the touch module has no pull-up")
R("4.7k", "+3V3", "I2C_SCL", dnp=True, note="only if the touch module has no pull-up")

# --- Mounting holes ----------------------------------------------------------
group("mech")
for i in range(1, 5):
    part(f"H{i}", "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3", {})

POWER_NETS = {"GND", "+5V", "+3V3"}
