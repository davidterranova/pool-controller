"""log_history: the controller's last hour of logs, for the page that opens late.

The web page's log (Réglages contrôleur › Journal) fills from the event stream
as it arrives, so a page opened now knows nothing of what happened before. On
a build with PSRAM this component keeps what the logger printed (at the
logger's level) in a ring buffer in PSRAM, and answers

  GET /log/history[?after=N]

with it as JSON lines, oldest first, streamed in chunks (the buffer is never
copied whole into internal RAM):

  {"seq":N,"up":<ms>,"utc":<s or null>,"lvl":<0-7>,"line":"..."}

- seq: increasing by 1 in the order the lines were kept, from a base each boot
  picks at random (so a seq never repeats across restarts); `after=N` returns
  only the lines with a higher seq, which a page that reconnected uses to
  fetch what it missed. An N above the newest line's is another boot's: the
  answer is then the whole history.
- up: the controller's uptime in ms (a uint32 that wraps after 49 days, like
  millis()). The live log's `log` event carries the same number as its event
  id, so the page tells a line it holds twice by (up, line).
- utc: the UTC time in seconds, or null while the clock was not set (before
  the first SNTP sync).
- lvl: the logger's level, 0 (none) to 7 (very verbose); 1 is an error.
- line: the line as the live log sends it, ANSI colours included, and cut at
  the same 512 bytes.

Two limits, whichever comes first: lines older than `max_age` go, and so does
the oldest line when `max_size` is reached. It all lives in RAM: a restart or
a power cut loses it (a build with flash would wear it for a convenience).

The endpoint sits behind the page's login like /events (page_login gates every
route it doesn't know as its own, and classifies this one so a page fetching it
by itself doesn't keep a session alive): refused without a session once a page
password is set, open in setup mode. A firmware without this component answers
404, which the page takes as "no history".

It needs PSRAM, and refuses to build without the `psram:` component. If the
block can't be allocated at boot (a board whose PSRAM failed), the component
logs an error and stays off: no history, 404, the rest of the firmware runs.
The WROOM has none: its YAML doesn't include this component (the S3's does,
pool-controller-s3.yaml).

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

DEPENDENCIES = ["esp32", "psram", "logger", "web_server"]

CONF_MAX_AGE = "max_age"
CONF_MAX_SIZE = "max_size"

log_history_ns = cg.esphome_ns.namespace("log_history")
LogHistory = log_history_ns.class_("LogHistory", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(LogHistory),
        cv.Optional(CONF_MAX_AGE, default="1h"): cv.All(
            cv.positive_time_period_milliseconds,
            cv.Range(min=cv.TimePeriod(minutes=1), max=cv.TimePeriod(hours=24)),
        ),
        cv.Optional(CONF_MAX_SIZE, default="512kB"): cv.All(
            cv.validate_bytes, cv.Range(min=16 * 1024, max=4 * 1024 * 1024)
        ),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_max_age(config[CONF_MAX_AGE]))
    cg.add(var.set_max_size(config[CONF_MAX_SIZE]))
    request_log_listener()  # a slot in the logger's listener table
