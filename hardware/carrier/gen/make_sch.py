"""Draws carrier.kicad_sch from design.py.

Every pin gets a net label (or a power symbol, or a no-connect flag) at its end,
so the schematic reads as a list of blocks rather than a web of wires. The
labels carry the connectivity: `kicad-cli sch erc` and the netlist check it.

    python3 hardware/carrier/gen/make_sch.py
"""
import copy
import math
import os
import uuid

import design
from sexpr import Q, dump, find, find_all, parse

KICAD = os.environ.get("KICAD_SHARE", "/Applications/KiCad/KiCad.app/Contents/SharedSupport")
OUT = os.path.join(os.path.dirname(__file__), "..", "carrier.kicad_sch")
ROOT = str(uuid.uuid5(uuid.NAMESPACE_URL, "pool-controller/carrier/root"))

_libs = {}


def uid(*key):
    return Q(str(uuid.uuid5(uuid.NAMESPACE_URL, "pool-controller/carrier/" + "/".join(map(str, key)))))


def lib_symbol(lib_id):
    lib, name = lib_id.split(":")
    if lib not in _libs:
        tree = parse(open(f"{KICAD}/symbols/{lib}.kicad_sym").read())
        _libs[lib] = {s[1]: s for s in find_all(tree, "symbol")}
    sym = copy.deepcopy(_libs[lib][name])
    ext = find(sym, "extends")
    if ext:  # flatten a derived symbol onto its base
        base = copy.deepcopy(_libs[lib][ext[1]])
        props = {p[1]: p for p in find_all(sym, "property")}
        flat = [c for c in base if not (isinstance(c, list) and c[0] == "property")]
        for p in find_all(base, "property"):
            flat.insert(2, props.pop(p[1], p))
        flat[2:2] = props.values()
        for sub in find_all(flat, "symbol"):
            sub[1] = Q(sub[1].replace(ext[1], name, 1))
        sym = flat
    sym[1] = Q(lib_id)
    return sym


def pins_of(sym):
    out = {}

    def walk(n):
        for c in n:
            if isinstance(c, list):
                if c[0] == "pin":
                    at = find(c, "at")
                    out[str(find(c, "number")[1])] = (float(at[1]), float(at[2]), float(at[3]))
                elif c[0] == "symbol":
                    parts = c[1].rsplit("_", 2)
                    if len(parts) == 3 and parts[1] in ("0", "1") and parts[2] in ("0", "1"):
                        walk(c)
    walk(sym)
    return out


def place(px, py, rot):
    """Library point (y up) to sheet offset (y down), symbol rotated `rot` CCW."""
    t = math.radians(rot)
    x, y = px, -py
    return (round(x * math.cos(t) + y * math.sin(t), 4), round(-x * math.sin(t) + y * math.cos(t), 4))


def fx(at, size=1.27, hide=False, justify=None):
    e = ["effects", ["font", ["size", size, size]]]
    if justify:
        e.append(["justify", *justify])
    if hide:
        e.append(["hide", "yes"])
    return e


class Sheet:
    def __init__(self):
        self.items, self.libs, self.pwr = [], {}, 0

    def lib(self, lib_id):
        if lib_id not in self.libs:
            self.libs[lib_id] = lib_symbol(lib_id)
        return self.libs[lib_id]

    def symbol(self, lib_id, ref, value, x, y, rot=0, footprint="", fields=None, dnp=False, hide_ref=False, hide_val=False):
        sym = self.lib(lib_id)
        props = [
            ["property", Q("Reference"), Q(ref), ["at", x, y - 5.08, 0], fx(None, hide=hide_ref)],
            ["property", Q("Value"), Q(value), ["at", x, y + 5.08, 0], fx(None, hide=hide_val)],
            ["property", Q("Footprint"), Q(footprint), ["at", x, y, 0], fx(None, hide=True)],
            ["property", Q("Datasheet"), Q(""), ["at", x, y, 0], fx(None, hide=True)],
        ]
        for k, v in (fields or {}).items():
            props.append(["property", Q(k), Q(v), ["at", x, y, 0], fx(None, hide=True)])
        node = ["symbol", ["lib_id", Q(lib_id)], ["at", x, y, rot], ["unit", 1],
                ["exclude_from_sim", "no"], ["in_bom", "no" if ref[0] in "#H" or ref.startswith("JP") else "yes"],
                ["on_board", "no" if ref.startswith("#") else "yes"], ["dnp", "yes" if dnp else "no"],
                ["uuid", uid("sym", ref)], *props]
        for num in pins_of(sym):
            node.append(["pin", Q(num), ["uuid", uid("pin", ref, num)]])
        node.append(["instances", ["project", Q("carrier"), ["path", Q("/" + ROOT), ["reference", Q(ref)], ["unit", 1]]]])
        self.items.append(node)
        return {n: (x + place(px, py, rot)[0], y + place(px, py, rot)[1], (pa + rot) % 360)
                for n, (px, py, pa) in pins_of(sym).items()}

    def attach(self, net, x, y, pin_angle, key):
        away = (pin_angle + 180) % 360
        if net in design.POWER_NETS:
            self.pwr += 1
            lib_id = "power:GND" if net == "GND" else f"power:{net}"
            rot = (away - (270 if net == "GND" else 90)) % 360
            ends = self.symbol(lib_id, f"#PWR{self.pwr:03d}", net, x, y, rot, hide_ref=True)
            vx, vy = place(0, 3.81 if net != "GND" else -3.81, rot)
            self.items[-1][10][3] = ["at", round(x + vx, 4), round(y + vy, 4), 0]
            return
        just = ["left"] if away in (0, 90) else ["right"]
        self.items.append(["label", Q(net), ["at", x, y, away],
                           fx(None, justify=[*just, "bottom"]), ["uuid", uid("label", key)]])

    def no_connect(self, x, y, key):
        self.items.append(["no_connect", ["at", x, y], ["uuid", uid("nc", key)]])

    def text(self, s, x, y, size=2.54, key=None):
        self.items.append(["text", Q(s), ["exclude_from_sim", "no"], ["at", x, y, 0],
                           fx(None, size=size, justify=["left", "bottom"]), ["uuid", uid("text", key or s)]])

    def write(self, path):
        doc = ["kicad_sch", ["version", 20250114], ["generator", Q("carrier-gen")], ["generator_version", Q("10.0")],
               ["uuid", Q(ROOT)], ["paper", Q("A2")],
               ["title_block", ["title", Q("Pool controller carrier board")], ["rev", Q("0.1")],
                ["comment", 1, Q("Generated by hardware/carrier/gen/make_sch.py from design.py")],
                ["comment", 2, Q("Plan: docs/plans/carrier-pcb.md")]],
               ["lib_symbols", *self.libs.values()], *self.items,
               ["sheet_instances", ["path", Q("/"), ["page", Q("1")]]]]
        with open(path, "w") as f:
            f.write(dump(doc) + "\n")


GRID = 2.54


def snap(v):
    return round(round(v / GRID) * GRID, 4)


ROTATE = {"Device:R", "Device:C", "Device:Polyfuse", "Device:C_Polarized"}
TITLES = {
    "power": "5 V INPUT: fuse, reverse-polarity FET, clamp, bulk capacitor, power LED",
    "devkit": "ESP32-S3 DevKitC on two female headers (Espressif's order; P0 checks the clone)",
    "display": "DISPLAY AND TOUCH (keyed lid ribbon), power-up reset instead of GPIO 8 / 18",
    "relays": "RELAY BOARDS (keyed ribbons): A = pump V1 V2 V3 Run, fill, light; B = dosing 1-4",
    "inputs": "FIELD INPUTS: 10k pull-up, 4.7k series (survives 24 V), 100n filter; fused 3V3 out",
    "onewire": "1-WIRE PROBES: one bus, four connectors",
    "esd": "ESD ARRAYS at the connectors",
    "i2c": "I2C EXPANSION on the touch bus (pull-ups not fitted)",
    "mech": "MOUNTING",
}


def main():
    sh = Sheet()
    groups = []
    for p in design.PARTS:
        if not groups or groups[-1][0] != p["group"]:
            groups.append((p["group"], []))
        groups[-1][1].append(p)
    columns = {"power": 0, "devkit": 0, "display": 0, "relays": 0}
    cursor = {0: [25.4, 30.48], 1: [300.0, 30.48]}
    width = 265.0

    for name, parts in groups:
        col = columns.get(name, 1)
        x0, y = cursor[col]
        sh.text(TITLES[name], x0, y, key=name)
        y += 10.16
        x, row_h = x0, 0.0
        for p in parts:
            rot = 90 if p["symbol"] in ROTATE else 0
            pins = pins_of(sh.lib(p["symbol"]))
            pts = [place(px, py, rot) for px, py, _ in pins.values()] or [(0, 0)]
            label_len = max([len(n) for n in p["pins"].values()] + [4]) * 1.3 + 4
            xs, ys = [q[0] for q in pts], [q[1] for q in pts]
            left = -min(xs + [-2.54]) + (label_len if min(xs + [0]) < 0 else 0)
            right = max(xs + [2.54]) + (label_len if max(xs + [0]) > 0 else 0)
            top, bottom = -min(ys + [-5.08]) + 2.54, max(ys + [5.08]) + 2.54
            w, h = left + right + 5.08, top + bottom + 2.54
            new_line = name == "inputs" and p["ref"].startswith("J") and x > x0
            if new_line or x + w > x0 + width:
                x, y, row_h = x0, y + row_h, 0.0
            cx, cy = snap(x + left), snap(y + top)
            fields = {k: v for k, v in p["fields"].items() if k in ("LCSC",) and v}
            if p["fields"].get("note"):
                fields["Note"] = p["fields"]["note"]
            ends = sh.symbol(p["symbol"], p["ref"], p["value"], cx, cy, rot, p["footprint"], fields,
                             dnp=p["fields"].get("dnp", False))
            if rot:  # keep the reference and value readable beside a turned part
                sh.items[-1][9][3] = ["at", cx, cy - 2.54, 0]
                sh.items[-1][10][3] = ["at", cx, cy + 2.54, 0]
            for num, (px, py, pa) in ends.items():
                net = p["pins"].get(num)
                if net:
                    sh.attach(net, round(px, 4), round(py, 4), pa, f"{p['ref']}.{num}")
                else:
                    sh.no_connect(round(px, 4), round(py, 4), f"{p['ref']}.{num}")
            x += w
            row_h = max(row_h, h)
        cursor[col] = [x0, y + row_h + 5.08]

    # Power flags: the rails come from J1 (through the FET) and the DevKitC's regulator.
    x0, y = cursor[0]
    sh.text("POWER FLAGS (for ERC)", x0, y, key="flags")
    for i, net in enumerate(("GND", "+5V", "+3V3")):
        fx_, fy = snap(x0 + 10.16 + i * 20.32), snap(y + 12.7)
        sh.symbol("power:PWR_FLAG", f"#FLG0{i + 1}", "PWR_FLAG", fx_, fy, 0, hide_ref=True, hide_val=True)
        sh.attach(net, fx_, fy, 90, f"flag.{net}")
    sh.write(OUT)
    print("wrote", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
