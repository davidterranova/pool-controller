# Pool Controller

How the device works: what's wired to what, installing and setting it up,
updates, the control logic, and how to set it up in Home Assistant. For
repo/tooling info (building it yourself), see [README.md](README.md).

## What it does

Runs a variable-speed pool pump on an autonomous daily filtration schedule —
computed on-device from water temperature and today's sunrise/sunset, not
set by hand — with a manual override and a freeze-protection rule that
always takes priority. With an optional water meter on the fill line, it
also counts the water added and raises an alarm when a fill runs too long
(see [Fill meter](#fill-meter)). It's designed to keep running correctly
even if Home Assistant is offline — HA is for configuration and visibility,
not a dependency for correct operation.

## Hardware

- **Board**: ESP32 DevKit V1, 30 pins (DOIT layout), ESP32-WROOM-32 module,
  4 MB flash, CP2102 or CH340 USB (`esp32dev`, Arduino framework). The
  firmware is built with `minimum_chip_revision: "3.1"`: the chip must be
  revision v3.1 or later (ESP32-D0WD-V3; `esptool.py chip_id` shows it), or
  the published image won't start. The install page draws the pinout and
  every part's wiring: <https://pool-controller.kitesize.fr/#cablage>.
- **GPIO4** — OneWire bus for three DS18B20 temperature sensors, wired as a
  genuine daisy-chain (each sensor's leads spliced in-line between the
  previous and next, not a star/hub of separate stubs), each powered from
  its own VDD lead (red → 3V3, yellow data → GPIO4, black → GND; no
  parasite power), read as
  `Pool Return Temperature`, `Equipment Pad Temperature` and
  `Outdoor Temperature`. Which probe is which is a setting, not compiled in:
  see [Controller settings](#controller-settings).

  ESPHome does **not** enable GPIO4's internal pull-up for this bus — you
  need an external ~3–4.7kΩ resistor between the data line and 3.3V, or the
  sensors won't respond. If you rewire the bus or swap a DS18B20, press
  Rescan Probes and give the new probe its role (Pool/Pad/Outdoor Probe);
  Detected Probes shows each address with its live reading, so warming one
  probe in your hand tells which is which. A probe that reads a little off
  is calibrated with its own offset (Pool/Pad/Outdoor Probe Offset, see
  [Controller settings](#controller-settings)); the offset stays with the
  probe when it changes roles.

  **Counterfeit sensors break the whole bus, not just themselves.** Adding
  the third sensor initially caused total bus failure (`Found no devices!`)
  regardless of wiring, pull-up value, topology, or which physical unit sat
  in that slot — but never affected the other two as long as only two were
  connected. That signature (instant, total failure the moment a third
  device joins, not gradual CRC flakiness) turned out to be a counterfeit/
  clone DS18B20 that didn't correctly implement the 1-Wire ROM-search bit-
  arbitration protocol: it can work fine alone, but corrupts reset/search
  timing for every device sharing the bus once it has to arbitrate with
  others. Swapping in a sensor from a different source fixed it outright.
  If you ever see the same symptom (2 sensors solid, 3+ instantly dead, no
  wiring fix helps), suspect the newest sensor's authenticity before
  re-wiring again.

- **Pump speed relays, driven directly via GPIO** — no networked relays,
  no Wi-Fi dependency for pump control at all. An [Elegoo 8-channel 5V
  relay module with optocoupler](https://www.amazon.fr/dp/B06XL1F53G) (or
  the functionally identical SainSmart-style board sold under other names)
  is wired straight to four ESP32 GPIOs. Only 4 of its 8 channels are used;
  the rest are spare for future projects.

  | Relay | Config variable | GPIO | Pump terminal |
  |---|---|---|---|
  | 1 | `relay_v1_pin` | `GPIO26` | DI1 — Speed V1 (Low) |
  | 2 | `relay_v2_pin` | `GPIO25` | DI2 — Speed V2 (Medium) |
  | 3 | `relay_v3_pin` | `GPIO14` | DI3 — Speed V3 (High) |
  | 4 | `relay_run_pin` | `GPIO27` | DI4 — Run/Stop |

  The pump is a Hayward variable-speed pump of the VSTD range, driven
  through its 5-wire digital-input cord: each relay's `NO` to one input
  (DI1 brown, DI2 green, DI3 white, DI4 red) and the four relays' `COM`
  together to the cord's common (C, black). The inputs are dry contacts
  powered by the pump itself. DI4 must be closed for any input to act (open,
  the pump stays stopped and shows `dSTOP`), and a closed speed input takes
  priority over the pump's own program. Unplug the pump and wait 5 minutes
  before opening it; insulate the cord's unused wires.

  These are set in the `substitutions:` block at the top of
  `pool-controller.yaml` — edit them if your wiring uses different GPIOs.
  Each relay is wired to its channel's `COM`/`NO` contacts, not `NC` — if
  the ESP32 loses power or crashes, every relay de-energizes back to open,
  matching the pump's default "everything off" state rather than leaving a
  speed or run signal latched active.

  Two things about this board that aren't obvious from a datasheet skim:

  - **Active-LOW trigger.** Pulling an `IN` pin to GND *closes* that relay;
    driving it HIGH keeps it open — backwards from what most people expect.
    That's why every `switch:` entry for these relays has `inverted: true`
    on its pin — ESPHome's `switch.turn_on` still means "logically on" from
    there.
  - **JD-VCC jumper.** A jumper cap bridges `VCC` and `JD-VCC` on the
    board. Leave it in place — bridged, one 5V feed (shared with the
    ESP32's own supply) powers both the opto-isolator side and the relay
    coils. Removing it allows powering them from separate supplies for
    full galvanic isolation, which isn't needed here since these relays
    only switch the pump's low-voltage DI lines, never mains.

  These four switches are `internal: true` in the config — no HA entity is
  created for them. They're only ever driven through `apply_speed`'s
  break-before-make sequencing below; exposing them individually in HA
  would let someone bypass that sequencing by accident.

- **GPIO33** — optional: a pulse water meter on the pool's fill-in line (an
  AJN15TI: a reed-switch dry contact, 1 pulse per litre, passive), its green
  signal wire to GPIO33
  (`water_meter_pin` in pool-controller.yaml; internal pull-up), the black
  one to GND. It gives the fill flow, counts the
  water added and alarms on a fill that runs too long; an update waits for
  a fill to end. Without one, turn **Fill Meter** off: see
  [Fill meter](#fill-meter).

These GPIOs are the published firmware's: the install page installs them
as they are. Other pins mean building it yourself (README, Development
builds).

### ESP32-S3 board (in progress)

The touch-panel build (`pool-controller-s3.yaml`, plan:
[docs/plans/s3-panel.md](docs/plans/s3-panel.md)) runs on an
ESP32-S3-DevKitC-1 N16R8 clone with an IPEX antenna connector: 16 MB
flash, 8 MB octal PSRAM. The display's wiring is under
[Local touch panel](#local-touch-panel).

| Signal | S3 GPIO | WROOM |
|---|---|---|
| Relays V1 / V2 / V3 / Run | 4 / 5 / 6 / 7 | 26 / 25 / 14 / 27 |
| OneWire probes | 15 | 4 |
| Water meter | 16 | 33 |
| Auto button | 17 | — |
| Display and touch | 1, 2, 8–12, 14, 18, 21 | — |

The WROOM's pins don't carry over: 33 is an octal-PSRAM pin on the S3.
Never wire 0, 3, 45, 46 (boot straps), 19, 20 (USB), 26–37 (flash and
PSRAM) or 43, 44 (the serial log). Spare: 13, 39–42, 47.

- **Antenna:** fit the pigtail and an external dipole, and never run the
  board without it. On some modules the IPEX connector is the only antenna
  (a shield covers the whole module, no printed antenna); on others it sits
  behind a 0 Ω select resistor next to a printed antenna, to move with a
  solder blob.
- **Relays:** the same 8-channel board, wired to the pump as above
  (`COM`/`NO`, the JD-VCC jumper in place); only its inputs move: IN1–IN4
  to GPIO 4, 5, 6 and 7, its VCC to the 5 V supply and its GND to the
  board's. GPIO 4–7 are no boot straps and float until the firmware drives
  them, so the active-low inputs stay off and the relays open while the S3
  starts or is flashed.
- **Probes:** the same three DS18B20 on one daisy-chained bus, data to
  GPIO15 with the ~4.7 kΩ pull-up to 3.3 V. Press Rescan Probes and give
  each its role, as on the WROOM.
- **Auto button:** a momentary switch between GPIO17 and GND (internal
  pull-up, debounced). A press puts Manual Override back to `Auto`, logged
  under the `panel` tag. It's in the board's hardware block, not the panel,
  so it works with the screen asleep, or with the touch controller
  unplugged or dead.
- **Flashing over USB:** the first flash may need BOOT held while pressing
  RST. After a flash, esptool's reset can leave the board in download
  mode: press RST once.

### Relay sequencing

Every speed change goes through a break-before-make sequence
(the `apply_speed` script), not a direct switch:

1. Open the Run relay, wait 500ms.
2. Open **all three** speed relays unconditionally — including when the
   target is "Off" itself, so switching to Off can't leave whatever speed
   was previously selected still energized.
3. If the target isn't "Off": wait 300ms, close the one relay for the
   target speed, wait 300ms, then close the Run relay again.

Each speed branch also clears the other two relays itself, redundant with
the unconditional step above — the "never two speed relays on at once"
guarantee holds within each branch on its own, not dependent on remembering
a preceding step elsewhere in the script. Combined with the break-before-make
sequencing, the pump is never left running while its speed input changes
underneath it either.

Manual Override changes apply immediately (an `on_value:` trigger executes
the same evaluation the 30s interval runs), rather than waiting for the next
polling tick — the 30s interval still exists for the freeze-protection and
schedule checks, which have no "changed" event of their own to react to.

## First setup

The install page, <https://pool-controller.kitesize.fr/>, puts the published
firmware on a board from **Chrome or Edge on a computer** (Web Serial, over
USB; not from a phone). The board alone is enough to install; the wiring
can come after.

1. **Install.** Plug the board in, « Install » (« Installer »), pick its port, then
   **Install Pool Controller** and **Install**. Every install erases the
   board first: the page is for a new board or one to start over, never
   for a controller in service, which updates itself (see
   [Updates](#updates)). About two minutes.
2. **Wi-Fi.** Right after, the install window asks for the home network
   (**Configure Wi-Fi**): it goes over the USB cable (Improv), and the
   controller keeps it once it has connected. **Skip** it, or let it fail,
   and the controller opens its hotspot `pool-controller` (open) instead:
   join it from a phone and open http://192.168.4.1.
3. **Its page.** Open http://pool-controller.local (or **Visit Device** in
   the install window; or the address your router gives `pool-controller`).
   With no page password yet it opens without a login screen, on the
   **setup wizard**, in the browser's language (EN | FR | ES at its top
   right to change it): Password → Wi-Fi → Position → Probes → Home Assistant
   (« Mot de passe » → « Wi-Fi » → « Position » → « Sondes » → « Home Assistant »), one
   step per item Setup State lists (see
   [Controller settings](#controller-settings)). Set the page password
   first: until then anyone on the network can open the page. Setting it
   logs this browser in with it; any other then gets the login screen. A step left
   for later reopens where it was. « Probes » (« Sondes ») also asks about the fill meter,
   optional and never blocking: « I have a meter » (« J'ai un compteur ») runs its pulse test
   (open the fill tap), « No meter » (« Pas de compteur ») turns Fill Meter off (see
   [Fill meter](#fill-meter)).
4. **Home Assistant**, at the wizard's last step: add the controller
   (Settings › Devices & Services › ESPHome; it is usually discovered), and
   Home Assistant sets its encryption key itself (see
   [Home Assistant configuration](#home-assistant-configuration)). Without
   Home Assistant: « I don't use Home Assistant » (« Je n'utilise pas Home Assistant ») closes the API with a
   key nobody sees. **Add to Home Assistant** in the install window does
   the same as adding it by hand; it can wait for this step.

A controller built from this repo instead (other GPIOs, a change to the
firmware) is flashed with `make flash` and set up the same way, from step 3
(README, Development builds).

## Updates

An installed controller never goes back to the install page: it updates
itself from the published releases (`firmware/manifest.json` on the same
site), over HTTPS, and keeps every setting (they live in its own storage,
which an update doesn't touch). Not every release carries a firmware: one
that changes only the Home Assistant card leaves the controller alone, so its
version can trail the card's.

- **Automatic, by default.** **Auto Update** is on; **Update Check
  Interval** (`on_request`, `6h`, `24h`, `7d`; 24 h by default; see
  [Controller settings](#controller-settings)) says how
  often it looks, the first time a minute after boot. What a scheduled
  check finds, it installs.
- **On request.** « Check » (« Vérifier ») (Check for Update) looks now, but never
  installs by itself, Auto Update or not; « Install » (« Installer ») then installs: on
  the controller's page (« Controller settings » (« Réglages contrôleur ») › Firmware), in Home Assistant
  (Settings › Updates, the **Firmware** update entity) or in the pool card
  (« Controller settings » (« Réglages contrôleur ») › Firmware). With `on_request` (« À la demande »)
  nothing is checked on a schedule.
- **The gate.** Every install, Home Assistant's included, waits while a
  Manual Override or a fill runs (a reboot would end the override, and lose
  the meter's pulses), then starts by itself. « A fill runs » is **Fill
  Running** (see [Fill meter](#fill-meter)), so nothing waits for a fill
  while Fill Meter is off. **Cancel Update** (« Annuler
  la demande ») drops a waiting install.
- **Update Status** says where it is, as a code: `unchecked`, `checking`,
  `up_to_date`, `available`, `pending:override` or `pending:fill` (an
  install waiting at the gate), `installing`, `error:check`,
  `error:install`. The page and the card translate it; Home Assistant's
  device page shows the code as it is. (Before 1.11.0 these were French
  words, `non vérifié` … `erreur (installation)`, which the card still
  reads.) A failed install keeps the running firmware and is tried again at
  the next scheduled check.
- The install downloads in one go and reboots: the page and Home Assistant
  lose the controller for a minute or so, and the pump keeps its plan
  through the reboot.

Not gated: `make ota` from a checkout, a developer's own call (README,
Development builds). A controller running such a build should have Auto
Update off, or the next release replaces it.

## Factory reset

« Controller settings » (« Réglages contrôleur ») › « Reset » (« Réinitialiser ») on the controller's page (or the **Factory
Reset** button), after a confirmation. A selective erase, not ESPHome's:

- **erased**: the page and OTA passwords, the saved Wi-Fi, the API key
  (Home Assistant loses the link);
- **kept**: the probe roles and offsets, the position and timezone (so the filtration
  plan and freeze protection go on), the filtration, freeze, fill meter and
  update settings, the history kept on the controller, and the firmware.

It reboots into setup mode on its open hotspot `pool-controller`: join it
and open http://192.168.4.1, where the wizard asks only for what was
erased (a page password, the Wi-Fi, then Home Assistant). To start from a
blank board instead, install it again from the install page, which erases
everything.

## Coming from a secrets.yaml build

A controller still running a firmware built with `secrets.yaml` (v1.3.x)
moves over once, with `make migrate` from the checkout holding that file:
one OTA carries every setting over (Wi-Fi, API key, passwords, position and
timezone, probe roles), and it comes back set up and still paired with
Home Assistant, with nothing to do on the page. Then it updates like any
other. See the README.

## Moving to a new board

A replacement board (a spare, or the ESP32-S3 with its touch panel) starts
with none of the old one's settings and history. Everything a person reads
on the old one can be written to the new one, while both are on the
network, the old one only read:

- the settings, through their own entities, then **Apply Filtration
  Config**;
- the fill water, through **Fill Water Import** (one line of Fill Water
  Days, one of Fill Water Months);
- the 7-day history and today's running values, through **History
  Import**, in this order: `daily:` (Daily History), then `plan:`,
  `outdoor:` and `pad:` (Daily Plan, Outdoor and Equipment Pad History),
  then `today:`. Each line is the old controller's string after its tag,
  and the new one then shows the same strings.

Passwords, the API key and Wi-Fi are write-only and set again by the
setup wizard. `make transfer` does all of it in that order, then reads
everything back and fails on any difference; see the README's « Moving a
controller to a new board ». A probe role moves only once its probe is on
the new board's bus (Rescan Probes): until the probes are moved, pick them
on the new board's page afterwards.

## Location & clock

The autonomous filtration schedule needs today's sunrise/sunset and true
local midnight, so it needs the pool's position and timezone. Both are
settings of the controller (see [Controller settings](#controller-settings)),
never compiled in: together they reveal the pool's approximate location.

- **Latitude / Longitude** — decimal degrees, rounded to 0.01° (about 1 km),
  given to ESPHome's `sun:` component for today's sunrise/sunset.
- **Timezone** — a POSIX TZ string (`CET-1CEST,M3.5.0,M10.5.0/3`), applied
  to the clock at boot and when it changes; the page and the pool card
  convert the IANA zone (Europe/Paris) and also store it as **Timezone
  Name**, for display. The YAML keeps a neutral `timezone: UTC0`.

Until all three are set, the schedule computes no plan: Schedule Not
Computed turns on at once and **Schedule Waiting For** says what's missing
(`position`, `timezone`, then `clock`, `pool probe`, `pool temperature` or
`sunrise/sunset` for the other reasons a plan can't be made). Freeze
protection runs regardless, once the pool probe has its role.

## Controller settings

From [device-settings.yaml](device-settings.yaml), a package of the
firmware: everything that used to come from `secrets.yaml` or the YAML, now
set on the controller (its page, Home Assistant, or Improv serial for the
network) and kept in its NVS, which a firmware update never touches.

- **Setup State** — `configured`, or what's missing, in the setup order:
  `page_password`, `wifi`, `position` (latitude, longitude and timezone),
  `probes` (the pool probe), `api_key`.
- **Page Password** — what the page's login screen asks for (a password
  only, no user name; see [Local web UI](#local-web-ui)). While none is set,
  the page opens without a login: setup mode. A new one applies at once, no
  reboot, and logs out every browser; the page that set it logs back in
  with it.
- **Logout All Devices** — ends every login session: each browser,
  this one included, gets the login screen. On the page: « Controller settings » (« Réglages contrôleur ») › « Access » (« Accès ») › « Log out all devices » (« Déconnecter tous les appareils »).
- **OTA Password** — guards plaintext firmware uploads (`make ota`). A
  random one is made at first boot, so OTA is never open; set your own to
  upload from a checkout.
- **API Key** — Home Assistant sets it itself when you add the device. The
  page can paste an existing key (base64 of 32 bytes), or **Generate API
  Key** for use without Home Assistant (a key nobody sees, closing the API);
  **Forget API Key** clears it, to hand the controller to Home Assistant.
  Until a key is set, the API is open on the LAN, as for any ESPHome device
  being added.
- **Latitude, Longitude, Timezone, Timezone Name** — see
  [Location & clock](#location--clock).
- **Pool Probe, Pad Probe, Outdoor Probe** — which DS18B20 is which:
  `none` or one of the addresses on the bus (as ESPHome writes them,
  `52000000518fe928`). A probe has one role at most: giving it to another
  role clears the first. A role with no probe reads unknown. **Detected
  Probes** lists every address with its reading (`--` for one that doesn't
  answer), refreshed every minute; **Rescan Probes** searches the bus again.
  Home Assistant sees options a rescan added once it reconnects.
- **Pool Probe Offset, Pad Probe Offset, Outdoor Probe Offset** — the
  calibration of the probe each role has, in °C (−5 to +5, by tenths; 0 by
  default), added to its readings: +0.5 when the probe reads half a degree
  under a reference thermometer. It applies at once, to everything that
  reads the temperature: the filtration plan, freeze protection, the day's
  min/max and the history (a min/max already recorded today keeps the old
  offset). Detected Probes stays raw, so it still tells the probes apart.
  The controller keeps each offset with its probe (by address, up to 8
  probes): give a probe another role, or swap two, and each keeps its own
  offset; the role's Probe Offset then shows its new probe's. With 8
  probes kept, calibrating a new one makes a probe that has no role forget
  its offset, and the log names it. A role with no probe has nothing to
  calibrate. Set it with a slider on the controller's
  page, in « Controller settings » › « Probes » (« Réglages contrôleur » ›
  « Sondes »), under each probe that has a role, with − / + by a tenth; in the
  card's « Settings » › « Probes » (« Réglages » › « Sondes ») under each
  reading, or on Home Assistant's device page.
- **Factory Reset** — forgets the page and OTA passwords, the page's login
  sessions, the API key and the saved Wi-Fi, keeps everything else (probe roles and offsets, position, timezone,
  filtration and freeze settings, history), and reboots into setup mode on
  the hotspot. The page asks for a confirmation first. See
  [Factory reset](#factory-reset).
- **Auto Update, Update Check Interval, Check for Update, Cancel Update,
  Update Status, Firmware** — see [Updates](#updates). Update Check
  Interval's options are codes: `on_request`, `6h`, `24h`, `7d` (24h by
  default); the page and the card show them translated, Home Assistant's
  device page as they are. Before 1.11.0 they were « À la demande »,
  « 6 h », « 24 h », « 7 j »: the choice is kept across that update (it is
  stored as hours), but an automation that picks the option by its French
  text must use the code now.
- **Fill Meter, Fill Alarm After, Detect Fill Meter** (from
  [fill-meter.yaml](fill-meter.yaml)) — whether the fill-line water meter
  is there (on by default), how long a fill may run before the alarm (60
  min by default, `0` = never), and its pulse test. On the controller's
  page in « Controller settings » (« Réglages contrôleur ») › « Water meter » (« Compteur d'eau »), in Home Assistant under the
  device's Configuration. See [Fill meter](#fill-meter).

Page Password, OTA Password and API Key are write-only: the controller never
sends them back, to a page or to Home Assistant (a text in password mode
would still send its value); Setup State tells whether each is set.

## Control logic

Re-evaluated every 30 seconds, highest priority wins:

1. **Freeze protection** — if `Pool Return Temperature` drops below
   **Freeze Protection Temperature** (number, HA- and page-editable,
   default 3 °C, 0–10 in steps of 0.5, applied at once), force `Low` speed.
   This overrides everything else, including manual override,
   unconditionally.
2. **Manual Override** (select, HA-editable) — if set to anything other
   than `Auto`, forces that speed. It **ends on its own** after **Manual
   Override Timeout** minutes (number, HA-editable, default 60, step 5, up
   to 480): on the next 30-second tick past the deadline the controller puts
   the select back to `Auto` itself, with or without Home Assistant. Setting
   the timeout to `0` makes the override open-ended again — then only a hand
   or a reboot returns it to `Auto` (see *Why it doesn't depend on Home
   Assistant* below). The timeout applies to every way of setting an
   override, not just the select: the `Pump` fan entity maps a fan-off to
   Manual Override `Off`, so a room- or scene-wide "off" from a voice
   assistant or a HomeKit bridge parks the pump until someone notices —
   with the timeout non-zero, that override expires. Picking a different speed, or editing the timeout, restarts the
   clock from that moment. **Manual Override Active** (binary sensor,
   `device_class: problem`) covers the open-ended case: it turns on once a
   timeout-`0` override has been off `Auto` for more than 30 minutes, so
   that state is visible instead of silent. See *Manual Override timeout
   and alert* below.
3. **Autonomous schedule** — computed on-device, once per calendar day, from
   water temperature and today's sunrise/sunset:
   - **Filtration hours** = `Pool Return Temperature / 2`, clamped between
     `Min Filtration Hours` and `Max Filtration Hours` (both HA-editable,
     default 2h/16h), then `Filtration Hour Offset` (HA-editable, default 0,
     from -6h to +6h) is added. The offset is applied *after* the clamp, so
     it genuinely moves the day — a positive one pushes extra turnover (e.g.
     algae) beyond what `Max Filtration Hours` would otherwise allow, a
     negative one filters less than `Min Filtration Hours` — rather than
     being absorbed by those bounds. The day's total stays within 0–24h.
   - **Staged, not live**: `Min`/`Max Filtration Hours`, `Warmest Part of Day
     Offset`, and `Filtration Hour Offset` don't take effect the moment you
     change them — the schedule engine reads its own internal copy of each,
     which only updates when you press **Apply Filtration Config**. This
     guards against a fat-fingered slider drag silently reshaping today's
     plan. **Filtration Config Pending** turns on whenever one of the four
     numbers differs from what's actually applied, as a reminder to press
     Apply (or dial the number back to discard the edit). Boost Pulse
     Duration/Interval and High Boost Frequency are unaffected by this —
     they still apply instantly, since they're safe, easily-reversible live
     tweaks rather than something that reshapes the whole day's plan.
   - **Split into two blocks**: 1/3 of those hours starting at sunrise, the
     remaining 2/3 centered on `solar noon + Warmest Part of Day Offset`
     (HA-editable, default 2.5h — the real lag between solar noon and the
     day's actual warmest period is climate/location-dependent, hence
     tunable rather than fixed). If the two blocks would touch or overlap,
     they're merged into one continuous block instead, so you still get
     exactly the computed number of hours rather than double-counting the
     overlap.
   - **Boost pulse**: while a block is running, every `Boost Pulse Interval`
     (default 30 min) the pump spends the first `Boost Pulse Duration`
     (default 5 min) at an elevated speed, then drops back to `Low`. Most
     pulses run at `Medium` — the pump's power draw scales roughly with
     speed cubed, so `Medium` recovers most of the circulation benefit for a
     fraction of `High`'s energy cost — and every `High Boost Frequency`-th
     pulse (default 3, i.e. every third pulse) escalates to `High` instead,
     for a periodic stronger turnover/skim. Set `High Boost Frequency` to 1
     to make every pulse `High` (the old behavior). The boost phase is
     timed from the moment the *block itself* starts (not from whenever the
     schedule last regained control), which guarantees **every block always
     starts with a full `High` boost** — Block 1 at sunrise, Block 2 at its
     own start, or the merged block at sunrise if the two were joined —
     before settling into the Medium/High cadence for the rest of the
     block. This doesn't apply during freeze protection or manual override,
     and doesn't re-trigger if you release an override partway through an
     already-running block — the boost window stays anchored to the
     block's actual start time. Keep `Boost Pulse Duration` below
     `Boost Pulse Interval`, or the pump will stay at its boost speed for
     the whole block instead of pulsing.
   - The plan is computed **once per day and cached** — not continuously
     recalculated from the live temperature reading, which would make the
     block boundaries drift throughout the day. It's recomputed on a real
     day change, immediately when you press **Apply Filtration Config**
     (see above) to confirm an edit to one of the four schedule-shaping
     numbers, or on demand via the **Recompute Schedule Now** button, which
     re-derives the plan from the currently-*applied* tunables and the
     latest temperature reading without touching any pending, unapplied
     edits. A same-day reboot (Wi-Fi watchdog, OTA, power blip) resumes the
     already-computed plan rather than recomputing it from whatever the
     temperature happens to be at that moment.
   - **Pump Planned Speed** always reflects what this schedule alone would
     be doing right now, even while overridden or freeze-protected — compare
     it against **Pump Commanded Speed** (the real, applied value) to see
     when and why they diverge.
   - **Schedule Block 1/2 Start/End** show today's computed windows
     (`--:--` if not yet computed). If Block 2 Start equals Block 1 End, the
     blocks were merged that day — not a bug.
   - **Next Boost Start/End** show the next upcoming boost pulse (`Medium`
     or `High`, per the escalation cadence above; `--:--` if none remain
     today — the current block is over, or boost pulses are disabled via a
     zero `Boost Pulse Interval`/`Duration`).
     Recomputed every 30s tick, same as **Pump Planned Speed** — a look-ahead
     companion to it, not a stored forecast of every remaining pulse today.
   - **Next Speed Change** shows the single earliest upcoming transition —
     whichever comes first among today's remaining block starts/ends and the
     next boost pulse's own start/end (`--:--` if nothing more is scheduled
     today). If the pump is currently mid-pulse, this is the pulse's own end
     (the drop back to `Low`), not the *following* pulse's start — so it
     always answers "when does the pump's speed next change", not "when's
     the next boost". A one-entity answer to that question, instead of
     comparing **Schedule Block 1/2 Start/End** and **Next Boost Start/End**
     by hand. Like those, it reflects the autonomous plan alone and keeps
     advancing even under freeze protection or a manual override.
   - **Next Planned Speed** shows what speed that change is *to* — e.g.
     `High` for a block's opening boost, `Off` for a block ending, `Medium`
     or `High` for a mid-block boost pulse starting, `Low` for one ending
     (`--` alongside Next Speed Change's `--:--` when nothing more is
     scheduled today). Pairs with Next Speed Change so a dashboard can show
     "Next change: 14:30 → High" as one line.
   - **Last Recomputed At** shows exactly when the plan above was last
     (re)computed — the day-rollover recompute, an **Apply Filtration
     Config** press, or a **Recompute Schedule Now** press. Exists so a
     press is always confirmable even when it lands on a byte-for-byte
     identical plan (e.g. filtration hours already clamped at the same
     `Max Filtration Hours` ceiling) — that's a correct, expected no-op, not
     the button silently failing to do anything. `--` until a first
     recompute (`Never` before 1.11.0).
   - **Daily History** (diagnostic) lists, for each of the last 7 completed
     days, newest first, how long the pump actually ran and the pool's
     min/max temperature — e.g. `2026-11-13: 6.42 h 25.9/26.6 °C,
     2026-11-12: 6.70 h` — or `--` before the first midnight. The range is
     left out for a day the pump never ran long enough to measure the water
     (see Pool Water Min/Max Today below). The device closes each day into
     it at midnight, from the same tally as Filtration Hours Today, and
     keeps it across reboots (one flash write a day). A day the device was
     off, or had no clock, is missing rather than shown as zero. It exists
     for the device's own web page, which has no other way to answer "did
     it filter enough this week?".
   - **Daily Plan History** (diagnostic) is the other half of that answer:
     each of the same days' Planned Filtration Hours as it stood at the
     day's end (a recompute during the day replaces it), in the same format
     without the range — e.g. `2026-11-13: 6.50 h, 2026-11-12: 6.70 h`. A
     day closed before the firmware that added it, or with no plan computed,
     is left out. Its own sensor rather than more of Daily History, whose
     text is close to Home Assistant's 255-character limit. The pool card
     and the device's page mark each day's plan on its bar, and turn a day
     more than 15 minutes under its plan amber.
   - **Pool Water Min Today / Pool Water Max Today** are the lowest and
     highest Pool Return Temperature since midnight, counting only readings
     taken after 10 minutes of pumping: the sensor sits on the return pipe,
     so with the pump stopped it reads the pipe cooling or warming toward
     the equipment pad, not the pool. Unknown until the pump has run 10
     minutes today; kept across reboots; closed into Daily History at
     midnight. Both are `state_class: measurement`, so Home Assistant keeps
     their long-term statistics beyond Daily History's 7 days; the pool
     card's 30-day view reads each day's final values from the 23:00 hourly
     row, since HA's 00:00 hour still holds the previous day's value until
     the reset.
   - **Outdoor Min Today / Outdoor Max Today** are the same for Outdoor
     Temperature, from every reading (the probe is in the air: the pump
     changes nothing), a reading outside -40..60 °C left out as a bad one.
     Unknown until a first reading today, and without an Outdoor Probe;
     kept across reboots; `state_class: measurement` too. **Daily Outdoor
     History** (diagnostic) closes them at midnight, for the same 7 days as
     Daily History — `2026-11-13: -1.4/9.8 °C, 2026-11-12: 2.0/11.5 °C`, a
     day with no outdoor reading left out. The pool card's temperature
     graph draws them as a band behind the pool's bars (on 30 days and
     beyond from Outdoor Temperature's own daily statistics, exact for a
     probe in the air), and on 24 h Outdoor Temperature's line.
   - **Equipment Pad Min Today / Equipment Pad Max Today** and **Daily
     Equipment Pad History** (diagnostic) are the same for Equipment Pad
     Temperature (every reading, the same -40..60 °C check, the same 7 days
     and format), without an Equipment Pad Probe unknown and `--`. The pool
     card's temperature graph doesn't draw the pad; a line under its summary
     gives the pad's min – max over the range shown (beyond the 7 days from
     Equipment Pad Temperature's own daily statistics), the device's page
     included.
   - **Fill Water Today** is the litres the fill-line meter counted since
     midnight, kept across reboots (the meter's own total restarts at 0 on
     boot). **Fill Water Days** (diagnostic) lists the last 30 completed
     days, newest first, from the newest one's date — `2026-11-16: 0 19 0 -
     940 …`, `-` for a day the device was off, had no clock, or had Fill
     Meter off all day — and **Fill
     Water Months** this month's completed days, then the 11 months before —
     `2026-11: 23 30 950 …`. The device closes each day into them at
     midnight (one flash write a day); `--` before the first midnight. Like
     Daily History, they exist for the device's own page, which has no
     recorder: Home Assistant has the meter's own statistics. With Fill
     Meter off, Fill Water Today reads unknown, like the meter's flow and
     total; the days and months keep their history.
   - **Fill Water Import** (config, write-only, not on the device's page)
     fills that record from elsewhere — Home Assistant's history of the
     meter — since it only starts the day the firmware first closed one. It
     takes one line in either sensor's own format, newest first, `-` for
     unknown: `2026-11-17: 0 19 - 940 3` (days, at most 30) or
     `2026-11: 23 9538 2913` (months, at most 12), the date's length telling
     which. It writes only **closed** days and months, strictly before today
     and before this month: today stays Fill Water Today's, and this month's
     total becomes its closed days in the record (never a value from the
     line), so nothing is counted twice; `-` never erases a known value, and
     a day above 65534 L is capped there as the record does. Anything off (a
     bad date, a value that isn't whole litres, too many values, a date in
     the future, no clock) refuses the whole line. Its state is a code,
     never the line itself: what was imported (`imported:days:30`,
     `imported:months:12`), else why it was refused (`refused:format`,
     `refused:date`, `refused:value`, `refused:too_many`, `refused:future`,
     `refused:record_ahead` when the controller's record is dated after
     yesterday, `refused:no_clock`); the log says it in English. Before
     1.11.0 it was French (`importé : 30 jours`).
     A 30-day line is at most 191 characters, within a text entity's 255.
   - **History Import** (config, write-only, not on the device's page)
     fills the 7-day record and today's running values from another
     controller's, when a board is replaced (see [Moving to a new
     board](#moving-to-a-new-board)). It takes one line: a tag, then the
     other controller's own string —
     - `daily:` + Daily History: the record's days, hours and water
       min/max. Refused when the record already holds a newer day;
     - `plan:` + Daily Plan History, `outdoor:` + Daily Outdoor History,
       `pad:` + Daily Equipment Pad History: for days already in the record
       (import `daily:` first). Each is that series' whole truth: a day the
       line leaves out becomes unknown;
     - `today:2026-11-26 filtration=192 water=25.1/26.0 outdoor=-2.0/8.5
       fill=40` (Filtration Hours Today in minutes, the Min/Max Today pairs,
       Fill Water Today; optional `pad=`; `-` for unknown), only when the
       date is the controller's today.

     Hours read back to within a minute (the sensors print hundredths of an
     hour), temperatures exactly. Anything off refuses the whole line, which
     then changes nothing. Its state is a code: `imported:daily:7`,
     `imported:plan:7`, `imported:outdoor:7`, `imported:pad:7`,
     `imported:today`, else why it was refused (`refused:format`,
     `refused:tag`, `refused:date` — also a day not in the record —,
     `refused:value`, `refused:too_many`, `refused:future`,
     `refused:record_ahead`, `refused:not_today`, `refused:no_clock`); the
     log says it in English.
   - **Firmware Version** (diagnostic) is the commit of this repo the
     firmware was compiled from, as `git describe --tags --always --dirty`
     says it: `v1.3.0`, `v1.3.0-4-g1a2b3c4` (4 commits after that tag),
     with `-dirty` when the working tree had uncommitted changes. `make
     build` and `make ota` pass it in (`-s firmware_version`); compiled any
     other way it is `dev`. **ESPHome Version** is ESPHome's version and the
     build time. Whether a newer firmware exists is the Firmware update
     entity's to say (see [Updates](#updates)).
   - **Uptime** (diagnostic, seconds since the last restart) and **Chip
     Temperature** (diagnostic, the ESP32's die temperature, every 60 s)
     show under Firmware, on the controller's page and in the card's
     « Controller settings » (« Réglages contrôleur »), with the time of the
     last restart. Chip Temperature is the chip's own undocumented sensor:
     a few degrees off, and on some ESP32 revisions it reads nothing at all
     (the entity stays `unknown`; the UIs say « No reading » (« Aucune
     mesure »)).
4. **Hot-night keep-alive** — only reached when the autonomous schedule
   above says `Off` (i.e. outside both blocks) and only overnight, before
   today's sunrise or after today's sunset: if `Pool Return Temperature` is
   still above 28°C, run at `Low` instead of stopping, rather than leaving
   the pool sitting hot and stagnant until Block 1 picks up again at
   sunrise. Below Manual Override and Freeze Protection, so explicitly
   overriding to `Off` (or anything else) still wins over this. Always
   `Low` — never a boost pulse — since boost pulses are timed from a
   block's own start and this deliberately isn't a block; the point is a
   steady overnight trickle, not a scaled-down daytime block. Checked
   against the live temperature every 30s tick (unlike the once-daily
   cached filtration-hours plan above), so it starts and stops with the
   water actually crossing 28°C rather than holding a stale verdict from
   this morning's recompute. **Pump Planned Speed** does *not* reflect this
   tier — it stays `Off` outside the blocks even on a hot night, so
   comparing it against **Pump Commanded Speed** still shows the
   divergence, the same way it already does for freeze protection and
   manual override.

A new speed is only pushed to the relays when it actually differs from the
last one commanded, so they aren't re-triggered every 30 seconds for no
reason.

## Why it doesn't depend on Home Assistant

- `api: reboot_timeout: 0s` — ESPHome's default behavior reboots the device
  if no API client (i.e. HA) connects for a while. That's disabled here on
  purpose, since this device has to keep running its schedule and freeze
  protection with or without HA.
- The schedule tunables and the autonomous schedule's cached daily plan are
  set to `restore_value: true`, so they survive a power cycle without HA
  needing to re-push anything, and without silently recomputing the day's
  plan from a different temperature mid-day.
- **Manual Override is the deliberate exception** — it always comes back as
  `Auto` after a reboot (Wi-Fi watchdog, OTA, power blip), rather than
  restoring whatever speed/Off it was last set to. This guarantees freeze
  protection and the autonomous schedule regain control on their own after
  an unattended power event, instead of the pump silently staying wherever a
  stale manual override left it until someone happens to check the
  dashboard.
  - **Its expiry is on-device too.** Manual Override Timeout is a number
    persisted on the controller and the deadline is checked against the
    device's own `millis()` clock on the 30-second interval — not an HA
    timer and automation writing `Auto` back. An HA-side timer was the first
    cut, and it guarded the pump exactly as long as HA and the Wi-Fi link
    were up: the one moment it had to act was the one moment it could be
    missing. With the clock here, HA only ever chooses the duration.
  - **This alone isn't sufficient**, because of a second interaction: the
    **Pump** fan entity (the friendlier proxy for Manual Override) has no
    restore state of its own, so it always boots into a default "off"
    state — and its `on_state` handler unconditionally syncs whatever the
    fan is showing into Manual Override, including that one-time boot-time
    "off". Left alone, that would immediately clobber Manual Override's
    `Auto` boot default a fraction of a second after it's set, before
    anyone ever sees it. `esphome: on_boot:` sets a `boot_guard_active`
    global at startup that suppresses this one specific sync for a few
    seconds, just long enough for every entity's own initial/restored
    state to settle — real user interactions with the fan afterwards sync
    normally, same as before.
  - Once the guard clears, `on_boot:` also triggers an immediate speed
    evaluation instead of waiting for the next 30-second interval tick.
    Relays always restore to off on boot, so without this, a reboot could
    leave the pump idle for up to 30 seconds even when the restored
    schedule or freeze protection call for it to be running right now.

- **The fill alarm is on-device too.** Fill Running Too Long and its
  acknowledgement are decided on the controller, from its own `millis()`
  clock, so its page shows the alarm with Home Assistant down. Home
  Assistant only turns it into notifications (a blueprint, see
  [Fill meter](#fill-meter)).

- **A local web UI on the device itself.** `web_server:` serves
  `http://pool-controller.local/` straight from the ESP32 — every control
  and reading from the HA entities card, so the pump can still be checked
  and driven while HA or the link to it is down. See
  [Local web UI](#local-web-ui).

## Home Assistant configuration

1. **Settings → Devices & Services → Add Integration → ESPHome.** It should
   auto-discover `pool-controller.local` via mDNS. If it doesn't show up,
   add it manually — get the current IP with `make ip` from this repo.
2. No **encryption key** to type: the controller has none until Home
   Assistant pairs, then HA generates one and sets it on the controller
   itself (Setup State drops `api_key`). A controller given a key another
   way (API Key, Generate API Key) asks HA for it like any ESPHome device.
3. Once paired, these entities show up:
   - **Sensors**: Pool Return Temperature, Pool Water Min/Max Today,
     Equipment Pad Temperature, Equipment Pad Min/Max Today, Outdoor
     Temperature, Outdoor Min/Max Today,
     Planned Filtration Hours
   - **Text sensors**: Pump Commanded Speed (what's actually applied), Pump
     Planned Speed (what the autonomous schedule alone says right now),
     Schedule Block 1/2 Start/End (today's computed windows), Next Boost
     Start/End (when the next boost pulse is coming), Next Speed Change and
     Next Planned Speed (the single next upcoming transition, whichever
     kind, and what it changes to), Last Recomputed At (proof a recompute —
     automatic or button-triggered — actually ran), Manual Override Ends
     At (the device's own deadline for the current override, full
     date+time; `--` in Auto or with the timeout at `0`)
   - **Numbers**: Min/Max Filtration Hours, Warmest Part of Day Offset,
     Filtration Hour Offset — these four are *staged*: editing one just
     updates the number itself; it doesn't reshape today's plan until
     **Apply Filtration Config** is pressed (see below). Boost Pulse
     Duration, Boost Pulse Interval, High Boost Frequency — these three
     still apply instantly, unaffected by the staging above. Manual
     Override Timeout — minutes before a Manual Override returns to `Auto`
     on its own, `0` for never; applies instantly, and editing it during an
     override restarts that override's clock from now.
   - **Select**: Manual Override
   - **Button**: Apply Filtration Config — copies the four staged numbers
     above into the schedule engine's active values and forces an immediate
     recompute; the only way those four numbers take effect. Recompute
     Schedule Now — forces an immediate re-run of the daily schedule calc
     using the current temperature reading and the currently-*applied*
     tunables (not any pending, unapplied number edits), instead of waiting
     for midnight. Update Temperature Sensors Now — forces an immediate read
     of all three DS18B20 sensors instead of waiting for their own poll
     interval; useful right before Recompute Schedule Now, so that button's
     plan is based on a fresh reading
   - **Fan**: Pump — a friendlier proxy for Manual Override (on/off +
     Low/Medium/High). Has no way to represent "Auto"; use the Manual
     Override select for that.
   - **Binary sensors**: Status — device online/connectivity, so you can
     tell "pump didn't run because the controller was offline" apart from
     "pump didn't run because the schedule said Off." Filtration Config
     Pending — on whenever a staged number above differs from what's
     actually applied, i.e. there's an edit waiting on Apply Filtration
     Config. Schedule Not Computed — on if the daily plan still hasn't been
     computed a few minutes after boot, meaning the temperature reading or
     sunrise/sunset lookup keeps failing and the pump could otherwise sit
     off indefinitely with no other warning; on at once while there's no
     position or timezone. Schedule Waiting For (a text sensor) says why.
     Manual Override Active — on
     when an open-ended Manual Override (timeout `0`) has been on something
     other than `Auto` for over 30 minutes (see below); a timed override
     never raises it, since the controller ends that one itself.
   - **Fill meter** (see [Fill meter](#fill-meter)): Fill Meter, Fill Alarm
     After and Detect Fill Meter under Configuration; Fill Meter Status and
     Fill Meter Last Pulse under Diagnostic; Fill Running, Fill Running Too
     Long (`problem`), Fill Alarm Acknowledged and Acknowledge Fill Alarm.
     Phone reminders while it alarms: the blueprint in
     [home-assistant/blueprints/](home-assistant/dashboard/README.md#fill-alarm-notifications).
   - **Controller settings** (see [Controller settings](#controller-settings)):
     Setup State, Detected Probes, Schedule Waiting For; Page Password, OTA
     Password, API Key (write-only), Latitude, Longitude, Timezone, Timezone
     Name; Pool/Pad/Outdoor Probe, Pool/Pad/Outdoor Probe Offset; Generate API Key, Forget API Key, Rescan
     Probes, Factory Reset.
4. Once paired, **Firmware** is Home Assistant's update entity for the
   controller (Settings › Updates): it shows the installed and latest
   release, and installs one through the controller's gate (see
   [Updates](#updates)). HA's ESPHome integration can also push a build of
   your own (it holds the API key, which authenticates OTA too) — an
   alternative to running `make ota` from this repo.

### Suggested dashboard cards

A whole dashboard, with the pool card, is in
[home-assistant/dashboard/](home-assistant/dashboard/README.md), in
English, French and Spanish: paste `dashboard.<language>.yaml` and the
same language's `scripts.<language>.yaml` (`en`, `fr` or `es`). They are
generated from one template each (`make ha-files`), so the languages only
differ in their texts; the entity ids, the scripts' ids and their values
are the same in all three. Its fill water component hides itself while
Fill Meter is off, and its alerts component shows a fill running too long,
with « Acknowledge » (« Acquitter »). The cards below are simpler
single-card alternatives.

**Schedule & status** — a single `entities` card (built-in, no HACS
dependency):

```yaml
type: entities
title: Pool Pump Schedule
entities:
  - entity: fan.pool_controller_pump
  - entity: select.pool_controller_manual_override
  - type: section
    label: Autonomous Schedule
  - entity: number.pool_controller_min_filtration_hours
  - entity: number.pool_controller_max_filtration_hours
  - entity: number.pool_controller_warmest_part_of_day_offset
  - entity: number.pool_controller_filtration_hour_offset
  - entity: binary_sensor.pool_controller_filtration_config_pending
    name: Config Pending
  - entity: button.pool_controller_apply_filtration_config
    name: Apply Config
  - entity: number.pool_controller_boost_pulse_duration
  - entity: number.pool_controller_boost_pulse_interval
  - entity: number.pool_controller_high_boost_frequency
  - entity: button.pool_controller_recompute_schedule_now
    name: Recompute Now
  - entity: button.pool_controller_update_temperature_sensors_now
    name: Update Temperatures Now
  - entity: sensor.pool_controller_planned_filtration_hours
  - entity: sensor.pool_controller_schedule_block_1_start
    name: Block 1 Start
  - entity: sensor.pool_controller_schedule_block_1_end
    name: Block 1 End
  - entity: sensor.pool_controller_schedule_block_2_start
    name: Block 2 Start
  - entity: sensor.pool_controller_schedule_block_2_end
    name: Block 2 End
  - entity: sensor.pool_controller_next_boost_start
    name: Next Boost Start
  - entity: sensor.pool_controller_next_boost_end
    name: Next Boost End
  - entity: sensor.pool_controller_next_speed_change
    name: Next Speed Change
  - entity: sensor.pool_controller_next_planned_speed
    name: Next Planned Speed
  - entity: sensor.pool_controller_last_recomputed_at
    name: Last Recomputed At
  - type: section
    label: Status
  - entity: sensor.pool_controller_pool_return_temperature
  - entity: sensor.pool_controller_equipment_pad_temperature
  - entity: sensor.pool_controller_outdoor_temperature
  - entity: sensor.pool_controller_pump_commanded_speed
    name: Commanded Speed
  - entity: sensor.pool_controller_pump_planned_speed
    name: Planned Speed
  - entity: binary_sensor.pool_controller_status
    name: Online
  - entity: binary_sensor.pool_controller_schedule_not_computed
    name: Schedule Not Computed
```

**Plan vs. actual, as a graph** — requires the
[ApexCharts Card](https://github.com/RomRider/apexcharts-card) (install via
HACS). Overlays what the schedule planned against what was actually
commanded, both as real recorded history:

```yaml
type: custom:apexcharts-card
grid_options:
  columns: full
  rows: auto
header:
  title: Pool Pump — Plan vs Actual
  show: true
graph_span: 24h
now:
  show: true
  label: Now
  color: "#ff5252"
apex_config:
  stroke:
    curve: stepline
  chart:
    height: 200
yaxis:
  - min: 0
    max: 3
    decimals: 0
    apex_config:
      labels:
        formatter: |
          EVAL:(val) => ["Off", "Low", "Medium", "High"][Math.round(val)] || ""
series:
  - entity: sensor.pool_controller_pump_planned_speed
    name: Planned
    curve: stepline
    transform: 'return {"Off":0,"Low":1,"Medium":2,"High":3}[x] ?? 0;'
  - entity: sensor.pool_controller_pump_commanded_speed
    name: Actual
    curve: stepline
    transform: 'return {"Off":0,"Low":1,"Medium":2,"High":3}[x] ?? 0;'
```

`grid_options: {columns: full, rows: auto}` is for a `sections`-type
dashboard view: put this card alone in a section with `column_span: 4` (or
your view's full `max_columns`) so it gets its own full-width row instead of
being squeezed into a shared one — `rows: auto` then sizes the section to
the chart's real rendered height instead of an under/over-estimated fixed
row count. `apex_config.chart.height: 200` keeps the plot itself compact;
drop it (or raise it) for a taller chart.

`graph_span: 24h` with no `span:` override is a **rolling window ending at
"now"**, not a midnight-anchored one — deliberately, after trying the
midnight-anchored version (`span: {start: day}`) first. That version's fixed
day-long window reaches hours into the future once the current time is past
midnight, and since Home Assistant has no recorded history for the future,
apexcharts-card fills that unplottable stretch with a flat line pinned to
`Off` rather than leaving it blank — visually implying "the plan says off
for the rest of the day" when it doesn't. The rolling window never asks for
data past "now", so that artifact can't happen; the tradeoff is the chart
no longer always starts exactly at midnight.

This still only ever plots what's already happened (real recorded history)
— even with the rolling window, there's no way to show the not-yet-started
remainder of today's plan as a shape. Extending it to draw the rest of
today from the Block 1/2 Start/End sensors is possible with ApexCharts'
`data_generator`, but mixing a synthetic future series with a real history
series in the same chart has a known rendering glitch in that card, so it's
left as an optional exercise rather than shipped here. For the two things
that glitch would otherwise be working around — "when's the next boost
pulse" and "when does it shut off later today" — use the **Next Boost
Start/End** and **Schedule Block 1/2 End** text sensors instead, either as
a heading badge on the chart's section or in the entities card above.
Firmware-computed, so no client-side schedule math to keep in sync with
`evaluate_speed`, and no chart-glitch risk.

Add either card via Edit Dashboard → Add Card → Manual (or any card's "Edit
in YAML"). The entity IDs above are HA's usual naming convention for this
device (both ESPHome `sensor:` and `text_sensor:` entities surface under the
`sensor.` domain in HA — there's no separate `text_sensor.` domain), not a
confirmed live read — if a row shows "Entity not available," check Developer
Tools → States (filter `pool_controller`) and fix that line, or delete and
re-add it through the visual entity picker instead.

## Local web UI

The controller serves its own page at `http://pool-controller.local/` (or
the device's IP), via ESPHome's
[`web_server`](https://esphome.io/components/web_server.html) component —
no Home Assistant involved. Once a Page Password is set, the page opens on
its own **login screen**, which asks for that password only (no user name).
Until one is set, the page opens without a login (setup mode, see
[Controller settings](#controller-settings)). The page, its login screen and
its wizard speak English, French or Spanish: the browser's language, or the
EN | FR | ES switch at the top right, which the browser remembers. Nothing
is fetched to translate: the texts are in the firmware.

How the login works ([components/page_login](components/page_login),
[docs/plans/page-login.md](docs/plans/page-login.md)):

- **The password never crosses the network.** The controller hands out a
  single-use nonce. The page answers with HMAC-SHA256 of that nonce, keyed
  with the password, and the controller checks it. Then it sets a session
  cookie (`pool_session`, HttpOnly).
- **Sessions:**
  - one per browser, four at most (a fifth login replaces the one idle
    longest);
  - each ends after **6 h without use**. The live stream alone doesn't
    count, so a tab left open gets the login screen after 6 h, while a tab
    in use stays logged in;
  - they survive a reboot or a firmware update, so nobody is logged out by
    Auto Update.
- **Logging out:** « Log out » (« Se déconnecter ») (« Controller settings » (« Réglages contrôleur ») › « Access » (« Accès »)) ends
  this browser's session. Logout All Devices, a new Page Password or
  Factory Reset end them all.
- **Brute force:** after 5 wrong passwords in a row, the controller refuses
  logins for 30 s, then twice as long after each further failure, up to
  15 min. The login screen shows the countdown. The lock is for the whole
  device, not per client.
- **After a firmware update** the open page reloads itself, so it runs the
  new firmware's page.

The page is our own, not ESPHome's stock one: it has the look of the Home
Assistant dashboard and runs HA's pool card unchanged (see the README, "The
device's page"). While Setup State isn't `configured`, the setup wizard
takes its place (see [First setup](#first-setup)). Three tabs, the pool
card's own:

| Tab | What's in it |
|---|---|
| **Control** (« Contrôle », `#controle`) | The pool card's panel (pump state, today's plan timeline, the pool's temperature over the last 7 days, Auto/Manual (« Auto » / « Manuel »), forced speed and duration, and the long-fill alarm's banner with « Acknowledge » (« Acquitter »)), and « Filling » (« Remplissage »): the fill water from the device's own record (Fill Water Today, Days, Months): today, this month, the flow, litres by day over 30 days or by month over 12 (the pool card's water variant). With Fill Meter off, no « Filling » (« Remplissage »): Filtration takes the width |
| **Settings** (« Réglages », `#reglages`) | Today's plan in detail, the device's sensors, « Filtration and freeze protection » (« Filtration et hors gel »): the filtration settings with their Apply gate, boost pulses and freeze-protection threshold (the pool card's settings variant, as in Home Assistant), the last 7 days (Daily History) |
| **Controller settings** (« Réglages contrôleur », `#reglages-controleur`) | Wi-Fi: the connection and its statistics, joining another network (see "Wi-Fi and the fallback hotspot" below). Position, « Probes » (« Sondes »), « Water meter » (« Compteur d'eau ») (Fill Meter « Yes » (« Oui ») | « No » (« Non »); while on, the pulse test « Test » (« Tester ») with Fill Meter Status, the last pulse, « Alarm after » (« Alarme après ») in minutes, 0 = never; see [Fill meter](#fill-meter)). « Screen » (« Écran »), only on a controller with the touch panel (the ESP32-S3 build, [docs/plans/s3-panel.md](docs/plans/s3-panel.md)): Panel Language shown as each language's name (English, Français, Español), « Screen theme » (« Thème de l'écran », Panel Theme: « Dark » | « Light » (« Sombre » | « Clair »)), « Screen off after » (« Mise en veille après », Panel Sleep After, 15 s to 10 min) and « Touches ignored while asleep » (« Touchers ignorés en veille », Panel Ignored Touches: a count that keeps rising points to condensation). Finishing the setup wizard sets Panel Language to the page's language. Firmware: the version it runs, ESPHome's, its updates (« Check » (« Vérifier »), « Install » (« Installer »), Auto Update, the check interval, Update Status, « Cancel the request » (« Annuler la demande »); see [Updates](#updates)), then « Running for » (« En marche depuis ») with the last restart, and the « Microcontroller temperature » (« Température du microcontrôleur »). « Access » (« Accès ») (page and OTA passwords), Home Assistant, « Reset » (« Réinitialiser ») (see [Controller settings](#controller-settings)). Its live log (« Log » (« Journal »)). |

The tabs' old addresses still land: `#avance` on Settings (Réglages), `#controleur` and
`#wifi` on Controller settings (Réglages contrôleur), `#remplissage` on Control (Contrôle) at its Filling (Remplissage).

The `sorting_groups:` under `web_server:` (Pump, Today's Plan, Filtration
Settings, Sensors, Wi-Fi) and each entity's `web_server: {sorting_group_id,
sorting_weight}` still travel with every entity; they lay out ESPHome's
stock page if you go back to it, and `make mock-ui-check` prints them.

What to know:

- **Same entities, same rules.** The page drives exactly the entities HA
  does. A Manual Override picked here goes through the select like any
  other, so freeze protection still wins, the override timeout still ends
  it, and the relays still go through `apply_speed`'s break-before-make
  sequencing. The four schedule-shaping numbers are still staged until
  Apply Filtration Config. The relays themselves are `internal: true` and
  never appear on the page.
- **Live values only, no history.** The device has no recorder, so the
  plan-vs-actual graph stays an HA thing; the page shows the current state
  and updates it live.
- **Works offline.** The page is built into the firmware (`make webui`,
  about 35 KB) and fetches nothing from the internet, so it works on the
  fallback hotspot too.
- **LAN only.** The login keeps the password off the wire, but the page is
  plain HTTP, so the session cookie travels in clear like any HTTP session.
  The password does cross the wire once, when it's set. Fine on a trusted
  home network; not something to expose to the internet. There's no
  firmware file upload from the page: it installs the published releases
  (see [Updates](#updates)); a build of your own goes through `make ota` /
  HA's ESPHome integration.
- It also exposes ESPHome's REST API and `/events` stream on the same port,
  behind the same login, if you ever want to script against the device
  without HA. `curl --digest` no longer works: log in the way the page
  does, then pass the cookie. Every POST needs a body, even an empty one
  (`-d ''`): the controller refuses a POST without `Content-Length` (411).

  ```sh
  host=pool-controller.local; read -rs pw
  nonce=$(curl -s http://$host/login/challenge | sed -E 's/.*"nonce": *"([0-9a-f]+)".*/\1/')
  proof=$(printf %s "$nonce" | openssl dgst -sha256 -hmac "$pw" | sed 's/.*= //')
  curl -s -c jar -d "nonce=$nonce&proof=$proof" http://$host/login   # 204: logged in
  curl -s -b jar http://$host/sensor/Pool%20Return%20Temperature
  curl -s -b jar -d '' http://$host/button/Check%20for%20Update/press
  curl -s -b jar -d '' http://$host/logout
  ```

### Wi-Fi and the fallback hotspot

From [wifi-setup.yaml](wifi-setup.yaml), a package of the firmware:

- **Hotspot.** With no network saved (a new install, after a Factory
  Reset) at once, and otherwise after 1 minute without a Wi-Fi connection
  (router down, changed password), the device opens an **open** network
  named `pool-controller` and keeps trying its own network meanwhile. Its
  page answers at http://192.168.4.1, behind the same login screen. Anyone in
  range can join the hotspot itself; the page, the API and OTA each still
  need their own password or key once set up (a controller still in setup
  mode is open to them). A WPA2 password for the hotspot would be one line
  in the package, at the cost of compiling it in.
- **Improv serial.** The install page sends the network over USB right
  after flashing; it is tried, then saved like one joined from the page.
- **Joining a network from the page** (Wi-Fi tab): the device tries the new
  network for 30 s and saves it only if it connects, otherwise it stays on
  the current one. The firmware compiles in no network: the one saved
  this way, or by Improv serial over USB, is the controller's network. The
  password is never sent back to a page or to HA.
- **Clock without internet.** On the hotspot alone there's no SNTP, so no
  daily plan (freeze protection still runs). The page sets the device's
  clock to the browser's time when it has none, and says so; `Clock
  Source` tells which it is (`SNTP`, `Browser` or `None`).
- **Reboot watchdog.** ESPHome turns `wifi: reboot_timeout` off once a
  hotspot is configured, so the package brings its own: reboot after
  15 min without Wi-Fi, unless someone is connected to the hotspot.
- Diagnostic entities, in HA too: WiFi Mode, Signal, SSID, BSSID, IP and
  MAC Address, Networks Nearby, Disconnects, Hotspot Clients, Clock Source.

## Local touch panel

The ESP32-S3 build (`pool-controller-s3.yaml`, in progress:
[docs/plans/s3-panel.md](docs/plans/s3-panel.md)) has a 3.5″ touchscreen
on the box, so the pump can be read and driven there without a phone. It
writes the same entities the page and Home Assistant write, so freeze
protection, the override's timeout and the relays' sequencing apply as
they do from anywhere else. Its texts follow **Panel Language** (English,
French or Spanish), and its colours **Panel Theme** (dark or light).

**The home screen:**
- The status bar: the time, then a badge when freeze protection is
  forcing Low (« Freeze protection », « Hors-gel »), when a fill has run
  too long (« Fill running too long », « Remplissage trop long ») and when
  the controller has no Wi-Fi (« No Wi-Fi », « Pas de Wi-Fi »). Tap it for
  **Status**.
- The mode card: in Auto, the speed now and the plan's next change
  (« Medium until 16:00 », « Moyenne jusqu'à 16:00 »); in manual, the speed
  and the time left (« High · 1 h 12 min left · Auto at 15:32 »), or « no
  time limit ».
- Five tiles: Water, Equipment pad, Outdoor, Fill today, Fill this month
  (this month's closed days plus today, as Fill Water Months counts them).
  The fill tiles are hidden while Fill Meter is off. A probe with no
  reading shows « — ».

**Change** (« Changer ») opens the pump-mode sheet, on the current mode and
the current Manual Override Timeout:
1. Pick Auto, Off, Low, Medium or High (« Auto », « Arrêt », « Basse »,
   « Moyenne », « Haute »).
2. For a speed or Off, pick how long, « For » (« Pendant »): 30 min, 1 h,
   2 h or Never (« Jamais »). The hint under it says what happens: back to
   Auto at what time, or with Never, that a restart returns to Auto (and,
   for Off, that freeze protection still starts the pump).
3. **Apply** (« Appliquer ») writes Manual Override Timeout, then Manual
   Override (Auto writes Manual Override only), and logs both under the
   `panel` tag. **Cancel** (« Annuler ») writes nothing.

**Status** (« État »): the Wi-Fi network and signal, the IP address with a
QR code of the controller's page (scan it to open the page on a phone), the
firmware version, how long it has been running, Update Status and Setup
State. **Back** (« Retour ») returns home.

**Sleep and the Auto button.**
- After **Panel Sleep After** (default 60 s, 15–600 s) with no touch, the
  backlight goes off and the panel pauses. A sheet left open is discarded:
  nothing is written.
- A touch on a sleeping screen only wakes it: it never presses what is under
  the finger. Each one counts in **Panel Ignored Touches**; five within
  10 minutes log a warning, since condensation on the glass shows as
  touches nobody made.
- The **Auto button** beside the screen sets Auto at any time, whatever the
  screen does (asleep, fogged, unplugged): it is wired to the board, not to
  the touch controller. It also wakes the screen and discards an open
  sheet.

**Its entities** (the S3 build only):

| Entity | Type | What |
|---|---|---|
| Panel Language | select (config) | `en`, `fr` or `es`; a change relabels the panel at once. The setup wizard sets it to the page's language; after that it is set on its own, in « Controller settings › Screen » (« Réglages contrôleur › Écran »): the page's own language switch doesn't change it |
| Panel Theme | select (config) | `dark` (the default) or `light`; a change recolours the panel at once. Set it from Home Assistant, or in « Controller settings › Screen » (« Réglages contrôleur › Écran »), shown as « Dark » / « Light » (« Sombre » / « Clair ») |
| Panel Sleep After | number (config) | Seconds with no touch before the screen sleeps, 15–600, default 60 |
| Panel Ignored Touches | sensor (diagnostic) | Touches that only woke the screen, since boot |

**Wiring the screen** (a 3.5″ SPI display, ST7796U with an FT6336U touch
controller, Elecrow DLS30035B1 or its clones; 14-pin header, numbered from
VCC):

| Display pin | ESP32-S3 | Note |
|---|---|---|
| 1 VCC | 5Vin | The module runs on 5 V and converts its own levels |
| 2 GND | GND | |
| 3 LCD_CS | GPIO10 | |
| 4 LCD_RST | GPIO8 | |
| 5 LCD_RS (DC) | GPIO9 | |
| 6 SDI (MOSI) | GPIO11 | |
| 7 SCK | GPIO12 | SPI at 80 MHz |
| 8 LED | GPIO14 | Backlight, PWM |
| 9 SDO (MISO) | — | Unconnected: nothing is read back |
| 10 CTP_SCL | GPIO2 | |
| 11 CTP_RST | GPIO18 | |
| 12 CTP_SDA | GPIO1 | |
| 13 CTP_INT | GPIO21 | |
| 14 SD_CS | 3V3 | Keeps the micro-SD slot (unused) off the bus |

- **Power:** on the DevKitC-style S3 boards, a diode separates the USB's
  5 V from the 5Vin pin. Powered by the 5 V supply on 5Vin, the board and
  the screen both run. On USB alone (a bench), 5Vin stays dead and the
  screen dark, unless the board's IN-OUT pads are bridged; with that bridge,
  never connect the 5 V supply and USB at the same time.
- **Orientation:** landscape, with the header on the left seen from the
  front. The boot log's `FT6336U touch driver failed to start` is harmless:
  the driver asks the chip too early after its reset, and touch works.
- **If touch doesn't answer:** `tools/spike/s3-touch.yaml` scans the touch
  bus and counts the INT pulses. Pulses when you touch but nothing on the
  bus means an SDA or SCL wire is bad, not the controller.

## Changing the freeze-protection threshold

**Freeze Protection Temperature** (number, default 3 °C, kept across
reboots) is the cutoff: set it from Home Assistant (the pool card's
« Settings » (« Réglages ») › « Filtration and freeze protection » (« Filtration et hors gel »), or the settings component of
[home-assistant/dashboard](home-assistant/dashboard/README.md)), from the
device's own page (« Settings » (« Réglages ») › « Filtration and freeze protection » (« Filtration et hors gel ») › « Freeze protection » (« Hors gel »)), or as any HA number. It
applies on the spot, no Apply needed: it only moves a comparison the
controller makes on every tick. The pool card draws it on its temperature
graph, in red.

Mind what it is compared with. `Pool Return Temperature` is on the return
pipe: with the pump running it reads the pool; stopped, it drifts toward
the equipment pad's air. In winter the pad is the warmer of the two
(14.5 °C in the pipe for a 13.1 °C pool on a November night), so with the
pump off the protection reacts to the pipe, which cools after the pool.
There is no hysteresis either: a reading hovering on the threshold can
switch Low on and off at each new reading (every 5 minutes, median
filtered).

## Changing the hot-night keep-alive threshold

Unlike the freeze-protection threshold above, the 28°C cutoff for the
hot-night keep-alive tier (see Control logic) is a literal constant in the
schedule lambda (the `interval:` block near the bottom of
`pool-controller.yaml`), not a substitution — edit it directly there if
your climate calls for a different value.

## Manual Override timeout and alert

A Manual Override has one clock, the `millis()` stamp taken when the select
leaves `Auto`, and two consumers of it:

- **Manual Override Timeout** (number, default 60 min, `0` = never) — the
  *correction*. The 30-second `interval:` block at the bottom of
  `pool-controller.yaml` compares the stamp against the timeout and, once
  past it, writes `Auto` back into the select exactly as a hand would, so
  the fan display, the alert clock and Home Assistant all follow through the
  normal path. The expiry lands within 30 s of the deadline. It is not
  inside `evaluate_speed` on purpose: writing the select fires its
  `on_value`, which runs `evaluate_speed` itself, and a script can't be
  re-entered from its own lambda.
- **Manual Override Active** (binary sensor) — the *alert*, for the
  open-ended case only. It turns on once a timeout-`0` override has been up
  for 30 minutes; a timed override never raises it, since the device is
  about to end it anyway and a reminder half-way through a chosen 1 h or
  2 h run would be noise. The 30-minute delay is a literal constant in that
  binary sensor's lambda, same as the two thresholds above: short enough to
  catch an override left behind the same evening, long enough not to nag
  during deliberate hands-on work — running the pump up to `High` to vacuum
  or backwash and then putting it back to `Auto`.

The clock *restamps* whenever a different non-`Auto` speed is picked and
whenever the timeout itself is edited, so what's measured is time since the
last deliberate interaction rather than since the override chain first
started: "two more hours" set mid-override means two hours from that
moment. Because it's `millis()` and not a wall clock, it survives a dead
SNTP server, and it resets on reboot — which is correct, since a reboot puts
Manual Override back to `Auto` anyway.

The timeout number is persisted (`restore_value: true`), so whatever
duration was last chosen — from a dashboard picker or by hand — is the one
that applies to the next override, whichever entity set it.

**Manual Override Ends At** (text sensor) publishes that deadline as a
local date+time for dashboards — a "back to Auto at 18:30" line, or the
extent of the override on a day timeline — computed on the device from the
same stamp, so it can never disagree with when the expiry actually fires.
It reads `--` in `Auto`, with the timeout at `0`, or before SNTP has synced.

## Fill meter

The water meter on the fill line is optional: [fill-meter.yaml](fill-meter.yaml)
turns it on or off, tests it, and watches for a fill that runs too long.
Its logic is in [fill_meter.h](fill_meter.h), tested on the host
(`make firmware-test`).

**Fill Meter** (switch, Configuration; on by default, so a controller that
was counting keeps counting after the update). Off:
- the meter's pulses are ignored: Piscine - Débit remplissage, Piscine -
  Volume total remplissage and Fill Water Today read unknown, and the litres
  the meter counts meanwhile are never added later;
- a day the meter was off all day closes as `-` in Fill Water Days (not
  0 L), and adds nothing to its month; the history stays;
- no fill, no alarm, no pulse test, and a firmware install never waits for a
  fill;
- the entities stay (ESPHome can't remove them at run time): the pool card
  and the controller's page hide « Filling » (« Remplissage ») instead.

On the controller's page it is in « Controller settings » (« Réglages contrôleur ») › « Water meter » (« Compteur d'eau »); in
Home Assistant under the device's Configuration (not in the pool card).

**Detecting the meter.** It is a dry contact with a pull-up, so it has no
address, and it reads the same unplugged or idle: only a pulse proves it is
wired. **Detect Fill Meter** starts a pulse test: open the fill tap, and
**Fill Meter Status** goes from `listening` to `detected` once 3 L are
counted within 5 min, or `not_detected` when the 5 min pass (check the
wiring). Any fill that reaches 3 L within its first 5 min proves the meter
too, so a meter that was already counting needs no test. Its words: `off`,
`untested`, `listening`, `detected`, `not_detected`; `detected` is kept
across reboots, and a failed test clears it. **Fill Meter Last Pulse** is
when it last counted a litre (`--` never), to spot a meter that went quiet.

**A fill** (**Fill Running**) starts with the first litre after 5 min
without one, and ends 5 min after its last litre: pulse_meter's `timeout`,
so it agrees with the flow reading 0. A leak slower than 1 L in 5 min never
counts as a fill. The clock is `millis()`: no need for the time of day, and
a reboot starts with no fill.

**The alarm.** **Fill Running Too Long** (`device_class: problem`) turns on
once a fill has run **Fill Alarm After** minutes (60 by default, `0` =
never), checked every 30 s, and off when the fill ends (or the meter is
turned off, or Fill Alarm After is raised past it). **Acknowledge Fill
Alarm** sets **Fill Alarm Acknowledged** until the fill ends: the alarm
itself stays on while the fill runs, but Home Assistant's reminders stop.
The next fill that runs too long alarms again.

Home Assistant notifies from these through the blueprint, in English
([pool_fill_too_long.en.yaml](home-assistant/blueprints/pool_fill_too_long.en.yaml)),
French ([pool_fill_too_long.yaml](home-assistant/blueprints/pool_fill_too_long.yaml))
or Spanish ([pool_fill_too_long.es.yaml](home-assistant/blueprints/pool_fill_too_long.es.yaml)):
a reminder every 15 min while the alarm is on and not acknowledged, each
replacing the last, with « Acknowledge » (« Acquitter ») on the phone
notification; cleared once acknowledged or once the fill ends, then an
optional all-clear. Import it and its inputs: [the dashboard's README](home-assistant/dashboard/README.md#fill-alarm-notifications).

The three thresholds (the 5-min gap, 3 L and 5 min for the test) are
constants at the top of [fill_meter.h](fill_meter.h).
