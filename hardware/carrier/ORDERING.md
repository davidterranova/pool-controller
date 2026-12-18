# Ordering the carrier board

JLCPCB makes the bare boards and solders the small surface-mount parts (resistors, capacitors, fuses, diodes, the MOSFET, the ESD chips). The through-hole parts (the connectors, the DevKitC sockets and the 470 µF capacitor) come in the same delivery from LCSC and are soldered by hand: 17 parts, about 110 joints, all large.

Two shops, two orders: JLCPCB for the boards, LCSC for the loose parts. They belong to the same group but don't share a basket.

## Before ordering

1. Do the 1:1 paper check: print the board at 100 %, check that its 100 mm ruler measures 100 mm, and push the DevKitC's pins through the socket holes. Both rows must go in without bending.
2. Make the fab files from a clean board:

   ```sh
   make carrier-fab
   ```

   It stops if ERC or DRC finds anything, then writes three files in `hardware/carrier/fab/`:

   | File | What JLCPCB does with it |
   |---|---|
   | `carrier-gerbers.zip` | makes the bare board |
   | `carrier-bom.csv` | which part goes where (LCSC numbers) |
   | `carrier-cpl.csv` | where each surface-mount part sits and how it's turned |

## JLCPCB: boards and assembly

Field names as on jlcpcb.com; leave every field not named here at its default.

### 1. The board

1. jlcpcb.com → « Order now » → « Add gerber file » → `carrier-gerbers.zip`. The preview shows a 100 × 100 mm, 2-layer board: the ruler should agree.
2. Check or set:

   | Field | Value | Why |
   |---|---|---|
   | Base Material | FR-4 | |
   | Layers | 2 | detected from the zip |
   | Dimensions | 100 × 100 mm | detected; at or under 100 × 100 is the cheapest size |
   | PCB Qty | 5 | the minimum |
   | PCB Thickness | 1.6 mm | the female sockets and the plugs are made for it |
   | PCB Color | Green | the cheapest and fastest |
   | Surface Finish | HASL lead-free | |
   | Outer Copper Weight | 1 oz | the tracks are sized for it |
   | Mark on PCB / Remove order number | default | JLCPCB prints a small order number somewhere free |

### 2. Assembly

3. Switch on « PCB Assembly ».

   | Field | Value | Why |
   |---|---|---|
   | PCBA Type | Economic | every surface-mount part is on the top side |
   | Assembly Side | Top Side | |
   | PCBA Qty | 2 | one to use, one spare; the other 3 boards come bare |
   | Tooling holes | Added by JLCPCB | |
   | Confirm Parts Placement | Yes | an engineer checks each part's orientation before soldering, for a few dollars |

4. « Next », check the board preview, « Next » again.
5. Upload `carrier-bom.csv` as the BOM and `carrier-cpl.csv` as the CPL, then « Process BOM & CPL ».

### 3. The parts list

6. Each row shows the part JLCPCB matched from its LCSC number. Check:
   - **Every surface-mount row is ticked**: C2–C11, D1, D2, F1–F3, Q1, R1–R22, U1, U2.
   - **The through-hole rows can't be placed** (C1, J1–J16): JLCPCB says they're missing from the CPL. That's expected: untick them or leave them unselected. They come from LCSC instead (below).
   - **Stock**: a row out of stock at JLCPCB can often be bought into your JLCPCB parts library from LCSC (the page offers it). For U1/U2, the alternative is Semtech's SRV05-4, C13612.
   - **Basic or extended**: about $3 per extended part type, once per order. F1, F2, F3, D1 and U1/U2 are extended: about $15. Everything else is basic.
7. « Next ».

### 4. Placement

8. The placement preview draws each part over its footprint. Turn the view to each polarised part and check its mark lines up with the board's:

   | Part | Its mark | On the board |
   |---|---|---|
   | D1 (SMB) | the band, the cathode | the footprint's band (its +5V pad) |
   | D2 (LED) | the cathode mark | the footprint's cathode side |
   | Q1 (SOT-23) | one pin alone on one side | the footprint's single pad |
   | U1, U2 (SOT-23-6) | the pin-1 dot | the footprint's pin-1 corner |

   `fab.py` already turns Q1 (SOT-23) by 180° and U1/U2 (SOT-23-6) by 270° to match JLCPCB's part models; the preview should show them right. A part the wrong way round: select it and rotate it by 90° steps in the preview. « Confirm Parts Placement » catches what you miss, but only if it's ticked.
9. « Next », then « Save to cart ». The price shows there: roughly $50–80 for five boards with two assembled, shipping included, most of it the assembly setup and the extended-part fees. The total doesn't grow much with more boards.

## LCSC: through-hole parts and cable parts

One basket on lcsc.com. Quantities for **two boards**; LCSC sells some parts only in packs of 5 or 10, so take the next pack size.

### Soldered by hand on the board

| Ref | What | LCSC | Per board | For 2 |
|---|---|---|---|---|
| C1 | 470 µF 16 V, 8 mm, radial | C432444 | 1 | 2 |
| J1 | 5.08 mm header, 2 pins | C3697 | 1 | 2 |
| J2 | JST B14B-XH-A, 14 pins | C158022 | 1 | 2 |
| J3 | JST B10B-XH-A, 10 pins | C144400 | 1 | 2 |
| J4 | JST B6B-XH-A, 6 pins | C144397 | 1 | 2 |
| J13, J14 | JST B4B-XH-A, 4 pins | C144395 | 2 | 4 |
| J5, J10 | 3.81 mm header, 2 pins | C8387 | 2 | 4 |
| J6–J9, J12 | 3.81 mm header, 3 pins | C8406 | 5 | 10 |
| J11 | 3.81 mm header, 4 pins | C7245 | 1 | 2 |
| J15, J16 | 1×22 female socket, 2.54 mm | C7499337 | 2 | 4 |

### Plugs for the field cables

| For | What | LCSC | Per board |
|---|---|---|---|
| J1 | 5.08 mm plug, 2 pins | C71370 | 1 |
| J5, J10 | 3.81 mm plug, 2 pins | C8466 | 2 |
| J6–J9, J12 | 3.81 mm plug, 3 pins | C8413 | 5 |
| J11 | 3.81 mm plug, 4 pins | C7244 | 1 |

### Ribbon cables

| For | Board end | Other end |
|---|---|---|
| J2, display | XH housing, 14 pins: C157886 | the display's 1×14 header: a 1×14 Dupont female housing |
| J3, relay board A | XH housing, 10 pins: C144408 | the relay board's 1×10 header: a 1×10 Dupont female housing |
| J4, relay board B | XH housing, 6 pins: C144405 | the relay board's 1×6 header: a 1×6 Dupont female housing |
| J13, J14, I²C | XH housing, 4 pins: C144403 | whatever the module has |

The contacts, two ways:
- **No crimp tool**: pre-crimped leads with an XH contact on one end and a Dupont female on the other (sold as « XH2.54 to Dupont » leads, 20–30 cm). Push each end into its housing until it clicks.
- **Crimping**: JST SXH-001T-P0.6 contacts for the XH end and Dupont female contacts for the other, with a crimp tool for each.

About 40 wires per set: 14 + 10 + 6 + 4 + 4.

## Building the cables

Every ribbon is straight: pin 1 at one end goes to pin 1 at the other.

- **Pin 1** on each XH header is its square pad, marked on the silkscreen, and the housing only goes on one way. Before plugging in, check each cable with a multimeter: the first wire is GND on the relay cables, VCC on the display cable (table below).
- **The display cable** stays at or under 30 cm: it carries the screen's fast SPI signals.
- **Relay board B**: its header order isn't fixed until it's bought. Buy one whose header reads GND, IN1–IN4, VCC; otherwise swap the wires in its Dupont housing to match.

| Cable | Board header, pin 1 → last |
|---|---|
| J2 display | VCC (5 V), GND, LCD_CS, LCD_RST, LCD_RS, SDI, SCK, LED, SDO (not connected), CTP_SCL, CTP_RST, CTP_SDA, CTP_INT, SD_CS |
| J3 relay board A | GND, IN1–IN8, VCC (5 V) |
| J4 relay board B | GND, IN1–IN4, VCC (5 V) |
| J13, J14 I²C | 3V3, SDA, SCL, GND |

## When the boards arrive

1. Solder the lowest parts first: the 3.81 mm and 5.08 mm headers, the XH headers, then the two DevKitC sockets, then C1 (its stripe, the minus side, away from the « + » on the board).
   - Hold each socket straight with the DevKitC plugged in while you solder its first and last pins, so the module fits afterwards.
2. Before plugging anything in, with a multimeter on its continuity range: no short between +5V and GND, nor between +3V3 and GND.
3. JP1 (« FLOW 38|48 », just below the lower DevKitC socket) puts the flow switch on GPIO 38.
   - Rev 0.1: bridge the « 38 » side with solder (left pad to the centre pad).
   - Rev 0.2 comes bridged: nothing to solder.
   - Either way, check for a beep between the socket's pin « 38 » and JP1's centre pad, and none from pin « 48 ».
4. Power J1 from a 5 V supply with nothing plugged in: the green LED lights and +5V reads 5 V. Then plug in the DevKitC and check that +3V3 reads 3.3 V.
5. Then the display, then the relay boards, one at a time.
