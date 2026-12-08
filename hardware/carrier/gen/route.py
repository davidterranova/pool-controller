"""Routes carrier.kicad_pcb with Freerouting (run with KiCad's Python).

    <KiCad python> hardware/carrier/gen/route.py [passes]

Sets the net classes (track widths) in carrier.kicad_pro, exports the board as
Specctra DSN, runs Freerouting headless, imports its session, refills the
ground pours and saves. Needs Java and the Freerouting jar:
FREEROUTING_JAR (default ~/.local/share/freerouting/freerouting-2.6.0.jar) and
JAVA (default the Homebrew OpenJDK).
"""
import json
import os
import subprocess
import sys
import tempfile

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
PCB = os.path.normpath(os.path.join(HERE, "..", "carrier.kicad_pcb"))
PRO = PCB.replace(".kicad_pcb", ".kicad_pro")
JAR = os.environ.get("FREEROUTING_JAR", os.path.expanduser("~/.local/share/freerouting/freerouting-2.6.0.jar"))
JAVA = os.environ.get("JAVA", "/opt/homebrew/opt/openjdk/bin/java")

# name: (track width, clearance, via diameter, via drill), and the nets in it.
CLASSES = {
    "Default": ((0.25, 0.2, 0.6, 0.3), []),
    "Power": ((0.8, 0.25, 0.8, 0.4), ["VIN", "VIN_F", "+5V"]),
    "Rail": ((0.4, 0.2, 0.6, 0.3), ["GND", "+3V3", "/3V3_FIELD", "/3V3_I2C", "/LCD_LED"]),
}


def set_net_classes():
    pro = json.load(open(PRO))
    ns = pro.setdefault("net_settings", {})
    template = dict(ns.get("classes", [{}])[0])
    ns["classes"] = []
    for name, ((track, clr, via_d, via_drill), _) in CLASSES.items():
        c = dict(template, name=name, track_width=track, clearance=clr, via_diameter=via_d, via_drill=via_drill)
        c["priority"] = 2147483647 if name == "Default" else len(ns["classes"])
        ns["classes"].append(c)
    ns["netclass_patterns"] = [{"netclass": name, "pattern": net}
                               for name, (_, nets) in CLASSES.items() for net in nets]
    # A ground pin also reached by a track needs only one thermal spoke.
    pro.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {})["min_resolved_spokes"] = 1
    json.dump(pro, open(PRO, "w"), indent=2)


def stitch(board, pitch=6.0, margin=0.9):
    """Ground vias wherever both pours are solid, so they act as one ground."""
    gnd = board.FindNet("GND")
    zones = [z for z in board.Zones() if z.GetNetname() == "GND"]
    added, ring = 0, [(margin * dx, margin * dy) for dx, dy in
                      ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (.7, .7), (-.7, .7), (.7, -.7), (-.7, -.7))]
    y = 3.0
    while y < 98.0:
        x = 3.0
        while x < 98.0:
            pts = [pcbnew.VECTOR2I(pcbnew.FromMM(x + dx), pcbnew.FromMM(y + dy)) for dx, dy in ring]
            if all(z.HitTestFilledArea(z.GetLayer(), p, 0) for z in zones for p in pts):
                v = pcbnew.PCB_VIA(board)
                v.SetPosition(pts[0])
                v.SetWidth(pcbnew.FromMM(0.6))
                v.SetDrill(pcbnew.FromMM(0.3))
                v.SetNet(gnd)
                board.Add(v)
                added += 1
            x += pitch
        y += pitch
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    # A ground via the router left with a track on one side only and no pour on
    # the other connects nothing: drop it.
    ends = {}
    for t in board.GetTracks():
        if t.Type() == pcbnew.PCB_TRACE_T:
            for p in (t.GetStart(), t.GetEnd()):
                ends.setdefault((p.x, p.y), set()).add(t.GetLayer())
    for v in [t for t in board.GetTracks() if t.Type() == pcbnew.PCB_VIA_T and t.GetNetname() == "GND"]:
        p = v.GetPosition()
        layers = set(ends.get((p.x, p.y), set()))
        layers |= {z.GetLayer() for z in zones if z.HitTestFilledArea(z.GetLayer(), p, 0)}
        if len(layers) < 2:
            board.Remove(v)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    print("stitching vias:", added)


def main(passes):
    set_net_classes()
    board = pcbnew.LoadBoard(PCB)
    for t in list(board.GetTracks()):  # start from a clean board
        board.Remove(t)
    # Route ground with tracks too: the pours come back afterwards and only add
    # copper, so no pad depends on a pour that tracks may cut into islands.
    zones = list(board.Zones())
    for z in zones:
        board.Remove(z)
    work = tempfile.mkdtemp(prefix="carrier-route-")
    dsn, ses = os.path.join(work, "carrier.dsn"), os.path.join(work, "carrier.ses")
    if not pcbnew.ExportSpecctraDSN(board, dsn):
        sys.exit("DSN export failed")
    subprocess.run([JAVA, "-Djava.awt.headless=true", "-jar", JAR, "-de", dsn, "-do", ses, "-mp", str(passes),
                    "--gui.enabled=false"], check=True)
    if not pcbnew.ImportSpecctraSES(board, ses):
        sys.exit("SES import failed")
    for z in zones:
        board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    stitch(board)
    board.Save(PCB)
    print("routed:", sum(1 for t in board.GetTracks() if t.Type() == pcbnew.PCB_TRACE_T), "tracks,",
          sum(1 for t in board.GetTracks() if t.Type() == pcbnew.PCB_VIA_T), "vias")


if __name__ == "__main__":
    main(int(sys.argv[1]) if len(sys.argv) > 1 else 40)
