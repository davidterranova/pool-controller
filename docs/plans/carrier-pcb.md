# Carrier PCB: one board for the S3 controller and everything it drives

Tracking document. One session per work package (WP).
- Planned on 2026-12-03 on `feat/s3-panel`, before S10 (probes, water meter, box), whose wiring this board replaces.
- This plan's branch: `feat/s3-panel-carrier-plan`. In [s3-panel.md](s3-panel.md) it is S17, and S10 depends on its P4.
- Part of the S3 feature: WPs open their PRs **into `feat/s3-panel`** and follow its branch rules ([s3-panel.md](s3-panel.md) « Branches »). Nothing here reaches a released build before 2.0.0.

## Why

Today the S3 runs on the bench with jumper wires: the DevKitC, the display, the Auto button, an 8-channel relay board and the probes are wired point to point. That is fine on a bench, not in a humid equipment room:
- jumper wires work loose and corrode, and nothing protects the inputs that leave the box (probes, meter) from static and pump noise;
- the box needs a clean way to plug and replace each sensor and actuator from outside, through IP67 connectors in its wall;
- the controller will grow: a fill valve, the pool light, dosing pumps or an electrolyser, pH/ORP sensors and water-level sensors. Each would add another loose bundle.

A small carrier board holds the DevKitC and gives every peripheral its own protected, labelled connector. It stays cheap (2 layers, ≤ 100 × 100 mm), simple to assemble by hand, and keeps mains voltage off the PCB.

## Decisions

**2026-12-03: settled with the owner**
- **The relays stay on ready-made opto relay boards**, one ribbon each, not on the PCB.
  - Mains voltage never reaches the PCB: no isolation slots, no thick copper, the cheapest board size.
  - Relays are the part that wears out: a worn or stuck one is an €8 board swapped in two minutes.
  - The loads' voltages (230 V or 24 V) only change the relay boards and the wall connectors, never the PCB.
  - Board A is the 8-channel board already on the bench (pump ×4, fill, light, 2 spare). Board B is a 4-channel board for the dosing group.
- **All 10 relay outputs are direct GPIOs**, driven as today: active-low board, `inverted: true`, `restore_mode: ALWAYS_OFF`. No I²C expander: an expander keeps its last state while the ESP crashes or restarts, and a dosing pump stuck on is the worst failure this system can have.
- **The DevKitC plugs into female headers**, not a module soldered on the board: a dead board is swapped in a minute with the board already tested, and the firmware stays the same.
- **The I²C expansion ports share the touch bus (GPIO 1/2).** It keeps the last free pins for the level and flow inputs. If a sensor ever hangs the bus, the Auto button and the controller's page still work.
- **Three water-level inputs** (low, target, high) from one three-float sensor on one 4-core cable. They replace the single fill float first planned.
- **GPIO 8 and 18 are freed for two of them.** They drove the display's and the touch controller's reset lines; a power-up reset circuit on the carrier (10 kΩ to 3V3, 1 µF to GND) resets both instead, and `pool-controller-s3.yaml` drops its two `reset_pin` settings. Both components support it: the display gets a software reset at setup, and the touch controller needs no reset line. Rejected alternatives: three resistors on one analog pin (harder to debug, a corroded contact reads as another level), an I²C input chip (depends on the bus).
- **Every pin the bench has verified keeps its job**, but for 8 and 18 above.
- **External connectors are IP67** (M8/M12, BNC for pH/ORP probes), not IP63: they cost about the same, and the box sits in humid air near water. On a mains connector, the side that stays live when unplugged has sockets, never pins.

**2026-12-08: the first design (P1 and P2 draft, asked by the owner)**
- **KiCad 10**, the current release, rather than 9. A small generator (`hardware/carrier/gen/`) writes the schematic and the placement from one list of parts and nets (`design.py`); `route.py` routes with Freerouting. Once the board is ordered, the KiCad files become the sources and are edited in KiCad.
- **A solder jumper (JP1) puts the flow switch on GPIO 38 or 48.** The board no longer waits on which of the two drives the clone's RGB LED: bridge the other side once P0 knows.
- **Protection against wiring mistakes** (the owner: « ensure we don't fry the board in case it is misplugged »). A reversed ribbon swaps both supply wires at once, so no diode can stop it: keying does.
  - The display and relay ribbons (J2–J4) plug into **latching JST-XH headers**, not bare pins. Each cable gets an XH housing at the board end and keeps its Dupont plug at the relay board.
  - The 3V3 that leaves the box goes through **resettable fuses**: F2 (0.2 A) for the probes and the flow switch, F3 (0.5 A) for the I²C ports. A shorted cable can't take the ESP32 down.
  - The inputs' series resistor is **4.7 kΩ** (was 330 Ω): 24 V wired onto an input pushes about 4 mA into the SRV05-4's clamp diodes, which they carry indefinitely.
  - The display's SD_CS is held high through 10 kΩ (R22), not tied to 3V3.
  - Not covered: 12/24 V on J1 (D1 clamps until F1 trips and may fail short), and on the 1-Wire data line (1-Wire needs a low series resistance).
- **Placement:** seven field plugs at 3.81 mm and the 5.08 mm power plug don't fit along 100 mm, so J1 (5 V) and J10 (meter) sit on the left edge, below the DevKitC's USB. Two mounting holes move above the field plugs, which fill the bottom corners.
- **A green power LED** (D2) on the 5 V rail.

**2026-12-09: the clone measured (P0, in part)**
- **The clone's pin rows are 25.4 mm apart** (1 in), not Espressif's 22.86 mm. Calipers read about 24.9 mm (an inside reading runs short); a breadboard settled it: the module leaves a free hole on one side only. The board's sockets moved apart to 25.4 mm, centred on the same line; nothing else moved.
- **Pin pitch 2.54 mm and header order match Espressif's DevKitC-1**, end to end.
- **GPIO 48 drives the clone's RGB LED** (a continuity beep from the header's 48 to the LED; the silkscreen only says « RGB »). **The flow switch goes on GPIO 38:** bridge JP1's « 38 » side. JP1 stays, for a clone wired the other way.
- **The reset capacitors are 4.7 µF (were 1 µF), so the display's own pull-ups don't matter.** Measuring them needs a 5 V supply the owner doesn't have; 4.7 µF keeps the reset in the milliseconds with any pull-up the module could carry (a 1 kΩ one leaves about 4 ms; the ST7796 needs 10 µs), and the firmware resets the display in software anyway. Without a pull-up, the reset lasts about 47 ms, still well within the board's boot.
- **A replacement DevKitC must have the same 25.4 mm rows:** Espressif's own board and many listings under its name are 22.86 mm and won't plug in. Check the listing's width (about 28 mm) or the breadboard test.

**2026-12-18: rev 0.2 opened (asked by the owner, while assembling rev 0.1)**
- **JP1 comes bridged to GPIO 38**: a copper strip between its left and centre pads (KiCad's `SolderJumper_3_Bridged12`), so a new board needs no solder there. P0 had settled on 38 before the order, and rev 0.1 still shipped with the jumper open. A DevKitC with its LED on 38 still works: cut the strip and solder the « 48 » side.
- **Only JP1's footprint and the revision text changed on the board.** The footprint was swapped in place, pads where they were, so every track, via and pour is rev 0.1's.
- **Rev 0.2 is not ordered.** It collects what assembly and bring-up (P4) find; the boards in hand are rev 0.1 (files at commit `cbe9dcb`), with JP1 bridged by hand.

## Open questions

- **The loads' voltages**: fill valve, light, dosing pumps, electrolyser (230 V AC, 24 V AC, 12/24 V DC). They choose the relay boards' rating and the wall connectors (P5), not the PCB.

## Contract

Agreed up front, so the WPs can run in parallel.

### System

```mermaid
flowchart LR
  PSU["5 V supply<br/>(built separately)"] -->|J1| C
  subgraph Lid
    LCD["3.5″ touch screen"]
    BTN["Auto button"]
  end
  LCD <-->|"J2 · 14-way ribbon"| C
  BTN -->|J5| C
  C["Carrier PCB<br/>ESP32-S3 DevKitC"] -->|"J3 · 10-way ribbon"| RA["8-ch relay board<br/>V1 · V2 · V3 · Run · Fill · Light"]
  C -->|"J4 · 6-way ribbon"| RB["4-ch relay board<br/>Dosing 1–4 / electrolyser"]
  FS["Flow switch"] -. "feeds the dosing common" .-> RB
  C -->|"J6–J9"| PR["1-Wire probes ×3 (+1 spare)"]
  C -->|J10| WM["Water meter"]
  C -->|"J11 · 4-core"| LV["Level sensor<br/>low · target · high"]
  C -->|J12| FL["Flow switch input"]
  C -->|"J13–J14 · I²C"| CH["pH / ORP boards, isolated<br/>(later)"]
```

Low voltage only on the carrier and its ribbons. The loads' power leaves from the relay boards' terminals to the wall connectors.

### Pin map

The S3 pin map of [s3-panel.md](s3-panel.md) « Hardware », extended. « Today » = verified on the bench (S2, S6, S7).

| Signal | GPIO | Status |
|---|---|---|
| Display SCK / MOSI / CS / DC | 12 / 11 / 10 / 9 | today |
| Display backlight (PWM) | 14 | today |
| Touch SDA / SCL, also the I²C expansion bus | 1 / 2 | today; the expansion ports are new |
| Touch INT | 21 | today |
| Display LCD_RST, touch CTP_RST | — | **new**: from the carrier's RC reset; GPIO 8 and 18 freed |
| Auto button | 17 | today |
| Relay 1–4: pump V1 / V2 / V3 / Run | 4 / 5 / 6 / 7 | today |
| 1-Wire probes | 15 | today |
| Water meter | 16 | today |
| Relay 5: fill valve | 39 | new |
| Relay 6: light | 40 | new |
| Relay 7–10: dosing 1 / 2 / 3 / 4 (or electrolyser) | 41 / 42 / 47 / 13 | new |
| Level low | 3 | new |
| Level target | 8 | new (was LCD_RST) |
| Level high | 18 | new (was CTP_RST) |
| Flow switch | 38 | new: 48 drives the clone's RGB LED (P0); JP1 bridged to 38 |

- Every new output floats at reset, like the four pump relays: the relay boards' inputs then float to off, so every relay stays open while the S3 boots, flashes or restarts (as S7 checked for 4–7).
- GPIO 3 only acts as a boot pin once a one-time fuse is burned (not done): free.
- Still never used: 0, 45, 46 (boot straps; a pull-up on 45 stops the board from booting), 19/20 (USB), 26–37 (flash and octal PSRAM), 43/44 (the serial log).
- Nothing is left spare. More inputs later go on the I²C ports (an input chip), never more outputs (see Decisions).

### Connectors

| Ref | Goes to | Connector · pins | Notes |
|---|---|---|---|
| J1 | 5 V supply | 2-pin pluggable 5.08 mm | feeds the DevKitC's 5V pin, the display and both relay boards |
| J2 | Display (lid) | 14-pin JST-XH (latching, keyed), the display's order: VCC, GND, LCD_CS, LCD_RST, LCD_RS, SDI, SCK, LED, SDO, CTP_SCL, CTP_RST, CTP_SDA, CTP_INT, SD_CS | a straight 14-way cable; SDO not connected, SD_CS high through 10 kΩ |
| J3 | Relay board A, 8 channels | 10-pin JST-XH: GND, IN1–IN8, VCC | the bench board's own order: a straight cable, Dupont at the relay end |
| J4 | Relay board B, 4 channels | 6-pin JST-XH: GND, IN1–IN4, VCC | dosing group |
| J5 | Auto button | 2-pin pluggable 3.81 mm | |
| J6–J9 | 1-Wire probes | 3-pin pluggable 3.81 mm: 3V3, DATA, GND | one bus, one connector per probe; 3V3 through F2 |
| J10 | Water meter (reed contact) | 2-pin pluggable 3.81 mm | |
| J11 | Level sensor | 4-pin pluggable 3.81 mm: GND, LOW, TARGET, HIGH | one 4-core cable, one M12 in the wall |
| J12 | Flow switch | 3-pin pluggable 3.81 mm: 3V3, IN, GND | dry contact or 3.3 V sensor; 3V3 through F2 |
| J13, J14 | I²C expansion | 4-pin JST-XH: 3V3, SDA, SCL, GND | pull-up footprints, not fitted by default; 3V3 through F3 |
| — | ESP32-S3 DevKitC | 2 × 1×22 female 2.54 mm | rows 25.4 mm apart (the clone, P0) |

Every connector's pin names and GPIOs are printed on the board.

### Circuits

- **5 V input:** J1 → resettable fuse (3 A hold) → reverse-polarity P-MOSFET → SMBJ5.0A clamp and 470 µF → the 5 V rail. 3V3 comes from the DevKitC's regulator (the carrier draws under 150 mA from it).
- **Each external input** (meter, button, level ×3, flow): 10 kΩ pull-up to 3V3, 4.7 kΩ in series, 100 nF to GND, a channel of an SRV05-4 ESD array at the connector.
- **3V3 to the field:** resettable fuses, F2 (0.2 A) for the probes and the flow switch, F3 (0.5 A) for the I²C ports.
- **1-Wire:** 4.7 kΩ pull-up from 3V3 to DATA, 100 Ω in series, ESD; a second, unfitted pull-up footprint in parallel (about 2.2 kΩ with both) for long cables. No capacitor.
- **Display and touch reset:** 10 kΩ to 3V3 and 4.7 µF to GND on LCD_RST and CTP_RST: about 47 ms of reset at power-up, still about 4 ms if the display module adds a 1 kΩ pull-up of its own.
- **Relay outputs:** GPIO straight to the board's IN pin, as on the bench.

Peak current: the S3 and display ≈ 0.6 A at Wi-Fi peaks, plus ≈ 75 mA per closed relay. At most six relays close at once (Run and one speed, fill, light, two dosing pumps), so ≈ 1.2 A: a 5 V 3 A supply.

**USB in the box:** don't bridge the DevKitC's IN-OUT pads. A diode then separates USB from 5Vin, so USB and the 5 V supply may be connected together (the bench bridges them for USB-only power and must never have both, [s3-panel.md](s3-panel.md) S6 Decisions).

### Board

- 2 layers, 1.6 mm, ≤ 100 × 100 mm (the fab's cheapest size), copper ground on both sides, four M3 holes.
- Field connectors along one edge, the lid's (J2, J5) and I²C along the opposite one, the relay headers on a side; the DevKitC's USB reaches an edge so it can be flashed in the box.
- Through-hole parts plus 0805 and SOT-23: solderable by hand, or the fab fits the SMD parts.
- Sources in `hardware/carrier/` (KiCad), with the fab outputs (Gerbers, drill, BOM with supplier part numbers, placement) generated from them.
- Conformal coating after assembly, connectors masked.

### Water level

Three floats on one rod, in a stilling tube next to the skimmer so waves don't make them flicker.

| Low | Target | High | Meaning |
|---|---|---|---|
| dry | dry | dry | very low: alarm, fill |
| wet | dry | dry | below target: fill |
| wet | wet | dry | normal: no fill |
| wet | wet | wet | high: fill blocked, alarm |
| any other mix | | | sensor fault: fill blocked, alarm |

- **A cut cable must stop the fill:** each float's contact **opens under water**. A broken cable then reads « wet » on all three: no fill starts, and the high alarm fires. Fill Running Too Long stays the last resort.
- The firmware waits several seconds before believing a change.
- Wired here; what the firmware does with them (automatic fill, the low-level alarm, stopping the pump) is a later feature with its own plan.

### Safety rules for the extensions

- **Fill** follows the level sensors, never a timer alone.
- **Dosing:** the dosing loads' supply passes through a flow switch, so nothing doses into still pipes whatever the firmware does.
- **Electrolyser:** a relay contact in series with its flow-switch or remote input, rather than switching its mains supply.
- **pH and ORP** boards are electrically isolated (the pump and electrolyser make non-isolated readings drift), on I²C, with each probe on its own BNC in the wall.
- Alkalinity and stabiliser have no affordable in-line probe: kit or photometer, entered by hand; their pumps are reserved, rarely used.

### Firmware

- Nothing changes for today's functions but the two reset lines: `pool-controller-s3.yaml` drops `reset_pin` from the display (`mipi_spi`) and the touch (`ft63x6`), and the substitutions `display_reset_pin` and `touch_reset_pin` (P3).
- The new relays and inputs become substitutions and components when the feature that uses each one arrives, never before: an output with nothing deciding when it closes is a risk.

## Acceptance criteria

- [ ] **C1 Board:** ≤ 100 × 100 mm, 2 layers; KiCad's ERC and DRC pass with no error; the fab outputs are generated from `hardware/carrier/` and committed with it (P1, P2).
- [ ] **C2 Today's functions on the carrier:** with the firmware of P3, the screen, touch, Auto button, the four pump relays, the probes and the water meter work as on the bench (M1 and M2's criteria re-run, A5–A7) (P4).
- [ ] **C3 Relays stay open:** all ten outputs stay open at power-up, while flashing, on Restart, on RST and through a power cut, on both relay boards (LEDs or a multimeter on COM/NO) (P4).
- [ ] **C4 New inputs:** each level input and the flow switch reads open and closed on its pin (the pin check of `tools/spike/s3-pins.yaml`, extended); a cut level cable reads « wet » on all three (P4).
- [ ] **C5 Reset without GPIOs:** the screen and touch come back after a restart, an update's reboot and a power cut, ten times each (P3 on the bench, P4 on the carrier).
- [ ] **C6 Power:** a reversed 5 V supply damages nothing; USB and the 5 V supply connected together damage nothing; the 5 V rail stays above 4.75 V with six relays closed and Wi-Fi busy (P4).
- [ ] **C7 Probes:** three probes on three connectors read as on the bench, within their offsets (P4).
- [ ] **C8 Labels:** every connector's pins and GPIOs are printed on the board, and match this plan (P2).

## Work packages

**P0: measure the bench hardware** (any time, no PR needed for the board itself; the findings go in this plan)
- The DevKitC clone: row spacing (calipers), header order end to end, which of GPIO 38 and 48 drives the RGB LED.
- The display module: pull-ups on LCD_RST and CTP_RST, and to which voltage.
- Done when: the three open questions about the hardware are answered in Decisions, and the pin map's 38/48 row names one pin.

**P1: schematic** (depends on P0's row spacing)
- KiCad 10 project in `hardware/carrier/`: every net of the Contract, the BOM with supplier part numbers, a README (what the board is, how to order it).
- Done when: ERC passes; each connector's pinout matches the Contract table; the BOM lists every part with a reference.

**P2: layout and fab outputs** (depends on P1)
- Placement as in « Board », DRC with the fab's rules, the silkscreen labels, the 3D view checked against the DevKitC, the display ribbon and the relay boards' headers.
- Fab outputs generated by a Make target (`make carrier-fab`), so they always match the sources.
- Done when: C1 and C8.

**P3: firmware without the reset pins** (any time)
- `pool-controller-s3.yaml`: drop the two `reset_pin`s and their substitutions; the pin map in [s3-panel.md](s3-panel.md) follows.
- On the bench: the display's LCD_RST and CTP_RST go to an RC on a breadboard instead of GPIO 8 and 18.
- Done when: C5 on the bench; `make` builds the S3 and WROOM configs; the WROOM's config is unchanged.

**P4: order, assemble, bring up** (depends on P2, P3)
- Order 5 boards, assemble one, check the 5 V rail before plugging the DevKitC in.
- Move the bench onto the carrier and run C2–C7.
- Done when: C2–C7, with their evidence in the PR.

**P5: in the box** (S10's « Full wiring »; depends on P4 and the loads' voltages)
- Wall connectors (M8/M12, BNC), the relay boards, the flow switch on the dosing supply, conformal coating.
- Docs: the wiring guide in `hardware/carrier/README.md` (what plugs where, from the wall to the board), linked from the README.
- Done when: S10's criteria hold on the carrier, and the wiring guide lets someone wire it without this plan.

**P6: rev 0.2** (opened during P4)
- What assembly and bring-up show should change on the board, each change in the KiCad files with `make carrier-fab` re-run.
- Done when: P4's findings are in, C1 holds on rev 0.2, and the README lists what differs from rev 0.1. Ordering it is the owner's call.

## Status

| WP | What | Depends on | Branch | Status | PR |
|---|---|---|---|---|---|
| P0 | Measure the DevKitC clone and the display's reset inputs | — | — | done: 25.4 mm rows, header order, RGB LED on 48; the display's reset inputs made moot by 4.7 µF | — |
| P1 | Schematic in KiCad | P0 | feat/s3-panel-carrier-p1-schematic | in progress: on the clone's measured row spacing and header order; every part has an LCSC number (2026-12-09) | — |
| P2 | Layout and fab outputs | P1 | feat/s3-panel-carrier-p1-schematic | in progress: routed, ERC/DRC clean, `make carrier-fab` | — |
| P3 | Firmware without the display's reset pins | — | — | todo | — |
| P4 | Order, assemble, bring up | P2, P3 | — | in progress: rev 0.1 ordered from JLCPCB 2026-12-09 (5 boards, 2 with the surface-mount parts soldered); the through-hole parts come from LCSC and are soldered by hand ([ORDERING.md](../../hardware/carrier/ORDERING.md)); boards and parts received, JP1 bridged to 38 by hand (2026-12-18) | — |
| P5 | In the box, wiring guide (within S10) | P4 | — | todo | — |
| P6 | Rev 0.2: what assembly and bring-up change on the board | P4 | feat/s3-panel-carrier-jp1-prebridged | in progress: JP1 bridged to 38 in copper (2026-12-18); open until P4 ends; not ordered |#128 |

Branches: `feat/s3-panel-carrier-p<n>-<topic>` from `feat/s3-panel`, PRs into `feat/s3-panel`, under its rules.

## Later (each its own plan)

- Automatic fill from the level sensors, the low-level alarm, and whether it stops the pump.
- The light: a switch, a schedule.
- pH and ORP measurement, then dosing (pH-minus, chlorine or the electrolyser), with the flow interlock in hardware and limits in the firmware.
- A second board revision with the ESP32-S3 module soldered on, if the plugged DevKitC ever proves fragile in the humid box.
