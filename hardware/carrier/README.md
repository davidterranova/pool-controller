# Carrier board

A 100 × 100 mm, 2-layer board that holds the ESP32-S3 DevKitC on female headers and gives every peripheral its own protected, labelled connector. The relays stay on ready-made relay boards, connected by ribbon cables, so no mains voltage reaches this board. Plan and decisions: [docs/plans/carrier-pcb.md](../../docs/plans/carrier-pcb.md).

Status: **rev 0.2 in these files, not ordered.** ERC and DRC pass with no errors, nothing is left unconnected, and the board matches the schematic. **Rev 0.1** is the board in hand: ordered from JLCPCB on 2026-12-09 (5 boards, 2 assembled), its files at commit `cbe9dcb`. Rev 0.2 differs by one thing: JP1 comes bridged to GPIO 38. How to order it, and the parts and cables that go with it: [ORDERING.md](ORDERING.md).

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
- The flow switch's GPIO: solder jumper JP1 (« FLOW 38|48 », just below the lower socket) connects GPIO 38 or 48. The clone's RGB LED is on 48, so the flow switch goes on **38**.
  - Rev 0.2 comes bridged to 38: a copper strip joins the left pad to the centre pad.
  - On rev 0.1 the jumper is open: **bridge the « 38 » side** with solder (left pad to centre pad).
  - A DevKitC with its LED on 38: cut the strip between the left and centre pads (rev 0.2), then solder the centre pad to the right one.
- A replacement DevKitC needs the same 25.4 mm rows: Espressif's own board (22.86 mm) won't fit.

## Parts

Every part on the board has its LCSC number in `design.py`, so `carrier-bom.csv` uploads to JLCPCB's assembly service as it is. Two are JLCPCB "basic" parts (no assembly fee): the 4.7 µF capacitors and the LED; the resistors, the 100 nF capacitors and the MOSFET were already. The others are "extended".

JLCPCB solders the surface-mount parts. The through-hole ones (C1, J1–J16) and the parts below are bought from LCSC and fitted by hand: quantities in [ORDERING.md](ORDERING.md).

Not soldered to the board, so bought on their own (LCSC numbers, checked 2026-12-09):

| What | For | LCSC |
|---|---|---|
| 3.81 mm plug, 2 / 3 / 4 pins (KANGNEX 15EDGK) | J5, J10 / J6–J9, J12 / J11 | C8466 / C8413 / C7244 |
| 5.08 mm plug, 2 pins (KANGNEX 2EDGK) | J1 | C71370 |
| JST XH housing, 14 / 10 / 6 / 4 pins (XHP-n) | J2 / J3 / J4 / J13, J14 | C157886 / C144408 / C144405 / C144403 |
| JST XH crimp contacts (SXH-001T-P0.6), or pre-crimped XH leads | the ribbons | — |

To check before ordering: the SRV05-4 clone's datasheet against the standard pinout (Semtech's own is C13612), and the 14-pin JST header's and housing's stock (under 1,000 each on 2026-12-09).

## Protection against wiring mistakes

- The 5 V input survives being wired backwards (P-MOSFET Q1), and has a fuse (F1) and a clamp (D1).
- The display and relay ribbons plug into latching JST-XH headers, so they can't go on backwards.
- The 3V3 that leaves the box goes through resettable fuses: F2 for the probes and flow switch, F3 for the I²C ports.
- The button, meter, level and flow inputs survive 24 V wired onto them: a 4.7 kΩ series resistor and the SRV05-4 clamp diodes.
- The 1-Wire data line has only surge protection: 1-Wire needs a low series resistance.
