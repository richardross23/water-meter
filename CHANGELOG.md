# Changelog

Per-phase progress log. See `README.md` for the full build brief.

## Pass 4 — Acaia Lunar BLE + shot detection + display modes (2026-04-26)

Built overnight (Richard left bypass permissions on). Brings the
firmware to "ready to log shots" — pending two things on Richard's
side: filling in the Lunar's MAC address, and setting up an MQTT
broker (architecture wireframed in `docs/mqtt-architecture.md`).

**BLE plumbing**
- Vendored `open-lcc/esphome-acaia-component` locally (`firmware/components/acaia/`).
- Added `esp32_ble_tracker` (active scanning) + `ble_client` for the Lunar.
- Added `acaia` component + `sensor: acaia` exposing `Scale Weight` (kg) and `Scale Flow` (g/s).
- `acaia_mac` substitution defaults to `00:00:00:00:00:00`; replace once known.

**Shot state machine** (uint8 `shot_state`):
- `0 IDLE` — water dial showing.
- `1 PREINFUSION` — pump_running rising edge sets this; waits for first drop.
- `2 EXTRACTING` — first weight reading >0.5g promotes here, records `first_drop_ms`.
- `3 SETTLING` — pump_running falling edge sets this; 5s drip-capture window.
- `4 DONE_DISPLAY` — transient 3s window holding final stats on screen, then back to IDLE.

Pump detection uses the existing IMU `vibration_score` with hysteresis (>0.04 G to engage, <0.015 G to disengage). Reuses already-running infrastructure.

**Display mode switching** (animation interval, 50ms):
- IDLE: water % big + "~N shots" / "REFILL" subtitle (unchanged).
- PREINFUSION: elapsed seconds in centre, "preinfusion" subtitle.
- EXTRACTING / SETTLING: elapsed seconds in centre, current weight in g as subtitle.
- DONE_DISPLAY: final weight in centre, "27.4s  36.0g" summary subtitle.
- Arc still shows water level the whole time.
- `font_huge` glyph set extended with 'g' for weight readout.

**Logging (no broker yet)**
- Each shot completion logs an `INFO`-level summary line like:
  `[shot] DONE | pump=27.4s preinf=6.8s final=36.1g peak=1.92g/s tank=73%`
- Full MQTT topic + payload schemas, broker compose recipe, receiver
  script, and live-UI sketch documented in `docs/mqtt-architecture.md`
  for follow-up implementation.

**Memory after Pass 4**
- RAM 19.1% (was 13.1% before BLE).
- Flash 85.6% (was 56.0% before BLE — BLE stack is the bulk).
- Headroom for shot timer + maybe one more major feature; future LVGL
  features should lean on existing fonts rather than adding new ones.

## Phase 7+8 — mounted, calibrated, end-to-end working (2026-04-25)

- Sensor blue-tacked to underside of water hatch (Synchronika).
- Empty calibration: bottom-of-tank reads 241 mm reliably. Set `tank_empty_mm: 241`.
- Full calibration ran into VL53L1X dead zone: brim-full water surface is <10 mm from sensor face, well inside the ~30 mm minimum range. Readings come back as 0/1/4 mm or NaN.
- Richard's preference: brim-full is his daily fill workflow, and he only cares about the empty alarm — so accept the dead-zone limitation and treat NaN / sub-`tank_full_mm` reads as 100%. Updated `tank_pct` lambda accordingly.
- Practical behaviour: 100% pegged for the first ~30 mm of drainage, linear from there to 0% at 241 mm. REFILL flash <15%.
- Wago 221s left in place — they're rated for permanent home wiring and the brief's Phase 6 solder step is now optional.

## Phase 4 — bench test passed (2026-04-25)

Wiring: 4×Wago 221s, no soldering. Pairs (Waveshare → PiicoDev): black→black, 2nd-red→red, brown→blue, orange→yellow.

First flash hiccup: the board enumerated as `/dev/cu.usbmodem5B5E1334771` and `esptool` flashed cleanly, but `esphome logs` over USB stayed silent. Root cause: ESPHome 2025.5.2's default for `esp32_s3_arduino` is `hardware_uart: USB_CDC` (the ESP32-S3's *native* USB peripheral on GPIO19/20). The Waveshare board doesn't route GPIO19/20 anywhere — it routes USB-C through CH343P → UART0 (GPIO43/44). Logs were being written into a peripheral that goes nowhere.

Fix: explicitly set `logger.hardware_uart: UART0`. After re-flash, OTA logs work fine via mDNS (`coffee-tank.local`). Even with the fix, USB serial logs still don't come through reliably on this Mac — likely DTR-on-open resets the board on connect. Use OTA logs instead (`esphome logs firmware/coffee-tank.yaml --device coffee-tank.local`).

Bench wiring caused initial boot failure (no USB-C power-up) — traced to a snipped wire stub touching another. Fixed by tucking the snipped ends.

Sensor verification:
- WiFi join: ✓
- I²C scan finds device at 0x29: ✓
- VL53L1X driver init: ✓
- First valid distance read: 283 mm (Tank Distance), then 155 mm — sensor responds to a hand at varying distances
- Reads return status 0x04 ("phase out") when no target is in range — normal

Unit-bug fix in template sensor: the `m5k10/vl53l1x_sensor` fork reports distance in **metres** (e.g. `0.283 m`), not millimetres as the brief assumed. The percent formula was treating the metre value as if it were millimetres, so any reading registered as 100% full. Lambda now converts m→mm explicitly.

`tank_empty_mm` bumped from 200 to 250 based on Richard's tape-measure check of his Synchronika tank depth.

## Phase 9 — polish (compile-only, not yet flashed)

Done as a single commit since they're all small additions to the same lambda + sensor block, and untested polish stacks unverifiably until first flash.

- **Colour states**: percentage rendered in green ≥50%, amber 20–50%, red <20%, white-grey when sensor is offline (NaN).
- **REFILL warning**: when below 15%, the entire screen flashes red ↔ black at 1Hz with "REFILL" + percentage in the centre. Display update bumped from 1s to 500ms so the flash is visible.
- **Shots remaining**: template sensor reporting estimated double shots (default: 40 shots at 100% full, configurable via `shots_per_full_tank` substitution). Rendered below the percentage in small font.
- **Custom colour palette**: defined in `color:` block, used by both display lambda branches.
- **Strapping-pin warning fix**: removed `ignore_strapping_warning` from GPIO2 backlight — it isn't a strapping pin on ESP32-S3 (those are GPIO0/3/45/46), so adding the flag *errors* on 2025.5.2. The brief's gotcha #2 is for ESP32 classic.

Compile after polish: 7s, RAM 12.7%, Flash 49.1%.

Skipped Phase 9 polish items (with rationale):
- **Backlight idle dim** — no input source for "idle" detection on this build (touch is unused).
- **HA push notification** — needs Home Assistant–side config, not firmware.
- **LVGL arc gauge** — substantial display rewrite. Holding off until basic flash succeeds, so we have a known-good fallback.

## Phase 3 — first clean compile

- VL53L1X external component: brief's `kahrendt/esphome@vl53l1x` is dead (branch removed). Switched to `m5k10/vl53l1x_sensor` (last commit 2026-04-11, actively maintained).
- The fork's API differs from the brief: platform name is `vl53l1x_sensor` (not `vl53l1x`), and `distance_mode` enum is `SHORT|MEDIUM|LONG` (not `LOW|MEDIUM|HIGH` as the README of the fork claims). Using `SHORT` for our 30–200mm tank.
- Temporary placeholder pins `GPIO15`/`GPIO16` for SDA/SCL until Phase 2 wire identification — clearly marked in the YAML.
- First compile: 387s (downloading PlatformIO espressif32@5.4.0, Arduino framework, libs). Ended in a "FAILED" report from PlatformIO before output buffer exhaustion — likely buffer truncation, not a real failure.
- Second compile: 17s, `[SUCCESS]`, RAM 12.6%, Flash 48.8%. `firmware.factory.bin` built.

## Phase 1 — scaffolding

- Repo lives at `~/Documents/github/water-meter/` (deviation from brief, which proposed `~/projects/coffee-tank-sensor/`)
- ESPHome installed via `pipx` instead of Docker
  - **Why:** the brief assumed Plex/*arr were already containerised on this Mac Mini; they are not (Plex runs natively). With no existing Docker stack to match, `pipx` is lighter and gives direct USB access without container device-passthrough.
  - **How:** `python3 -m pip install --user pipx` then `pipx install esphome`
  - **Caveat:** system Python is 3.9.6 (Xcode's), which caps esphome at version 2025.5.2. If a later esphome feature is needed, install a newer Python via Homebrew/python.org and reinstall.
- Original brief preserved as `README.md` with Docker→pipx and path references rewritten in place
- Directory structure created: `firmware/`, `docs/`
- `.gitignore` covers `secrets.yaml`, `.esphome/`, build artefacts, macOS/IDE noise, Claude Code session state
- Starter `firmware/coffee-tank.yaml` written verbatim from brief §7 (GPIO placeholders for SDA/SCL still TBD in Phase 2)
- `firmware/secrets.yaml` written as template — Richard to fill in real WiFi credentials before first flash
