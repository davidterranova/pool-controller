# Carrier board

A 100 × 100 mm, 2-layer board that holds the ESP32-S3 DevKitC on female headers and gives every peripheral its own protected, labelled connector. The relays stay on ready-made relay boards, connected by ribbon cables, so no mains voltage reaches this board. Plan and decisions: [docs/plans/carrier-pcb.md](../../docs/plans/carrier-pcb.md).

Status: **rev 0.1, routed.** ERC and DRC pass with no errors, nothing is left unconnected, and the board matches the schematic. Not ordered yet: the rest of P0 and the supplier part numbers come first.

## Files

| File | What |
|---|---|
| `carrier.kicad_sch` | The schematic (KiCad 10), one A2 sheet in labelled blocks |
| `carrier.kicad_pcb` | The board: outline, placement, silkscreen, ground pours |
| `gen/design.py` | Every part and net, written once: the source the two files above are generated from |
| `gen/make_sch.py` | Writes the schematic from `design.py` |
| `gen/make_pcb.py` | Places the board from the schematic's netlist (run it with KiCad's Python) |
| `gen/route.py` | Sets the track widths, routes with Freerouting, pours and stitches ground |

## Regenerate

```sh
KICAD=/Applications/KiCad/KiCad.app/Contents
cd hardware/carrier/gen
python3 make_sch.py
$KICAD/MacOS/kicad-cli sch erc ../carrier.kicad_sch
$KICAD/MacOS/kicad-cli sch export netlist --format kicadsexpr -o /tmp/carrier.net ../carrier.kicad_sch
$KICAD/Frameworks/Python.framework/Versions/Current/bin/python3 make_pcb.py /tmp/carrier.net
$KICAD/Frameworks/Python.framework/Versions/Current/bin/python3 route.py   # needs Java and the Freerouting jar
$KICAD/MacOS/kicad-cli pcb drc --schematic-parity --refill-zones --save-board ../carrier.kicad_pcb
```

`route.py` needs Java 21 or later and Freerouting's jar (`FREEROUTING_JAR`, default `~/.local/share/freerouting/freerouting-2.6.0.jar`). Regenerating the board overwrites it, routing included. Once the board is routed, edit it in KiCad and stop regenerating it. Then make schematic changes in KiCad too, and bring them across with « Update PCB from Schematic ».

## The DevKitC it fits (P0)

- Row spacing **25.4 mm**, the bench clone's (Espressif's own board is 22.86 mm): `DEVKIT_ROW_SPACING` in `design.py`. Measured with a breadboard: a 25.4 mm module leaves a free hole on one side only.
- Header order: Espressif's DevKitC-1, printed beside every socket pin; the clone matches.
- The flow switch's GPIO: solder jumper JP1 connects GPIO 38 or 48. The clone's RGB LED is on 48, so **bridge the « 38 » side** (left pad to centre pad).
- A replacement DevKitC needs the same 25.4 mm rows: Espressif's own board (22.86 mm) won't fit.

## Protection against wiring mistakes

- The 5 V input survives being wired backwards (P-MOSFET Q1), and has a fuse (F1) and a clamp (D1).
- The display and relay ribbons plug into latching JST-XH headers, so they can't go on backwards.
- The 3V3 that leaves the box goes through resettable fuses: F2 for the probes and flow switch, F3 for the I²C ports.
- The button, meter, level and flow inputs survive 24 V wired onto them: a 4.7 kΩ series resistor and the SRV05-4 clamp diodes.
- The 1-Wire data line has only surge protection: 1-Wire needs a low series resistance.
