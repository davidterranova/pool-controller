"""Checks the board, then writes the files a PCB fab needs into hardware/carrier/fab/.

    make carrier-fab        (or: python3 hardware/carrier/gen/fab.py)

- carrier-gerbers.zip: copper, mask, paste, silkscreen, outline and drill files;
  the zip is what you upload to JLCPCB (or any fab).
- carrier-bom.csv: JLCPCB's BOM format (Comment, Designator, Footprint, LCSC Part #),
  parts not fitted left out.
- carrier-cpl.csv: JLCPCB's placement format, SMD parts only (the through-hole
  connectors are soldered by hand).

It stops if ERC or DRC finds anything, so the fab files always come from a clean board.
"""
import csv
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
BOARD_DIR = os.path.normpath(os.path.join(HERE, ".."))
SCH = os.path.join(BOARD_DIR, "carrier.kicad_sch")
PCB = os.path.join(BOARD_DIR, "carrier.kicad_pcb")
OUT = os.path.join(BOARD_DIR, "fab")
CLI = os.environ.get("KICAD_CLI", shutil.which("kicad-cli") or "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli")
LAYERS = "F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"
# JLCPCB's part models sit turned from KiCad's footprints for some packages;
# these offsets (degrees, counter-clockwise) were checked in JLCPCB's placement
# preview on 2026-12-09: the SOT-23 needs half a turn, the SOT-23-6 a quarter
# turn clockwise.
JLC_ROTATION = {"SOT-23": 180, "SOT-23-6": 270}


def kicad(*args):
    r = subprocess.run([CLI, *args], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"kicad-cli {' '.join(args[:3])} failed:\n{r.stdout}{r.stderr}")
    return r.stdout


def check(tmp):
    erc = os.path.join(tmp, "erc.rpt")
    drc = os.path.join(tmp, "drc.rpt")
    kicad("sch", "erc", "--exit-code-violations", "-o", erc, SCH)
    kicad("pcb", "drc", "--schematic-parity", "--exit-code-violations", "-o", drc, PCB)
    print("ERC and DRC: no violations, nothing unconnected, board matches the schematic")


def gerbers(tmp):
    g = os.path.join(tmp, "gerbers")
    os.makedirs(g)
    kicad("pcb", "export", "gerbers", "--layers", LAYERS, "--subtract-soldermask", "-o", g + "/", PCB)
    kicad("pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "--generate-map",
          "--map-format", "gerberx2", "-o", g + "/", PCB)
    path = os.path.join(OUT, "carrier-gerbers.zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for name in sorted(os.listdir(g)):
            z.write(os.path.join(g, name), name)
    print("wrote", os.path.relpath(path), f"({len(os.listdir(g))} files)")


def bom():
    path = os.path.join(OUT, "carrier-bom.csv")
    kicad("sch", "export", "bom", "--fields", "Value,Reference,Footprint,LCSC",
          "--labels", "Comment,Designator,Footprint,LCSC Part #", "--group-by", "Value,Footprint,LCSC",
          "--ref-range-delimiter", "", "--exclude-dnp", "-o", path, SCH)
    print("wrote", os.path.relpath(path))


def cpl(tmp):
    raw = os.path.join(tmp, "pos.csv")
    kicad("pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both", "--smd-only",
          "--exclude-dnp", "-o", raw, PCB)
    path = os.path.join(OUT, "carrier-cpl.csv")
    with open(raw) as f, open(path, "w", newline="") as o:
        w = csv.writer(o)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for r in csv.DictReader(f):
            rot = (float(r["Rot"]) + JLC_ROTATION.get(r["Package"], 0)) % 360
            w.writerow([r["Ref"], r["PosX"] + "mm", r["PosY"] + "mm",
                        "Top" if r["Side"] == "top" else "Bottom", f"{rot:.6f}"])
    print("wrote", os.path.relpath(path))


def main():
    os.makedirs(OUT, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        check(tmp)
        gerbers(tmp)
        bom()
        cpl(tmp)


if __name__ == "__main__":
    main()
