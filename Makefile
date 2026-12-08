CONFIG := pool-controller.yaml
# The ESPHome every target below runs in, and so CI's builds and checks
# (firmware.yml, validate.yml): bump it here only. The firmware needs 2026.11
# (runtime web login, set_global_tz; see docs/plans/secret-free-firmware.md).
# 2026.11.0b6 is a beta: move to 2026.11.x stable once it's out, before the
# feat/secret-free-firmware branch reaches main.
ESPHOME_VERSION ?= 2026.11.0b6
ESPHOME_IMAGE ?= ghcr.io/esphome/esphome:$(ESPHOME_VERSION)
ESPHOME := docker run --rm -v "$(CURDIR):/config" $(ESPHOME_IMAGE)
# The commit the firmware is built from, as its Firmware Version entity reports it
# (the pool card and the controller's page show it): v1.3.0, v1.3.0-4-g1a2b3c4, …-dirty.
FW_VERSION := $(shell git describe --tags --always --dirty 2>/dev/null || echo dev)
BUILD_DIR := .esphome/build/pool-controller/build
ESPTOOL := /Users/davidterranova/.espressif/tools/python/v6.0.2/venv/bin/esptool

# Auto-detects the board's USB-serial port; override if you have more than
# one such device plugged in, e.g. `make flash PORT=/dev/cu.usbserial-XXXX`.
PORT ?= $(shell ls /dev/cu.usbserial-* /dev/cu.SLAB_USBtoUART* /dev/cu.wchusbserial* /dev/cu.usbmodem* 2>/dev/null | head -n1)

# Resolved on the host (mDNS via macOS's built-in Bonjour) rather than inside
# the container -- Docker Desktop's networking doesn't reliably pass mDNS
# multicast traffic through, so we hand `esphome upload` a plain IP instead.
# Override with `make ota HOST=<ip>` if resolution fails but you know the IP.
HOSTNAME := pool-controller.local
HOST ?= $(shell ping -c1 $(HOSTNAME) 2>/dev/null | sed -nE 's/^PING [^ ]+ \(([0-9.]+)\).*/\1/p')

.PHONY: carrier-check carrier-fab validate build validate-s3 build-s3 flash-s3 ota-s3 s3-ota-guard logs-s3 firmware-test panel-i18n panel-glyphsets panel-preview-image panel-preview-build panel-shots panel-preview-check flash status kill-port ota ip logs webui webui-test card i18n-check ha-files i18n-export i18n-import mock-ui mock-webui mock-ui-check ha-dashboard-check card-preview card-shots card-preview-check migrate-build migrate migrate-check migrate-clean migrate-test transfer transfer-test clean

# Parses the YAML and checks component schemas, without compiling any C++.
validate: webui
	$(ESPHOME) config $(CONFIG)

# Validates, then fully compiles the firmware (catches errors inside lambdas
# too, which `validate` alone can't since those are raw C++).
build: webui
	$(ESPHOME) -s firmware_version $(FW_VERSION) compile $(CONFIG)

# Host tests of the firmware's pure C++ helpers (tools/tests/: updates.h's
# schedule, install gate and Update Status; fill_import.h's Fill Water
# Import; history_import.h's History Import and the Daily History strings it
# reads back; fill_meter.h's fills, long-fill alarm and pulse test;
# components/page_login's HMAC, sessions, nonces and lockout; plan_temperature.h's
# choice of the plan's water temperature), with the ESPHome image's g++.
FIRMWARE_TESTS := updates_test fill_import_test history_import_test fill_meter_test page_login_test panel_ui_test probe_offsets_test log_history_test plan_temperature_test
firmware-test:
	docker run --rm -v "$(CURDIR):/config" -w /config --entrypoint sh $(ESPHOME_IMAGE) -c \
		'set -e; for t in $(FIRMWARE_TESTS); do g++ -std=c++20 -Wall -Wextra -Werror -o /tmp/$$t tools/tests/$$t.cpp; /tmp/$$t; done'

# Flashes over UART via esptool (bundled with the ESP-IDF install), not through
# Docker: Docker Desktop on macOS can't pass a host USB-serial device into the
# container. Offsets come from the build's own flasher_args.json.
flash: build
	@test -n "$(PORT)" || (echo "No ESP32 serial port found. Plug in the board or pass PORT=/dev/cu.xxxx explicitly." && exit 1)
	$(ESPTOOL) --chip esp32 --port $(PORT) --baud 460800 \
		--before default-reset --after hard-reset write-flash \
		--flash-mode dio --flash-size 4MB --flash-freq 40m \
		0x1000 $(BUILD_DIR)/bootloader/bootloader.bin \
		0x8000 $(BUILD_DIR)/partition_table/partition-table.bin \
		0x9000 $(BUILD_DIR)/ota_data_initial.bin \
		0x10000 $(BUILD_DIR)/pool-controller.bin

# Queries the connected board over UART: chip type, revision, MAC, and
# whether the port is even reachable.
status:
	@test -n "$(PORT)" || (echo "No ESP32 serial port found. Plug in the board or pass PORT=/dev/cu.xxxx explicitly." && exit 1)
	$(ESPTOOL) --port $(PORT) chip-id

# Kills whatever process (screen, monitor, another esptool run, ...) is
# holding the serial port open, so flash/status can grab it.
kill-port:
	@test -n "$(PORT)" || (echo "No ESP32 serial port found." && exit 1)
	@pids="$$(lsof -t $(PORT) 2>/dev/null)"; \
	if [ -n "$$pids" ]; then \
		echo "Killing process(es) holding $(PORT): $$pids"; \
		kill $$pids; \
	else \
		echo "$(PORT) is free."; \
	fi

# Pushes a rebuilt firmware over the network (port 3232) instead of USB --
# only works once the device has already joined Wi-Fi. The upload needs the
# controller's OTA Password (set on its page; nothing is compiled in): from
# OTA_PASSWORD=... or the untracked file .ota-password (gitignored), given to
# the upload only, never to the build.
OTA_PASSWORD ?= $(shell cat .ota-password 2>/dev/null)
ota: build
	@test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)
	@test -n "$(OTA_PASSWORD)" || (echo "No OTA password: put the controller's OTA Password in .ota-password, or pass OTA_PASSWORD=..." && exit 1)
	@$(ESPHOME) -s ota_password "$(OTA_PASSWORD)" upload $(CONFIG) --device $(HOST)

# Moves a controller built with secrets.yaml (v1.3.x) to this firmware in one
# OTA, with nothing to set up and no re-pairing in Home Assistant
# (docs/plans/secret-free-firmware.md, WP8). migrate-build generates
# $(MIGRATE_CONFIG): this firmware plus a boot step that fills every EMPTY
# setting with what the controller was built with (secrets.yaml, and the probe
# addresses of $(MIGRATE_FROM)), then compiles it. It holds the secrets, so it
# and its build stay in $(MIGRATE_DIR)/ (gitignored, mode 700), never in a
# release; migrate-clean deletes them. migrate then checks the controller is
# idle, uploads with today's OTA password, waits for it and checks Setup State
# `configured`, the pool temperature and the same API key; on a failure it
# prints the rollback. Once migrated, it writes .ota-password (mode 600,
# gitignored) for the next `make ota`, unless that file holds another password
# (left alone, with a note). MIGRATE_FORCE=1 skips the idle check.
# migrate-check repeats the checks alone. The secrets are read inside the
# container only.
MIGRATE_DIR := .migrate
MIGRATE_CONFIG := $(MIGRATE_DIR)/migration.yaml
MIGRATE_SECRETS ?= secrets.yaml
# The last release built from secrets.yaml, i.e. what the controller runs: its
# pool-controller.yaml gives the probe addresses, and it is the rollback.
MIGRATE_FROM ?= v1.3.1
MIGRATE_PY = docker run --rm -i -v "$(CURDIR):/config" -v "$(abspath $(MIGRATE_SECRETS)):/run/migrate/secrets.yaml:ro" --entrypoint python3 $(ESPHOME_IMAGE) -I -B /config/tools/migrate/migrate.py
MIGRATE_DEVICE_ARGS = --secrets /run/migrate/secrets.yaml --host "$(HOST)" --from-ref "$(MIGRATE_FROM)" --expect-version "$(FW_VERSION)" --config $(MIGRATE_CONFIG) --ota-password-file /config/.ota-password $(if $(MIGRATE_FORCE),--force)
migrate-need-secrets = @test -f "$(MIGRATE_SECRETS)" || (echo "No $(MIGRATE_SECRETS): make migrate reads the controller's settings from it (MIGRATE_SECRETS=path)." && exit 1)
migrate-need-host = @test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)

migrate-build: webui
	$(migrate-need-secrets)
	@git cat-file -e "$(MIGRATE_FROM):pool-controller.yaml" 2>/dev/null || (echo "$(MIGRATE_FROM) has no pool-controller.yaml: set MIGRATE_FROM to the commit the controller was built from." && exit 1)
	@mkdir -p $(MIGRATE_DIR) && chmod 700 $(MIGRATE_DIR)
	@git show "$(MIGRATE_FROM):pool-controller.yaml" | $(MIGRATE_PY) generate --secrets /run/migrate/secrets.yaml --old-config - --from-ref "$(MIGRATE_FROM)" --out /config/$(MIGRATE_CONFIG) --out-display $(MIGRATE_CONFIG)
	$(ESPHOME) -s firmware_version $(FW_VERSION) compile $(MIGRATE_CONFIG)

migrate: migrate-build
	$(migrate-need-host)
	@$(MIGRATE_PY) run $(MIGRATE_DEVICE_ARGS)

migrate-check:
	$(migrate-need-secrets)
	$(migrate-need-host)
	@$(MIGRATE_PY) check $(MIGRATE_DEVICE_ARGS)

migrate-clean:
	rm -rf $(MIGRATE_DIR)

# migrate.py's own tests: made-up values, no secrets.yaml, no controller.
migrate-test:
	docker run --rm -v "$(CURDIR):/config" --entrypoint python3 $(ESPHOME_IMAGE) -I -B /config/tools/migrate/test_migrate.py

# Moves one controller's settings and on-device histories to another, when a
# board is replaced (docs/plans/s3-panel.md, S9; README « Moving a controller
# to a new board »):
#   make transfer FROM=<host> TO=<host> [FROM_KEY=… TO_KEY=…] [APPLY=1] [WITH_UPDATES=1]
# Without APPLY it only reads FROM and prints every write it would make (TO
# may be left out). With APPLY=1 it writes to TO, in the contract's order
# (schedule, then Apply Filtration Config; freeze and override timeout;
# timezone and position; probes after a Rescan Probes; fill meter; Fill
# Water Import; History Import), then reads TO back over a new connection
# and fails on any mismatch. It never writes to FROM, and refuses when FROM
# and TO are the same controller. Not moved, and said so: the passwords and
# the API key (write-only), Wi-Fi, the panel's settings, and the update
# settings unless WITH_UPDATES=1. A probe role whose probe isn't on TO's bus
# is left for later (Rescan Probes, then pick it on TO's page).
# The keys are each controller's API encryption key, as Home Assistant has
# it: FROM_KEY / TO_KEY from the environment (`FROM_KEY=… make transfer …`,
# kept out of the shell history with a leading space or a file) or
# FROM_KEY_FILE / TO_KEY_FILE, mounted read-only. They reach the container as
# environment variables or files, never on a command line, and are never
# printed. No key: the controller's API is open (not paired yet). The hosts
# are resolved here (mDNS doesn't cross Docker Desktop's network), as for ota.
resolve-host = $(or $(shell ping -c1 $(1) 2>/dev/null | sed -nE 's/^PING [^ ]+ \(([0-9.]+)\).*/\1/p'),$(1))
TRANSFER_KEY_MOUNTS = $(if $(FROM_KEY_FILE),-v "$(abspath $(FROM_KEY_FILE)):/run/transfer/from.key:ro") $(if $(TO_KEY_FILE),-v "$(abspath $(TO_KEY_FILE)):/run/transfer/to.key:ro")
TRANSFER_PY = docker run --rm -v "$(CURDIR)/tools/transfer:/transfer:ro" -e TRANSFER_FROM_KEY -e TRANSFER_TO_KEY $(TRANSFER_KEY_MOUNTS) --entrypoint python3 $(ESPHOME_IMAGE) -I -B /transfer/transfer.py
TRANSFER_ARGS = --from "$(call resolve-host,$(FROM))" $(if $(TO),--to "$(call resolve-host,$(TO))") \
	$(if $(FROM_KEY_FILE),--from-key-file /run/transfer/from.key) $(if $(TO_KEY_FILE),--to-key-file /run/transfer/to.key) \
	$(if $(APPLY),--apply) $(if $(WITH_UPDATES),--with-updates)
transfer: export TRANSFER_FROM_KEY := $(FROM_KEY)
transfer: export TRANSFER_TO_KEY := $(TO_KEY)
transfer:
	@test -n "$(FROM)" || (echo "make transfer needs FROM=<host>: the controller to read (e.g. FROM=pool-controller.local)." && exit 1)
	@test -z "$(APPLY)" -o -n "$(TO)" || (echo "make transfer APPLY=1 needs TO=<host>: the controller to write (e.g. TO=pool-panel-bench.local)." && exit 1)
	@$(TRANSFER_PY) $(TRANSFER_ARGS)

# transfer.py's own tests: a pair of fake controllers speaking the native API
# on 127.0.0.1 inside the container, made-up values. No real controller.
transfer-test:
	docker run --rm -v "$(CURDIR)/tools/transfer:/transfer:ro" --entrypoint python3 $(ESPHOME_IMAGE) -I -B /transfer/test_transfer.py

# Resolves the pool-controller's current IP via mDNS (same lookup `ota` uses).
ip:
	@test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)
	@echo "$(HOSTNAME) -> $(HOST)"

# Streams the device's live log over Wi-Fi (native API, port 6053) -- no USB
# needed. Ctrl-C to stop. Useful for watching the boot-time OneWire scan and
# live sensor readings once the board's sealed up and USB isn't convenient.
logs:
	@test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)
	docker run --rm -it -v "$(CURDIR):/config" $(ESPHOME_IMAGE) logs $(CONFIG) --device $(HOST) --states

# The ESP32-S3 build with a touch panel (pool-controller-s3.yaml,
# docs/plans/s3-panel.md), beside the WROOM's: the targets above keep building
# $(CONFIG). Each S3 target mirrors its WROOM twin:
#   validate-s3  parse + schema-check, no compile
#   build-s3     compile, into its own build directory (S3_BUILD_DIR)
#   flash-s3     rebuild, then write the whole factory image at 0x0 over USB (esptool --chip esp32s3)
#   ota-s3       rebuild, then upload over Wi-Fi, with the OTA password as `make ota`
#   logs-s3      stream the board's log over Wi-Fi
# The S3 has its own partition table (partitions-s3.csv: 6 MB app slots, the 3.5 MB loghist
# partition of the log history, nvs where it was), which only a USB flash writes: flash-s3's
# factory image carries it, and the settings in nvs survive. An OTA never changes it.
# BENCH=1 builds and reaches the bench board, pool-panel-bench
# (pool-panel-bench.local, its own hotspot), so it never clashes with the
# controller in place; without it, the device is pool-controller, as the WROOM.
# HOST= and PORT= work as for the WROOM's targets.
# ota-s3 refuses to run without BENCH=1: until the swap (S11 of the plan),
# pool-controller.local is the WROOM running the pool, which nothing on this
# branch may write to. LIVE=1 lifts the guard, for the S3 once it runs the pool.
S3_CONFIG := pool-controller-s3.yaml
S3_NAME := $(if $(BENCH),pool-panel-bench,pool-controller)
S3_ARGS := $(if $(BENCH),-s device_name $(S3_NAME))
# esphome: build_path: in $(S3_CONFIG), whatever the name.
S3_BUILD_DIR := .esphome/build/pool-controller-s3/build

validate-s3: webui
	$(ESPHOME) $(S3_ARGS) config $(S3_CONFIG)

build-s3: webui
	$(ESPHOME) $(S3_ARGS) -s firmware_version $(FW_VERSION) compile $(S3_CONFIG)

# The factory image holds the bootloader (at 0x0 on the S3), the partition
# table, otadata and the first app slot, at the offsets the build chose. The
# settings survive: on 16 MB, ESPHome puts nvs after both app slots
# (0xf90000), beyond the image's end.
flash-s3: build-s3
	@test -n "$(PORT)" || (echo "No ESP32 serial port found. Plug in the board or pass PORT=/dev/cu.xxxx explicitly." && exit 1)
	$(ESPTOOL) --chip esp32s3 --port $(PORT) --baud 460800 \
		--before default-reset --after hard-reset write-flash \
		0x0 $(S3_BUILD_DIR)/firmware.factory.bin

ota-s3 logs-s3: HOSTNAME = $(S3_NAME).local

# Before the build, so a forgotten BENCH=1 fails at once.
s3-ota-guard:
	@test -n "$(BENCH)$(LIVE)" || (echo "make ota-s3 needs BENCH=1: without it, it would upload to pool-controller.local, the controller running the pool. LIVE=1 only once the S3 is that controller (docs/plans/s3-panel.md, S11)." && exit 1)

ota-s3: s3-ota-guard build-s3
	@test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)
	@test -n "$(OTA_PASSWORD)" || (echo "No OTA password: put the controller's OTA Password in .ota-password, or pass OTA_PASSWORD=..." && exit 1)
	@$(ESPHOME) $(S3_ARGS) -s ota_password "$(OTA_PASSWORD)" upload $(S3_CONFIG) --device $(HOST)

logs-s3:
	@test -n "$(HOST)" || (echo "Could not resolve $(HOSTNAME) -- is the device on Wi-Fi and reachable? Pass HOST=<ip> to override." && exit 1)
	docker run --rm -it -v "$(CURDIR):/config" $(ESPHOME_IMAGE) $(S3_ARGS) logs $(S3_CONFIG) --device $(HOST) --states

# Local mock of the device's web UI (tools/webui-mock/), for iterating on the
# page without a build or a flash: http://localhost:$(MOCK_PORT)/. Serves the
# exact page this ESPHome image embeds, with entities and sorting groups read
# from $(CONFIG) and a small simulation behind them; saving $(CONFIG) reloads
# the page. Pass MOCK_INDEX=path/to/page.html to serve your own page instead.
# MOCK_TZ is the host's IANA zone, so the simulated schedule runs on your
# wall clock rather than the container's UTC.
MOCK_PORT ?= 8080
MOCK_TZ ?= $(shell readlink /etc/localtime 2>/dev/null | sed -E 's|.*/zoneinfo/||')
MOCK := docker run --rm -v "$(CURDIR):/config" -e TZ=$(MOCK_TZ) --entrypoint python3 $(ESPHOME_IMAGE) /config/tools/webui-mock/mock_server.py

mock-ui: webui
	$(subst docker run --rm,docker run --rm -it -p $(MOCK_PORT):8080,$(MOCK)) $(if $(MOCK_INDEX),--index /config/$(MOCK_INDEX)) $(MOCK_ARGS) /config/$(CONFIG)

# The device's page from its sources in webui/ (piscine-card + the Réglages
# and Réglages contrôleur tabs) against the same mock, rather than the bundle mock-ui
# serves: its files are served and watched like the YAML, so saving one
# reloads the page. MOCK_HOTSPOT=1 starts the device on its fallback
# hotspot, with no clock (a router outage). MOCK_FRESH=1 starts it as a new
# install: not set up (Setup State lists everything), no network saved, on its
# hotspot with no clock; once a Page Password is set, the page shows its login
# screen. MOCK_IDLE=60 ends a login session after 60 s without a request
# instead of 6 h. A curl -X POST to /__mock/reboot reboots the mock controller,
# with ?version=v1.6.0 onto another firmware (the page reloads itself).
# MOCK_NO_RELEASE=1: no firmware published yet, every update check fails.
# MOCK_INSTALL_FAIL=1: every install fails at 60 % of its download.
# MOCK_FILL=off starts with the fill meter turned off; MOCK_LONG_FILL=1 with a
# fill already past Fill Alarm After, its alarm on (fill-meter.yaml).
# MOCK_PANEL=1 adds the S3 build's touch panel (Panel Language, Panel Theme, Panel Sleep
# After, Panel Ignored Touches): Réglages contrôleur shows its « Screen » section.
# MOCK_LOG_HISTORY=1 serves GET /log/history, the S3 build's last 24 hours of logs (two boots,
# then everything the mock logs): the log card shows them in front of the live lines. A config with a log_history: block (CONFIG=pool-controller-s3.yaml) has it
# already; the WROOM's (the default) answers 404, as its firmware does, and the log is live only.
# MOCK_SLOW=25 sends a new page's first states 25 ms apart, over a few seconds as
# the device does (the mock otherwise sends them all at once).
mock-webui:
	$(MAKE) mock-ui MOCK_INDEX=webui/index.html MOCK_ARGS="$(if $(MOCK_HOTSPOT),--hotspot) $(if $(MOCK_FRESH),--fresh) $(if $(MOCK_NO_RELEASE),--no-release) $(if $(filter off,$(MOCK_FILL)),--fill-off) $(if $(MOCK_LONG_FILL),--long-fill) $(if $(MOCK_INSTALL_FAIL),--install-fail) $(if $(MOCK_PANEL),--panel) $(if $(MOCK_LOG_HISTORY),--log-history) $(if $(MOCK_IDLE),--idle $(MOCK_IDLE)) $(if $(MOCK_SLOW),--slow-states $(MOCK_SLOW))"

# Prints the page layout (sections, order, which entities the simulation
# drives) and fails if $(CONFIG) has an entity type the mock can't render;
# then the same with the touch panel (--panel), and for the S3 build's
# config, $(CONFIG_S3), once the branch has it (docs/plans/s3-panel.md).
CONFIG_S3 ?= pool-controller-s3.yaml
mock-ui-check:
	$(MOCK) --check $(MOCK_ARGS) /config/$(CONFIG)
	$(MOCK) --check --panel $(MOCK_ARGS) /config/$(CONFIG) > /dev/null
ifneq ($(wildcard $(CONFIG_S3)),)
	$(MOCK) --check $(MOCK_ARGS) /config/$(CONFIG_S3)
else
	@echo "mock-ui-check: no $(CONFIG_S3) on this branch yet, skipped"
endif

# Checks home-assistant/dashboard/ (the dashboard components and the scripts piscine-card calls, each
# language's file that make ha-files generates) and home-assistant/blueprints/ against $(CONFIG): every
# controller entity id they name must exist, as a fresh install names it, the piscine-card must map every
# entity the card uses, each language's scripts must have the ones its dashboard calls, and every template
# must have a file in each language. Python in the ESPHome image, like the mock.
ha-dashboard-check:
	docker run --rm -v "$(CURDIR):/config" --entrypoint python3 $(ESPHOME_IMAGE) /config/tools/ha-dashboard-check.py /config/$(CONFIG) /config/home-assistant/dashboard

# The device's own page (webui/), bundled into the two files the firmware
# embeds: web_server's js_include and css_include in $(CONFIG). Rebuilt only
# when a source changes; validate, build (so ota and flash) and mock-ui
# depend on it. esbuild runs in a node container, like ESPHome in its own.
CARD_SRC := home-assistant/piscine-card.js home-assistant/i18n.js home-assistant/settings-model.js $(wildcard home-assistant/i18n/*.json)
WEBUI_SRC := $(wildcard webui/*.js webui/*.html webui/*.css webui/i18n-page/*.json) $(CARD_SRC)
ESBUILD := docker run --rm -v "$(CURDIR):/src" -w /src -e NPM_CONFIG_UPDATE_NOTIFIER=false node:22-alpine npx --yes esbuild@0.24.2

webui: webui/dist/device.js webui/dist/device.css

webui/dist/device.js: $(WEBUI_SRC)
	$(ESBUILD) webui/device.js --bundle --minify --format=esm --loader:.html=text --log-level=warning --outfile=$@

webui/dist/device.css: webui/app.css
	$(ESBUILD) webui/app.css --minify --log-level=warning --outfile=$@

# The card as a release ships it (release.yml): home-assistant/piscine-card.js and its texts (i18n.js,
# i18n/*.json) in one minified file, home-assistant/dist/piscine-card.js (gitignored), which HACS installs
# as the release's piscine-card.js, under a one-line header: its version, licence and source.
CARD_VERSION = $(shell sed -nE 's/^const VERSION = "([^"]+)";/\1/p' home-assistant/piscine-card.js)
card: home-assistant/dist/piscine-card.js

home-assistant/dist/piscine-card.js: $(CARD_SRC)
	$(ESBUILD) home-assistant/piscine-card.js --bundle --minify --format=esm --legal-comments=none --log-level=warning \
		"--banner:js=/*! piscine-card $(CARD_VERSION), the Pool Controller card for Home Assistant. MIT License. https://github.com/davidterranova/pool-controller */" --outfile=$@

# piscine-card's preview (tools/card-preview/): the card as it is, against a stand-in
# for Home Assistant, in named situations (scenarios.js), with no Home Assistant
# nor controller. card-preview serves it at http://localhost:$(CARD_PREVIEW_PORT)/tools/card-preview/.
# card-shots takes each situation's tile and panel at 390 and 760 px, light and
# dark, in French, English and Spanish, into tools/card-preview/shots/
# (SCENARIO=fill-alarm,normal for some; LANG=fr for one language);
# card-preview-check loads them all on every tab, in each language, and fails on
# an error, or on « undefined » / « NaN » / a dictionary key in the card. Both run Chromium in Playwright's image,
# with playwright-core installed once into .card-preview/.
CARD_PREVIEW_PORT ?= 8124
PLAYWRIGHT_VERSION := 1.52.0
PLAYWRIGHT := docker run --rm -v "$(CURDIR):/src" -w /src -e NPM_CONFIG_UPDATE_NOTIFIER=false \
	mcr.microsoft.com/playwright:v$(PLAYWRIGHT_VERSION)-noble sh -c \
	'test -d .card-preview/node_modules/playwright-core || npm i -s --no-audit --no-fund --prefix .card-preview playwright-core@$(PLAYWRIGHT_VERSION) >/dev/null; node tools/card-preview/shoot.mjs "$$@"' --

card-preview:
	@echo "piscine-card preview: http://localhost:$(CARD_PREVIEW_PORT)/tools/card-preview/"
	docker run --rm -it -p $(CARD_PREVIEW_PORT):8124 -v "$(CURDIR):/src:ro" -w /src --entrypoint python3 $(ESPHOME_IMAGE) -m http.server 8124

card-shots:
	$(PLAYWRIGHT) $(if $(SCENARIO),--only $(SCENARIO)) $(if $(LANG),--lang $(LANG))

# CARD_BUNDLE=1: against the release's minified card (make card) instead of its source, as CI does.
card-preview-check: $(if $(CARD_BUNDLE),card)
	$(PLAYWRIGHT) --check $(if $(CARD_BUNDLE),--bundle) $(if $(LANG),--lang $(LANG))

# The touch panel's preview (tools/panel-preview/): local-panel.yaml built for the host with ESPHome's SDL display,
# against stand-ins for the controller's entities, in the ESPHome image plus SDL2 and Xvfb (its Dockerfile, built
# once per ESPHOME_VERSION by panel-preview-image). No board, no controller. One build, then each scenario of
# preview.h in each language:
#   panel-shots          tools/panel-preview/shots/<lang>-<screen>-<state>.png at 480×320 (gitignored);
#                        SCENARIO=auto,off for some, SCREEN=home,sheet,status for some screens, LANGS=fr for one
#                        language (LANGS, not LANG: the shell's locale)
#   panel-preview-check  the same, failing on a dictionary key, « nan » or a missing text drawn instead of a text,
#                        or a run that logs an error; then the flows (shoot.py's FLOWS: taps and the Auto button,
#                        checked against the panel's log). CI runs it
PANEL_PREVIEW_IMAGE := pool-panel-preview:$(ESPHOME_VERSION)
PANEL_PREVIEW_PROGRAM := tools/panel-preview/.esphome/build/pool-panel-preview/.pioenvs/pool-panel-preview/program
PANEL_SHOOT = docker run --rm -v "$(CURDIR):/config" -w /config --entrypoint python3 $(PANEL_PREVIEW_IMAGE) -I tools/panel-preview/shoot.py \
	$(PANEL_PREVIEW_PROGRAM) $(if $(SCENARIO),--only $(SCENARIO)) $(if $(SCREEN),--screen $(SCREEN)) $(if $(LANGS),--lang $(LANGS))

panel-preview-image:
	docker build -q --build-arg ESPHOME_IMAGE=$(ESPHOME_IMAGE) -t $(PANEL_PREVIEW_IMAGE) tools/panel-preview >/dev/null

panel-preview-build: panel-preview-image
	docker run --rm -v "$(CURDIR):/config" $(PANEL_PREVIEW_IMAGE) compile tools/panel-preview/preview.yaml

panel-shots: panel-preview-build
	$(PANEL_SHOOT)

panel-preview-check: panel-preview-build
	$(PANEL_SHOOT) --check

# Unit tests of the pages' pure modules (webui/test/: the setup's logic, the
# time zone table; tools/tests/install-page.test.mjs: the install page's
# states), with Node's own test runner, in the same node image.
webui-test:
	docker run --rm -v "$(CURDIR):/src" -w /src node:22-alpine node --test 'webui/test/*.test.mjs' 'tools/tests/*.test.mjs'

# The interface's texts (docs/plans/i18n.md; the surfaces in tools/i18n/surfaces.mjs), in the same node image.
#   i18n-check    every dictionary complete in every language and consistent with its sources, and the Home
#                 Assistant files up to date with their templates (ha-files --check); fails on an error
#   ha-files      the Home Assistant files (dashboard, scripts, blueprints) in every language, from each
#                 home-assistant/**/*.tmpl.yaml and the texts in home-assistant/i18n-yaml/ (tools/i18n/ha-files.mjs)
#   i18n-export   every text in English as one Markdown file, .i18n/translations.en.md, for any translation tool
#   i18n-import   the translated file back into each surface's <TO>.json: make i18n-import TO=es FILE=~/Downloads/x.md
#                 (DRY_RUN=1: only report). TO, not LANG: LANG is the shell's locale.
#   panel-i18n    panel_i18n.h, the touch panel's texts compiled in, from i18n-panel/{en,fr,es}.json and the card's
#                 keys the panel uses (tools/i18n/panel-header.mjs); fails on a plural, a missing language, or a
#                 character no font of local-panel.yaml covers. i18n-check fails when panel_i18n.h is stale.
#   panel-glyphsets  tools/i18n/panel-glyphsets.json, the characters of the fonts' glyph sets, from the ESPHome
#                 image's esphome-glyphsets: after an ESPHOME_VERSION bump
I18N_NODE := docker run --rm -v "$(CURDIR):/src" -w /src node:22-alpine node

i18n-check:
	$(I18N_NODE) tools/i18n/check.mjs
	$(I18N_NODE) tools/i18n/ha-files.mjs --check
	$(I18N_NODE) tools/i18n/panel-header.mjs --check

panel-i18n:
	$(I18N_NODE) tools/i18n/panel-header.mjs

panel-glyphsets:
	docker run --rm -v "$(CURDIR):/config" --entrypoint python3 $(ESPHOME_IMAGE) -I /config/tools/i18n/panel-glyphsets.py > tools/i18n/panel-glyphsets.json

ha-files:
	$(I18N_NODE) tools/i18n/ha-files.mjs

# The carrier PCB (hardware/carrier/, KiCad 10). carrier-check runs ERC and DRC;
# carrier-fab checks, then writes the Gerbers, BOM and placement for the fab.
carrier-check:
	$(or $(KICAD_CLI),kicad-cli) sch erc --exit-code-violations -o /tmp/carrier-erc.rpt hardware/carrier/carrier.kicad_sch
	$(or $(KICAD_CLI),kicad-cli) pcb drc --schematic-parity --exit-code-violations -o /tmp/carrier-drc.rpt hardware/carrier/carrier.kicad_pcb

carrier-fab:
	python3 hardware/carrier/gen/fab.py

i18n-export:
	$(I18N_NODE) tools/i18n/export.mjs --out .i18n/translations.en.md

i18n-import:
	@test -n "$(TO)" && test -n "$(FILE)" || { echo "usage: make i18n-import TO=es FILE=path/to/translated.md [DRY_RUN=1]"; exit 2; }
	@mkdir -p .i18n && cp "$(FILE)" .i18n/import.$(TO).md
	$(I18N_NODE) tools/i18n/import.mjs --to $(TO) $(if $(DRY_RUN),--dry-run) .i18n/import.$(TO).md

clean:
	rm -rf .esphome webui/dist home-assistant/dist .i18n $(MIGRATE_DIR)
