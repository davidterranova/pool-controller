"""log_history: the controller's last 24 h of logs, kept in flash, for the page that opens late.

The web page's log (Réglages contrôleur › Journal) fills from the event stream
as it arrives, so a page opened now knows nothing of what happened before. On
the S3 build this component keeps what the logger printed (at the logger's
level) in a dedicated flash partition, `loghist` (partitions-s3.csv: 3.5 MB),
and answers

  GET /log/history[?after=N]

with it as JSON lines, oldest first, streamed in chunks (the history is never
copied whole into RAM):

  {"seq":N,"boot":B,"up":<ms>,"utc":<s or null>,"lvl":<0-7>,"line":"..."}

- seq: increasing by 1 in the order the lines were kept, across restarts (it
  is recovered from the flash); `after=N` returns only the lines with a higher
  seq, which a page that reconnected uses to fetch what it missed. An N above
  the newest line's is not one this history issued (the flash was erased): the
  answer is then the whole history.
- boot: a counter of the starts of the controller that kept a line, across
  restarts: the page draws a divider where it changes.
- up: the controller's uptime in ms during that boot (a uint32 that wraps
  after 49 days, like millis()). The live log's `log` event carries the same
  number as its event id, so the page tells a line it holds twice by
  (boot, up, line).
- utc: the UTC time in seconds, or null while the clock was not set (before
  the first SNTP sync).
- lvl: the logger's level, 0 (none) to 7 (very verbose); 1 is an error.
- line: the line as the live log sends it, ANSI colours included, and cut at
  the same 512 bytes.

It survives a restart, a crash, an OTA reboot and a power cut, which a RAM
buffer doesn't. The price is flash, and the way it is written:

- Lines are staged in RAM (two 8 KB buffers, in PSRAM when there is some) and
  programmed in batches: every `flush_interval` (10 s), when 4 KB are staged,
  when a page asks for the history, and at a safe shutdown. A power cut loses
  at most the unflushed batch (up to 10 s of lines), not what was flushed.
- The logger's callback only copies the line into the stage. The flash work
  (program, erase) is done by the main loop, the HTTP task or the shutdown,
  never from the callback, and nothing in that path logs (it would come back
  into the callback): its timings are reported at DEBUG by loop() afterwards.
- The partition is a ring of 4 KB sectors, written in order, whole records
  only: the sector after the one being written is erased ahead (at half full),
  so a flush costs no erase. The oldest sector goes when the ring is full. The
  wear arithmetic is in log_history_core.h: even at 100 lines a minute a sector
  lasts decades.
- Retention is 24 h (`max_age`) by UTC time, bounded by the partition's size
  (about 28,000 lines of average length): the oldest go first. A line logged
  before the clock was set has no UTC time and goes with its sector.

The endpoint sits behind the page's login like /events (page_login gates every
route it doesn't know as its own, and classifies this one so a page fetching it
by itself doesn't keep a session alive): refused without a session once a page
password is set, open in setup mode. A firmware without this component answers
404, which the page takes as "no history".

It needs the partition: if there is none (a board flashed with ESPHome's own
table, and updated over the air: the table only changes over USB), or it can't
be read, the component logs an error and stays off: no history, 404, the rest of
the firmware runs. The WROOM has no such partition and its YAML doesn't include
this component (the S3's does, pool-controller-s3.yaml).

It sets itself up after page_login (so its handler comes after the gate) and
before web_server starts listening (so no handler is added to a running
server). The lines logged before that, in the first moments of the boot, are
not kept.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components.logger import request_log_listener
from esphome.const import CONF_ID
from esphome.types import ConfigType

DEPENDENCIES = ["esp32", "logger", "web_server"]

CONF_MAX_AGE = "max_age"
CONF_PARTITION = "partition"
CONF_FLUSH_INTERVAL = "flush_interval"

log_history_ns = cg.esphome_ns.namespace("log_history")
LogHistory = log_history_ns.class_("LogHistory", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(LogHistory),
        cv.Optional(CONF_MAX_AGE, default="24h"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(hours=1), max=cv.TimePeriod(days=30)),
        ),
        cv.Optional(CONF_PARTITION, default="loghist"): cv.string_strict,
        cv.Optional(CONF_FLUSH_INTERVAL, default="10s"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(seconds=1), max=cv.TimePeriod(minutes=5)),
        ),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_max_age(config[CONF_MAX_AGE]))
    cg.add(var.set_partition(config[CONF_PARTITION]))
    cg.add(var.set_flush_interval(config[CONF_FLUSH_INTERVAL]))
    request_log_listener()  # a slot in the logger's listener table
