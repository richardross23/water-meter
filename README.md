# Coffee Tank Water Level Sensor

> **Project owner: Richard**
> **Hardware**: Waveshare ESP32-S3-Touch-LCD-1.28-B + PiicoDev VL53L1X laser ToF + Acaia Lunar BLE scale
> **Machine**: ECM Synchronika E61 paddle

The original build brief — what the project set out to be — is in [§1–§11 below](#1-project-context). This top section documents the current state and roadmap.

## Current capabilities

- **Round LVGL watch-face dial** showing water % (0–85%), `FULL` above the calibration cliff, `REFILL` at <15%
- **Calibrated piecewise** with sensor-MAX (wobble undershoots) at zero/+5cm/+10cm physical marks → 0/25/50%
- **Outlier-tolerant**: 31-sample buffer, NaN-aware, immune to footsteps/drawer slams (75th-percentile previously, MAX now)
- **Touchscreen** (CST816): tap to wake, double-tap full↔dim brightness, long-press 1.5 s to snooze REFILL warning 30 min
- **IMU backlight wake** (QMI8658, 50 Hz): screen-off after 5 min idle, wakes on any vibration ≥1 s sustained
- **BLE Acaia Lunar 2021** (Pyxis-protocol, custom-patched component): live weight + flow rate
- **Scale-driven shot detection**: weight rise > 0.1 g/sample → EXTRACTING; stable ≥5 s → DONE; <8 s discarded
- **IMU pump-vibration detection** (50 Hz, 100-sample sustain window): kitchen-noise tolerant, used for preinfusion timing
- **Display modes** auto-switch: water% (idle) → shot timer + live weight (during pour) → final stats (3 s) → back
- **BLE follows scale presence**: only paired while the Acaia is broadcasting; goes to sleep with it (preserves scale battery)
- **Web UI** at `http://coffee-tank.local/` for live tuning of every threshold without re-flashing
- **Mounted, calibrated**, end-to-end working on real shots

## Roadmap (next session)

- **Home Assistant integration**: native ESPHome integration — all entities auto-discover. Recipes, automation for low-water push notification, and dashboard cards in [`docs/home-assistant.md`](docs/home-assistant.md).
- **MQTT broker + receiver + live UI** in a separate repo. Wireframe + topic schemas + Mosquitto compose recipe in [`docs/mqtt-architecture.md`](docs/mqtt-architecture.md). The firmware-side patch — `mqtt:` block + publish actions on shot start/end — is pre-written in [`docs/mqtt-firmware-patch.md`](docs/mqtt-firmware-patch.md), ready to apply once the broker is reachable.
- **3D-printed magnetic bracket** to replace blue-tack mount. Sensor will move; calibration anchors will need re-tuning (web UI numbers, no re-flash needed).
- **Soldering** the Wago-clamped harness into permanent splices (optional — the Wagos are rated for permanent home wiring and aren't going anywhere).

## Memory & headroom

After streamlining (2026-04-26): RAM 19.1%, Flash 86.3%. Adding MQTT will put us around 88% — comfortable.

## Quick reference for working on this

- **Repo lives at** `~/Documents/github/water-meter/` (deviation from original brief — see [§5](#5-repo-structure-to-create-in-phase-1)).
- **ESPHome via pipx** not Docker (deviation from brief — see [CHANGELOG.md](CHANGELOG.md) Phase 1).
- **Build/flash**: `esphome run firmware/coffee-tank.yaml --device coffee-tank.local`
- **Live logs**: `esphome logs firmware/coffee-tank.yaml --device coffee-tank.local`
- **Web UI**: `http://coffee-tank.local/` (live values + threshold sliders)
- **Lunar MAC** is hard-coded in [`firmware/coffee-tank.yaml`](firmware/coffee-tank.yaml) `acaia_mac` substitution; Lunar 2021 model only.

---

> **Original brief follows below for historical context.** Most of the original Phase plan is complete; deviations are noted in `CHANGELOG.md`.

# Coffee Tank Water Level Sensor — Build Brief

## 1. Project context

We are building a small, finished-looking water level monitor for an ECM Synchronika espresso machine. A laser ToF sensor reads the distance from the tank lid down to the water surface; an ESP32-S3 with a round 1.28" colour LCD displays the percentage. The display sits on the front of the machine via magnet; the sensor sits inside the tank lid.

The whole thing runs ESPHome and is powered by a single USB-C cable to a nearby charger.

This is a personal project on a Saturday-evening timeline, not production. Quality bar: works reliably, looks good on the machine, code is checked into a git repo so it can be rebuilt or tweaked later.

## 2. Division of labour

**Claude Code does:**
- All software: ESPHome installation, YAML authoring, firmware compilation and flashing, log analysis, debugging
- Repo setup, git commits, documentation as we progress
- Web research when something doesn't work
- Iterating on display layout and gauge design

**Richard does (physical, non-software tasks):**
- Identifies the SH1.0 cable wire colours (Phase 2 — needs eyes on the PCB silkscreen + multimeter)
- Hand-joins wires for bench test (Phase 4)
- Solders the permanent splices once bench test passes (Phase 6)
- Mounts the sensor inside the tank lid (Phase 7)
- Measures empty/full tank distances for calibration (Phase 8)

**Hand-off pattern:** Claude Code writes/flashes/tests, then asks Richard for a physical action or measurement, waits for the result, continues.

## 3. Hardware inventory (already purchased)

| Item | Notes |
|---|---|
| Waveshare ESP32-S3-Touch-LCD-1.28-B | ESP32-S3, 240×240 round LCD (GC9A01A driver), CNC aluminium case, USB-C, includes 12-pin SH1.0 cable |
| PiicoDev VL53L1X Laser Distance Sensor (CE07741) | I²C, address 0x29, 3.3V only (NOT 5V — would damage the sensor), 30mm–4000mm range |
| 2× PiicoDev 500mm cables | One end will be cut and joined to the SH1.0 cable. Wire colours: Red=V+, Black=GND, Blue=SDA, Yellow=SCL |
| Soldering iron, lead-free solder, 2mm heat-shrink | Richard will use these for permanent joins after bench test passes |

## 4. Target machine environment

- Mac Mini M1, headless, always-on
- ESPHome is installed via `pipx` (isolated Python venv at `~/.local/pipx/venvs/esphome`) — `esphome` CLI lives at `~/.local/bin/esphome`
- USB-C from the Waveshare board will plug into the Mac Mini for initial flashing
- Likely needs the CH34x USB serial driver on macOS — install if flashing fails

> **Deviation from original brief:** the brief specified Docker because it assumed Plex/*arr were already running in Docker. They are not (Plex runs natively). With no existing Docker stack to match, `pipx` is the lighter and simpler choice for a single Python CLI tool. See `CHANGELOG.md`.

## 5. Repo structure (to create in Phase 1)

Repo lives at `~/Documents/github/water-meter/` (i.e. this directory).

```
~/Documents/github/water-meter/
├── README.md                  # this file (the build brief, kept as living doc)
├── .gitignore                 # ignore secrets.yaml and build artefacts
├── firmware/
│   ├── coffee-tank.yaml       # main ESPHome config
│   └── secrets.yaml           # WiFi creds (gitignored)
├── docs/
│   ├── pinout.md              # filled in after Phase 2
│   └── calibration.md         # filled in after Phase 8
└── CHANGELOG.md               # log progress per phase
```

Init as a git repo. Commit after every phase passes.

## 6. Hardware reference

### Waveshare ESP32-S3-Touch-LCD-1.28 — onboard pin assignments

These are fixed by the PCB and are NOT user-configurable.

| Function | GPIO | Notes |
|---|---|---|
| Display SPI MOSI | GPIO11 | |
| Display SPI MISO | GPIO12 | unused |
| Display SPI CLK | GPIO10 | |
| Display CS | GPIO9 | |
| Display DC | GPIO8 | |
| Display RST | GPIO14 | |
| Display Backlight (PWM) | GPIO2 | strapping pin warning is expected — ignore |
| Internal I²C SDA | GPIO6 | shared with onboard touch chip + QMI8658 IMU |
| Internal I²C SCL | GPIO7 | same bus |
| Touch INT | GPIO5 | unused for this project |
| Touch RST | GPIO13 | unused for this project |

### SH1.0 12-pin connector — TO BE IDENTIFIED IN PHASE 2

The 12-pin cable exposes 6 GPIOs plus power and ground. The exact wire colour ↔ signal mapping is not standardised across Waveshare batches and must be identified by Richard in Phase 2 with a multimeter against the PCB silkscreen.

We need to identify these four wires:
- **3V3** (the regulated 3.3V rail — NOT the 5V/VBUS pin)
- **GND**
- One free GPIO to use as **external I²C SDA**
- One free GPIO to use as **external I²C SCL**

Avoid using GPIO6 or GPIO7 for the external sensor — those are tied to the internal I²C bus. Any of the other broken-out GPIOs are fine.

### VL53L1X sensor

- I²C address: 0x29 (default)
- Voltage: 3.3V (max 3.5V — never 5V)
- ESPHome support: NOT in mainline. Use external component (see below).

## 7. Starting YAML

The community has a working ESPHome config for the display portion of this exact board. Below is a starter YAML extending it with the I²C sensor and a basic text display. Save as `firmware/coffee-tank.yaml`.

```yaml
substitutions:
  devicename: coffee-tank
  friendname: Coffee Tank
  # PHASE 2: substitute the GPIOs Richard identifies on the SH1.0 cable
  sda_pin: GPIOXX  # CHANGE
  scl_pin: GPIOYY  # CHANGE
  # PHASE 8: fill in after measurement (mm from sensor face to water surface)
  tank_empty_mm: "200"
  tank_full_mm: "30"

esphome:
  name: $devicename
  friendly_name: $friendname

esp32:
  board: esp32-s3-devkitc-1
  framework:
    type: arduino

logger:
api:
ota:
  - platform: esphome

wifi:
  ssid: !secret wifi_ssid
  password: !secret wifi_password
  ap:
    ssid: "Coffee-Tank-Fallback"

captive_portal:

# Two I²C buses: internal (touch + IMU, unused) and external (sensor)
i2c:
  - id: bus_internal
    sda: GPIO6
    scl: GPIO7
    scan: false

  - id: bus_external
    sda: $sda_pin
    scl: $scl_pin
    scan: true
    frequency: 100kHz

spi:
  mosi_pin: GPIO11
  miso_pin: GPIO12
  clk_pin: GPIO10

output:
  - platform: ledc
    pin: GPIO2
    id: backlight_pwm

light:
  - platform: monochromatic
    output: backlight_pwm
    name: "Display Backlight"
    id: back_light
    restore_mode: ALWAYS_ON

display:
  - platform: ili9xxx
    model: GC9A01A
    dc_pin: GPIO8
    reset_pin: GPIO14
    cs_pin: GPIO9
    invert_colors: true
    dimensions:
      height: 240
      width: 240
    rotation: 0
    color_order: BGR
    update_interval: 1s
    lambda: |-
      auto pct = id(tank_pct).state;
      it.printf(120, 90, id(font_label), TextAlign::CENTER, "Water");
      if (isnan(pct)) {
        it.printf(120, 130, id(font_big), TextAlign::CENTER, "--%%");
      } else {
        it.printf(120, 130, id(font_big), TextAlign::CENTER, "%.0f%%", pct);
      }

font:
  - file: "gfonts://Roboto"
    id: font_big
    size: 48
  - file: "gfonts://Roboto"
    id: font_label
    size: 22

# VL53L1X is not in mainline ESPHome — use external component
# If kahrendt's fork doesn't compile, search GitHub for active forks
external_components:
  - source: github://kahrendt/esphome@vl53l1x
    components: [vl53l1x]

sensor:
  - platform: vl53l1x
    i2c_id: bus_external
    address: 0x29
    name: "Tank Distance"
    id: tank_distance
    update_interval: 5s
    long_range: false

  - platform: template
    name: "Tank Percent Full"
    id: tank_pct
    unit_of_measurement: "%"
    update_interval: 5s
    lambda: |-
      float empty = $tank_empty_mm;
      float full = $tank_full_mm;
      float dist = id(tank_distance).state;
      if (isnan(dist)) return NAN;
      float pct = 100.0f * (empty - dist) / (empty - full);
      if (pct < 0) pct = 0;
      if (pct > 100) pct = 100;
      return pct;
```

`firmware/secrets.yaml` (gitignored):

```yaml
wifi_ssid: "..."
wifi_password: "..."
```

## 8. Phased build plan

### Phase 1 — Environment & repo setup
**Owner: Claude Code**

1. Use `~/Documents/github/water-meter/` as the repo root and `git init` here
2. Write `.gitignore` (ignore `secrets.yaml`, `.esphome/`, `__pycache__`, etc.)
3. Install `pipx` to user site (no Homebrew required):
   ```bash
   python3 -m pip install --user pipx
   ```
4. Install ESPHome via pipx and verify:
   ```bash
   pipx install esphome
   esphome version
   ```
   `~/.local/bin` must be on `PATH` (pipx will warn if not — `pipx ensurepath` adds it).
5. Save the starter YAML and secrets template under `firmware/`
6. Ask Richard for his WiFi SSID and password, write them to `firmware/secrets.yaml`
7. Commit Phase 1: "scaffolding"

**Checkpoint:** repo exists, `esphome version` works, secrets in place.

### Phase 2 — Wire identification
**Owner: Richard (physical task)**

Claude Code asks Richard to:
1. Plug the 12-pin SH1.0 cable into the Waveshare board
2. With a multimeter set to continuity, identify which wire colour maps to:
   - 3V3 (the 3.3V rail — NOT the 5V/VBUS pin)
   - GND
   - Two free GPIOs (anything other than GPIO6/7) — note the GPIO numbers
3. Report back: "3.3V is [colour], GND is [colour], I'll use GPIO[X] for SDA on the [colour] wire and GPIO[Y] for SCL on the [colour] wire."

Claude Code then:
4. Updates `firmware/coffee-tank.yaml` with the chosen GPIO numbers
5. Writes `docs/pinout.md` documenting the cable mapping
6. Commits Phase 2: "pinout identified"

**Checkpoint:** pinout documented, YAML updated.

### Phase 3 — Compile-only test
**Owner: Claude Code**

Before any flashing, verify the YAML compiles cleanly:

```bash
cd ~/Documents/github/water-meter
esphome compile firmware/coffee-tank.yaml
```

Likely failure modes:
- `external_components` URL doesn't resolve — search for an alternative VL53L1X fork
- Font download fails — switch to a local font file
- Strapping pin warning on GPIO2 — expected, ignore

Commit Phase 3 once compile succeeds: "first clean compile"

### Phase 4 — Bench test wiring & first flash
**Owner: Richard (wiring), Claude Code (flashing)**

Richard:
1. Cuts one PiicoDev cable ~50mm from the plug (sensor end stays intact)
2. Strips the 4 wires
3. Snips the 8 unused wires from the SH1.0 cable; strips the 4 needed wires
4. Twists matching pairs by hand, wraps each in electrical tape (3V3↔Red, GND↔Black, SDA↔Blue, SCL↔Yellow)
5. Plugs PiicoDev plug into the VL53L1X sensor
6. Plugs Waveshare board USB-C into the Mac Mini

Claude Code:

7. Runs:
   ```bash
   cd ~/Documents/github/water-meter
   ls /dev/cu.*                       # find the board's serial device
   esphome run firmware/coffee-tank.yaml --device /dev/cu.usbmodemXXXX
   ```
   (Replace `XXXX` with the actual suffix that appears under `/dev/cu.*` once the Waveshare board is plugged in.)
8. Watches log output for:
   - WiFi connection success
   - I²C scan finding 0x29
   - Display turning on (Richard confirms visually)
9. If sensor isn't found, asks Richard to check temporary wire joins and polarity
10. If flash fails on macOS, check for the CH34x driver: prompt Richard to install from Waveshare/WCH website if needed

**Checkpoint:** Display shows "Water" + a percentage figure that changes when Richard waves a hand under the sensor.

Commit Phase 4: "bench test passes"

### Phase 5 — Tune & polish on bench
**Owner: Claude Code**

While still on the bench (no permanent soldering yet):
1. If display orientation is wrong, iterate `rotation:` value (0/90/180/270)
2. If colours look weird, swap `color_order: BGR` to `RGB`
3. Confirm OTA works — make a tiny YAML change, flash it OTA over WiFi, confirm it took
4. Test sensor stability over a 5-minute window — log distance readings, check for jitter

Commit Phase 5: "bench tuning complete"

### Phase 6 — Permanent solder joins
**Owner: Richard (solder), Claude Code (verification)**

Richard:
1. Untwists the temporary hand-joins
2. Solders each pair using a Western Union splice technique with 2mm heat-shrink (4 joints total)
3. Visually inspects each joint — wants shiny, smooth solder, not dull blob
4. Plugs USB-C back in

Claude Code:
5. Pulls live logs and confirms sensor is still reading correctly (no jitter or NaN values)

Commit Phase 6: "permanent wiring"

### Phase 7 — Mount on the machine
**Owner: Richard (physical), Claude Code (waits)**

Richard:
1. Sticks the sensor to the underside of the tank lid with foam tape, perpendicular, line-of-sight to water
2. Sticks magnetic mount on Waveshare CNC case, attaches to machine front
3. Routes USB-C to charger
4. Reports back when mounted

### Phase 8 — Tank calibration
**Owner: Richard (measurements), Claude Code (config update)**

Richard:
1. Empties the tank to absolute minimum acceptable level
2. Reports the live "Tank Distance" reading from the ESPHome logs (Claude Code can `tail` the logs)
3. Fills the tank to normal-full level
4. Reports that distance reading

Claude Code:
5. Updates `tank_empty_mm` and `tank_full_mm` substitutions in the YAML
6. Flashes OTA
7. Verifies "Tank Percent Full" reads ~100% when full and ~0% when at the empty level
8. Writes `docs/calibration.md` with the measured values
9. Commits Phase 8: "calibrated"

### Phase 9 — Polish (defer or do now, Richard's call)
**Owner: Claude Code, with Richard guidance on aesthetics**

Optional improvements, do as separate small commits:

- **LVGL arc gauge** instead of plain text — colour fills 0–100°, label in centre. Adds maybe 60 lines of YAML. Reference: ESPHome LVGL component docs.
- **Colour shifts** — green when >50%, amber 20–50%, red <20%
- **REFILL warning** — full-screen red flash + "REFILL" text below 15%
- **Backlight idle dim** — full brightness on tap, dim to 20% after 5 minutes idle, off after 30 minutes
- **Home Assistant integration** — push notification to Richard's phone when below 15%
- **Shots remaining estimate** — assume ~50ml per double shot, calculate from percentage

Each polish item lands as its own commit with a short note in CHANGELOG.md.

## 9. Known gotchas

1. **VL53L1X external component**: The `kahrendt/esphome@vl53l1x` fork may be stale. If compile fails, search GitHub for active forks. The protocol is well-known so multiple working forks exist.
2. **Strapping pin warning on GPIO2**: ESPHome will warn that GPIO2 is a strapping pin. Ignore — the Waveshare PCB hardwires the backlight there. Add `ignore_strapping_warning: true` to silence.
3. **CH34x USB driver on macOS**: Without it, flashing appears to succeed but doesn't actually write. WCH website has the macOS driver.
4. **Power**: Use the 3.3V wire from the SH1.0 cable, NOT 5V/VBUS. The PiicoDev VL53L1X is 3.3V max.
5. **I²C bus separation**: Internal bus (GPIO6/7) is for the touch chip + IMU. Don't try to add the sensor there — those GPIOs aren't on the SH1.0 cable anyway. External bus uses two of the broken-out GPIOs.
6. **Sensor mount geometry**: Must point dead vertical down at water. Off-axis = laser bounces off tank wall = wrong reading. The lid material must not block the laser — cut a 10mm hole if needed.
7. **Tank dead zone**: VL53L1X minimum range is ~30mm. Mount the sensor 30mm above max water level so it doesn't read into the dead zone when full.

## 10. Key references

- Waveshare board wiki: https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28
- Working ESPHome config (display only): https://community.home-assistant.io/t/finally-got-waveshare-waveshare-esp32-s3-development-board-1-28inch-lcd-working/844158
- PiicoDev VL53L1X product page: https://core-electronics.com.au/piicodev-laser-distance-sensor-vl53l1x.html
- VL53L1X datasheet: https://www.st.com/resource/en/datasheet/vl53l1x.pdf
- ESPHome ili9xxx component: https://esphome.io/components/display/ili9xxx.html
- ESPHome external_components: https://esphome.io/components/external_components.html
- ESPHome LVGL component (for Phase 9): https://esphome.io/components/lvgl/

## 11. Definition of done

The project is "done" (Phase 8 complete) when:
- Display sits on the front of the Synchronika via magnet, USB-C powered
- Sensor sits in the tank lid, line-of-sight to water
- Display shows current water percentage, updating every 5 seconds
- Reads ~100% when full, ~0% when at refill threshold
- Wiring is permanent (no taped joints), neat, doesn't interfere with cup warmer tray
- Repo is committed and pushed to a remote (GitHub) so it can be rebuilt
- `docs/pinout.md` and `docs/calibration.md` are filled in
- README.md (this brief) is in the repo root

Phase 9 polish is bonus, do as time permits.
