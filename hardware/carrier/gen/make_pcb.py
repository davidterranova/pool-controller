"""Places carrier.kicad_pcb from the schematic's netlist (run with KiCad's Python).

    kicad-cli sch export netlist --format kicadsexpr -o /tmp/carrier.net carrier.kicad_sch
    <KiCad python> hardware/carrier/gen/make_pcb.py /tmp/carrier.net

Coordinates in mm, origin at the board's top-left corner, y down. The board:
- top edge: the lid (display J2, Auto button J5) and the I²C ports J13/J14;
- left edge: the DevKitC's USB, the 5 V input J1 and the water meter J10;
- right edge: the relay ribbons J3/J4;
- bottom edge: the field connectors (probes J6–J9, level J11, flow J12).
"""
import os
import sys

import pcbnew

import design
from sexpr import find, find_all, parse

KICAD = os.environ.get("KICAD_SHARE", "/Applications/KiCad/KiCad.app/Contents/SharedSupport")
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "carrier.kicad_pcb")
W, H = 100.0, 100.0


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y))


# --- Placement: ref -> (x, y, rotation, side) ---------------------------------
PLACE = {}
DEVKIT_PIN22_X, DEVKIT_MID_Y = 5.2, 29.43  # pin 22 sits by the USB end, on the left edge
ROW_TOP_Y = DEVKIT_MID_Y - design.DEVKIT_ROW_SPACING / 2  # the rows sit either side of the mid line
PIN1_X = DEVKIT_PIN22_X + 21 * 2.54
PLACE["J15"] = (PIN1_X, ROW_TOP_Y, -90)                       # the board's J1 row (3V3 … GND)
PLACE["J16"] = (PIN1_X, ROW_TOP_Y + design.DEVKIT_ROW_SPACING, -90)

# Top edge: display header, Auto button (opening up), I²C ports.
PLACE["J2"] = (10.5, 3.9, 0)
PLACE["J5"] = (52.0 + 3.81, 9.2, 180)
PLACE["J13"] = (62.5, 4.8, 0)
PLACE["J14"] = (76.0, 4.8, 0)

# Right edge: relay ribbons, pin 1 at the top.
PLACE["J3"] = (95.5, 15.0, -90)
PLACE["J4"] = (95.5, 46.0, -90)

# Left edge, below the DevKitC: 5 V input and water meter, openings facing left.
PLACE["J1"] = (11.2, 49.0, -90)
PLACE["J10"] = (9.2, 64.0, -90)

# Bottom edge: the field connectors, openings facing down.
bottom = [("J6", 3), ("J7", 3), ("J8", 3), ("J9", 3), ("J11", 4), ("J12", 3)]
widths = [6.4 + (n - 1) * 3.81 for _, n in bottom]
gap = (W - 1.6 - sum(widths)) / (len(bottom) - 1)
x = 0.8
for (ref, n), w in zip(bottom, widths):
    PLACE[ref] = (x + 3.25, 91.2, 0)
    x += w + gap

# Mounting holes: top corners, and above the bottom connectors.
PLACE.update({"H1": (3.6, 3.6, 0), "H2": (96.4, 3.6, 0), "H3": (3.6, 83.0, 0), "H4": (96.4, 66.0, 0)})

# Power chain, left of the board under the DevKitC's end.
PLACE.update({
    "F1": (17.5, 48.0, 0), "Q1": (23.5, 48.0, 0), "R1": (23.5, 52.6, 0),
    "D1": (30.5, 48.0, 0), "C2": (30.5, 53.0, 0), "C1": (37.0, 53.5, 0),
    "R2": (16.5, 55.5, 180), "D2": (21.0, 56.5, 180),
    "C3": (55.0, 47.0, 0),
})
# Display and touch power-up reset, between the display header and the DevKitC.
# Flow-switch pin choice (bridged to 38), by GPIO 38/48 on the DevKitC's lower row.
PLACE["JP1"] = (42.0, 46.5, 0)
# I²C pull-ups (not fitted).


ROW_CAPTIONS = []


def row(refs, x0, y, pitch=2.6, rot=90):
    """A tight row of 0805 parts; their references go in one caption under the row."""
    for i, r in enumerate(refs):
        PLACE[r] = (x0 + i * pitch, y, rot)
    ROW_CAPTIONS.append((" ".join(refs), x0 + pitch * (len(refs) - 1) / 2, y + 2.4))


# Inputs: pull-up, series, filter, in a row by their connector.
row(["R3", "C4", "R4", "C5"], 13.0, 10.0)          # display and touch reset
row(["R22"], 31.0, 10.0)                           # display SD_CS pull-up
row(["R5", "R6", "C6"], 40.0, 10.0)                # Auto button (top)
row(["R7", "R8", "C7"], 15.0, 66.0)                # water meter (left)
PLACE["U1"] = (17.0, 72.0, 0)                      # ESD: button, meter, probes
PLACE["F2"] = (12.0, 78.0, 0)                      # fuse: 3V3 to the probes and flow switch
PLACE["F3"] = (84.0, 12.0, 0)                      # fuse: 3V3 to the I²C ports
row(["R17", "R18", "R19"], 22.0, 80.0)             # 1-Wire pull-ups and series
row(["R9", "R10", "C8"], 60.5, 76.0)               # level low
row(["R11", "R12", "C9"], 60.5, 80.8)              # level target
row(["R13", "R14", "C10"], 68.5, 76.0)             # level high
row(["R15", "R16", "C11"], 79.0, 80.0)             # flow switch
row(["R20", "R21"], 89.0, 3.4)                     # I²C pull-ups (not fitted)
PLACE["U2"] = (72.0, 81.0, 0)                      # ESD: level ×3, flow


# --- Silkscreen: every connector's name and pins -----------------------------
SILK = [
    ("POOL CARRIER  rev 0.2", 75.0, 60.0, 1.5),
    ("pool-controller · ESP32-S3", 75.0, 63.0, 0.9),
    ("ESP32-S3 DevKitC   USB <", 33.0, 29.4, 1.2),
    ("DISPLAY  1 VCC ... 14 SD_CS", 26.75, 5.85, 0.8),
    ("AUTO", 54.0, 12.6, 1.0),
    ("I2C 1", 66.25, 9.8, 1.0), ("I2C 2", 79.25, 9.8, 1.0),
    ("3V3 SDA SCL G", 72.5, 1.2, 0.8),
    ("RELAYS A", 91.0, 10.6, 1.0), ("RELAYS B", 91.0, 41.6, 1.0),
    ("5V IN (+ top)", 14.2, 58.9, 0.8),
    ("METER", 14.6, 62.6, 1.0),
    ("FLOW 38|48", 42.0, 44.9, 0.8),
    ("ESD U1", 17.0, 75.2, 0.8), ("ESD U2", 72.0, 84.2, 0.8),
]
# Pin labels beside the relay headers and the DevKitC's sockets.
for ref, names in (("J3", ["G", "4", "5", "6", "7", "39", "40", "-", "-", "5V"]),
                   ("J4", ["G", "41", "42", "47", "13", "5V"])):
    x, y, _ = PLACE[ref]
    SILK += [(n, x - 5.2, y + i * 2.5, 0.8) for i, n in enumerate(names)]
for ref, names, dy in (("J15", design.DEVKIT_LEFT_GPIO, 2.3), ("J16", design.DEVKIT_RIGHT_GPIO, -2.3)):
    x, y, _ = PLACE[ref]
    SILK += [(n, x - i * 2.54, y + dy, 0.8) for i, n in enumerate(names)]
for ref, label in (("J6", "PROBE 1"), ("J7", "PROBE 2"), ("J8", "PROBE 3"), ("J9", "PROBE 4")):
    x, y, _ = PLACE[ref]
    SILK += [(label, x + 3.81, y - 5.6, 1.0), ("3V3  D  G", x + 3.81, y - 3.8, 0.8)]
x, y, _ = PLACE["J11"]
SILK += [("LEVEL", x + 5.7, y - 5.6, 1.0), ("G  LOW TGT HIGH", x + 5.7, y - 3.8, 0.8)]
x, y, _ = PLACE["J12"]
SILK += [("FLOW", x + 3.81, y - 5.6, 1.0), ("3V3 IN  G", x + 3.81, y - 3.8, 0.8)]


LABELLED = {"JP1", "U1", "U2", "J1", "J2", "J3", "J4", "J5", "J6", "J7", "J8", "J9", "J10", "J11", "J12", "J13", "J14"}


def load_nets(path):
    tree = parse(open(path).read())
    pads = {}
    for n in find_all(find(tree, "nets"), "net"):
        name = str(find(n, "name")[1])
        for node in find_all(n, "node"):
            pads[(str(find(node, "ref")[1]), str(find(node, "pin")[1]))] = name
    return pads


def main(netlist):
    pads = load_nets(netlist)
    board = pcbnew.NewBoard(OUT)
    nets = {}

    def net(name):
        if name not in nets:
            nets[name] = pcbnew.NETINFO_ITEM(board, name)
            board.Add(nets[name])
        return nets[name]

    for p in design.PARTS:
        lib, name = p["footprint"].split(":")
        fp = pcbnew.FootprintLoad(f"{KICAD}/footprints/{lib}.pretty", name)
        fp.SetReference(p["ref"])
        fp.SetValue(p["value"])
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        if p["fields"].get("dnp"):
            fp.SetDNP(True)
        for k, v in (("LCSC", p["fields"].get("LCSC")), ("Note", p["fields"].get("note"))):
            if v:
                fp.SetField(k, v)
                fp.GetField(k).SetVisible(False)
                fp.GetField(k).SetLayer(pcbnew.F_Fab)
        board.Add(fp)
        x, y, rot = PLACE[p["ref"]]
        fp.SetPosition(mm(x, y))
        fp.SetOrientationDegrees(rot)
        fp.Reference().SetTextSize(mm(0.8, 0.8))
        fp.Reference().SetTextThickness(pcbnew.FromMM(0.12))
        fp.Value().SetVisible(False)
        if p["ref"] in ("U1", "U2", "J13", "J14"):  # ground pads too small or crowded for thermal spokes
            fp.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
        # The silkscreen names it already: keep the reference on the assembly layer.
        if p["ref"] in LABELLED or any(p["ref"] in c[0].split() for c in ROW_CAPTIONS):
            fp.Reference().SetLayer(pcbnew.F_Fab)
        for pad in fp.Pads():
            n = pads.get((p["ref"], pad.GetNumber()))
            if n:
                pad.SetNet(net(n))

    # Board outline, rounded corners.
    r, k = 2.0, 2.0 - 2.0 / 2 ** 0.5
    edges = [("seg", (r, 0), (W - r, 0)), ("arc", (W - r, 0), (W - k, k), (W, r)),
             ("seg", (W, r), (W, H - r)), ("arc", (W, H - r), (W - k, H - k), (W - r, H)),
             ("seg", (W - r, H), (r, H)), ("arc", (r, H), (k, H - k), (0, H - r)),
             ("seg", (0, H - r), (0, r)), ("arc", (0, r), (k, k), (r, 0))]
    for kind, *pts in edges:
        sh = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_SEGMENT if kind == "seg" else pcbnew.SHAPE_T_ARC)
        if kind == "seg":
            sh.SetStart(mm(*pts[0]))
            sh.SetEnd(mm(*pts[1]))
        else:
            sh.SetArcGeometry(mm(*pts[0]), mm(*pts[1]), mm(*pts[2]))
        sh.SetLayer(pcbnew.Edge_Cuts)
        sh.SetWidth(pcbnew.FromMM(0.1))
        board.Add(sh)

    for text, x, y, size in SILK + [(c, x, y, 0.8) for c, x, y in ROW_CAPTIONS]:
        t = pcbnew.PCB_TEXT(board)
        t.SetText(text)
        t.SetPosition(mm(x, y))
        t.SetTextSize(mm(size, size))
        t.SetTextThickness(pcbnew.FromMM(max(0.12, size * 0.15)))
        t.SetLayer(pcbnew.F_SilkS)
        board.Add(t)

    # Where the DevKitC sits: 62.7 mm long, drawn just clear of its sockets.
    half = design.DEVKIT_ROW_SPACING / 2 + 1.9
    box = pcbnew.PCB_SHAPE(board, pcbnew.SHAPE_T_RECT)
    box.SetStart(mm(DEVKIT_PIN22_X - 4.68, DEVKIT_MID_Y - half))
    box.SetEnd(mm(PIN1_X + 4.68, DEVKIT_MID_Y + half))
    box.SetLayer(pcbnew.F_SilkS)
    box.SetWidth(pcbnew.FromMM(0.15))
    board.Add(box)

    # Ground pour on both sides.
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(net("GND"))
        z.SetLocalClearance(pcbnew.FromMM(0.3))
        z.SetMinThickness(pcbnew.FromMM(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        outline = z.Outline()
        outline.NewOutline()
        for x, y in ((0.5, 0.5), (W - 0.5, 0.5), (W - 0.5, H - 0.5), (0.5, H - 0.5)):
            outline.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
        board.Add(z)

    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(OUT)
    print("wrote", os.path.normpath(OUT), len(design.PARTS), "footprints,", len(nets), "nets")


if __name__ == "__main__":
    main(sys.argv[1])
