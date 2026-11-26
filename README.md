# Coffee Tank

A water-level meter and espresso telemetry device for an ECM Synchronika
(or any espresso machine with a removable water tank). Sits on or near
the machine, shows tank percentage on a round LCD watch face, and — if
paired with an Acaia Lunar 2021 — captures every shot's weight, time,
and flow rate, publishing them to MQTT for live and historical graphing.

> Status: built, working, daily-driven on a Synchronika E61.
> Pre-1.0; expect rough edges.

![Device on the espresso machine](docs/screenshots/hero.jpg)
<!-- Hero shot: device mounted next to the Synchronika, dial showing
     tank %. Replace with real photo. -->

## Screenshots

| | |
|---|---|
| ![Shot in progress](docs/screenshots/dial-extracting.jpg) | ![Diagnostics page](docs/screenshots/dial-diagnostics.jpg) |
| Mid-shot — weight + elapsed + flow on the same face | Diagnostics page — connectivity + sensor health |
| ![Web UI tank panel](docs/screenshots/web-tank.png) | ![Web UI pump tuning](docs/screenshots/web-pump.png) |
| Web UI — tank calibration + capture buttons | Web UI — pump detection + Calibrate Pump |

Every shot lands on a companion dashboard for live + historical analysis:

![Dashboard chart](docs/screenshots/dashboard-shot.png)

<!-- All screenshot files live in docs/screenshots/. Drop new images
     in with these filenames and they'll show up here. JPEGs for
     phone-camera photos of the device, PNGs for browser screenshots
     of the web UI / dashboard. The hero image at the top of this
     README also serves as the "idle dial" view. -->

## What it does

- **Tank dial.** Round 240×240 LCD shows water % via a smooth Apple-watch
  arc in Inter typography. Bands shift colour from green → amber → orange
  → red as level drops. Below 15 % the dial says `REFILL`. At full it
  just says `FULL`.
- **Status icon row.** Four Material Symbols glyphs across the top —
  WiFi, MQTT broker, external sensors (LIS3DH + ultrasonic), scale
  (Bluetooth) — coloured by state (green = healthy, blue = scale
  actively transmitting, amber = stale, red = failed, gray = not seen).
  At-a-glance health check.
- **Live shot tracking.** When the espresso machine pump fires (LIS3DH
  envelope detection) and weight rises in espresso range, it auto-detects
  a shot start, displays grams + elapsed seconds + flow rate during the
  pour, holds the final reading for 60 s after (with average flow), and
  discards anything that looks like a cup placement or a tare bump. The
  Acaia's `on_tare` event aborts cleanly mid-shot.
- **Shot-progress arc.** During a shot the dial repurposes from tank-%
  to weight-progress on a 0–50 g scale (40 g target = 80 % fill = the
  amber band). Glance at the dial, see how close you are to target.
- **Diagnostics page.** Swipe left from the dial to a text-only page
  with WiFi RSSI, IP, MQTT state, raw tank distance, scale weight + age,
  uptime, free heap, last reset reason. JetBrains Mono font.
- **Actions page.** Swipe again to recovery controls — Reconnect BLE
  button (toggles `lunar_ble` enable, fixes a stuck-on-amber bluetooth
  dot without a full reboot) and Restart button. Status feedback while
  actions run.
- **Auto-wake.** Display sleeps after 5 min of no activity; wakes on
  finger tap, vibration (on-board QMI8658 IMU Wake-on-Motion via INT1),
  or when the Acaia advertises (i.e. you turn the scale on).
- **MQTT telemetry.** Every shot publishes start / per-sample / end JSON
  to a local Mosquitto broker. A separate repo renders the live curve
  in a browser and stores per-shot history.
- **Web UI.** Live state, threshold tuning, reset-reason monitoring at
  the device's IP — no mDNS, no reflash needed for routine tuning.

## Hardware

| Item | Why |
|---|---|
| ESP32-S3R2 board with round 1.28" GC9A01A LCD + CST816 touch + QMI8658 IMU (e.g. [Waveshare ESP32-S3-Touch-LCD-1.28-B](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28-B)) | The dial, the touch surface, the wake-on-motion sensor. The YAML targets generic `esp32-s3-devkitc-1` so any S3R2 board with the same peripherals should flash. |
| [3.3 V Ultrasonic Distance Sensor (bare RCWL-9610)](https://core-electronics.com.au/33v-ultrasonic-distance-sensor.html) | 30 mm – 4 m range; reads water surface through the tank lid. Replaced an earlier VL53L1X laser — see [`CHANGELOG.md`](CHANGELOG.md). Ships in HC-SR04 mode; you bridge the I²C-mode pads with solder and hand-wire the SH1.0 cable to the header. Procedure in [`docs/pinout.md`](docs/pinout.md). |
| [PiicoDev Motion Sensor LIS3DH](https://core-electronics.com.au/piicodev-3-axis-accelerometer-lis3dh.html) *(optional, for pump detection)* | External accelerometer mounted near the machine's pump. Hardware-filtered to pump-vibration frequencies so the firmware sees clean pump-on/pump-off events without any signal processing on its hot path. **Alternative:** the on-board QMI8658 IMU could substitute if the device itself is mounted on the machine (magnetically, 3D-printed bracket, etc.) — see [`docs/alternative-hardware.md`](docs/alternative-hardware.md). Not yet implemented; PR welcome. |

> **A note on the PiicoDev RCWL-9610 variant.** Core Electronics also
> sells a [PiicoDev-branded version](https://core-electronics.com.au/piicodev-ultrasonic-rangefinder.html)
> of the same chip. It saves the soldering work but mounts its
> transducer at 90° to the PCB, which makes it impossible to aim
> downward at a water surface from a flat tank lid. **Don't buy that
> one for this project.** The bare module is the right shape.
| Acaia Lunar 2021 *(optional)* | BLE scale; enables shot tracking |
| 12-pin SH1.0 cable + PiicoDev daisy-chain cables | Joins the external sensors to the board's external I²C bus |
| USB-C power supply | 5 V / 1 A is plenty |

The on-board QMI8658 INT1 line is wired to **GPIO4** on the Waveshare
board (per the schematic), enabling Wake-on-Motion mode — the IMU
watches itself in silicon at low power and only fires the GPIO on motion
above 50 mg. Zero I²C polling during steady-state.

## Pick the build that matches your hardware

The firmware is composed from modular packages in `firmware/packages/`,
and `firmware/examples/` has top-level YAMLs for common hardware
combinations. Each example tells you exactly which sensors it expects.

| Example | What it does | Hardware |
|---------|--------------|----------|
| `firmware/coffee-tank.yaml` | Full espresso telemetry (default) — tank %, pump detection, shot tracking, raw archive, espresso UI on round LCD | Waveshare ESP32-S3-Touch-LCD-1.28-B + RCWL-9610 + LIS3DH + Acaia Lunar |
| `firmware/examples/water-tank-headless.yaml` | Just water-level monitor over MQTT/HTTP. ~750 KB smaller binary, no display, no BLE. | Any ESP32 + RCWL-9610 |

See [`firmware/packages/README.md`](firmware/packages/README.md) for
the full list of packages and what each contributes. Make your own
example YAML by copying the closest one and adjusting the `packages:`
list.

## Quick start

### Prerequisites

| | |
|---|---|
| **Python 3.9+** | ESPHome runs on it. `python3 --version` to check. |
| **ESPHome 2025.5.2** | Required — older versions don't support `web_server.sorting_groups`, `mode: slider` on number entities, or some of the LVGL features used here, and 2026.4 or later don't build yet (see the 2026-11-26 entry in [CHANGELOG.md](CHANGELOG.md)). `pipx install esphome==2025.5.2`. |
| **USB-to-serial driver** | Waveshare ESP32-S3-Touch-LCD-1.28-B uses a CH343P chip. macOS auto-detects (look for `/dev/cu.usbmodem*`). Windows: install the [WCH CH343 driver](https://www.wch-ic.com/downloads/CH343SER_ZIP.html). Linux: kernel 5.9+ has it built in. |
| **Linux serial port group** | Linux only: `sudo usermod -aG dialout $USER` then **log out and back in** so the new group membership takes effect. Without this, `esphome run` fails with "Permission denied: '/dev/ttyUSB0'" or similar. |
| **Decent USB-C power supply** | The whole stack (LCD backlight + WiFi + BLE + LIS3DH + RCWL + ESP-S3) draws up to ~500 mA peak. A wall-wart marked 5 V / 1 A is fine. Junky 5 V / 500 mA supplies cause brownout reboot loops that look like firmware bugs but aren't. |
| **MQTT broker** *(optional)* | Mosquitto on the LAN if you want telemetry. Drop the `mqtt: !include packages/mqtt.yaml` line in your top-level YAML to skip. |
| **Home Assistant** *(optional)* | The device exposes a native ESPHome API. HA auto-discovers it. See [`docs/home-assistant.md`](docs/home-assistant.md). |

### Steps

```sh
git clone https://github.com/richardross23/water-meter.git
cd water-meter

# 1. Configure secrets — WiFi SSID + password + (optional) MQTT
#    broker IP. The example file has comments explaining each entry,
#    including the 2.4 GHz-only constraint on ESP32-S3.
cp firmware/secrets.yaml.example firmware/secrets.yaml
$EDITOR firmware/secrets.yaml

# 2. (Coffee-tank build only) set your Acaia's MAC address in
#    firmware/coffee-tank.yaml — substitution `acaia_mac` near the
#    top, find it via device logs once your Lunar is on.

# 3. Plug in via USB. macOS:
ls /dev/cu.usbmodem*
#    → /dev/cu.usbmodem5B5E1334771   (yours will differ)

# 4. First flash MUST be over USB (bootloader + custom partition
#    table land). Subsequent updates can go OTA.
esphome run firmware/coffee-tank.yaml --device /dev/cu.usbmodem<XXX>

# 5. Watch logs — you'll see WiFi connect, MQTT connect, then the
#    device IP. mDNS is disabled to save flash; bookmark the IP
#    or set a router-side DHCP reservation.

# 6. Reach the web UI:
open http://192.168.X.Y/
```

For headless water-tank only (no LCD, any ESP32 + RCWL-9610):

```sh
# 1. Set board variant + I²C pins in examples/water-tank-headless.yaml
#    if your board differs from the default esp32-s3-devkitc-1.
# 2. Flash:
esphome run firmware/examples/water-tank-headless.yaml --device /dev/cu.usbmodem<XXX>
```

After first boot, calibrate the tank — see the [Hardware
assembly](#hardware-assembly--ultrasonic-sensor) section below or
[`docs/calibration.md`](docs/calibration.md) for full detail.

### Things to know before you flash

**Triple-check WiFi credentials in `secrets.yaml`.** If the device boots
with bad creds, it can't connect to the network — and OTA needs the
network — so recovery means another USB session to reflash with the
fixed `secrets.yaml`. Cheap to avoid, mildly annoying to recover from.
Keep the USB cable handy until you've confirmed the device shows up at
its expected IP.

**Custom partition table requires USB the first time.** This firmware
ships a custom `partitions.csv` (8 MB flash split into two 1.94 MB OTA
slots + a 4 MB raw-shot archive partition). The bootloader writes the
partition table on full USB flash; OTA only updates the app slot. If
you fork and change `partitions.csv`, you must USB-flash again — OTA
won't pick up the new layout.

**The vendored components are real source.** `firmware/components/`
contains patched copies of [open-lcc/esphome-acaia-component][acaia]
and [dala318/esphome-qmi8658][qmi]. They're not pulled from a registry;
forks must keep these directories or replace with upstream + their own
patches.

[acaia]: https://github.com/open-lcc/esphome-acaia-component
[qmi]: https://github.com/dala318/esphome-qmi8658

**Advanced — recovery-friendly first-boot for forks.** ESPHome supports
a fallback AP mode when primary WiFi fails (`wifi: { ap: { ssid: ..., password: ... } }`)
and an Improv-over-Serial first-time provisioning flow. Neither is
enabled in this firmware by default — the maintainer's deployment
doesn't need them — but they're worth considering for any fork
distributing flashed devices to non-technical users. See the
[ESPHome WiFi docs](https://esphome.io/components/wifi.html#fallback-hotspot).

## Hardware assembly — ultrasonic sensor

Getting the RCWL-9610 onto the bus and physically mounted took the most
fiddly bench time on this build. ESPHome doesn't ship a stock driver
for it (or PiicoDev's variant), so the chip won't "just appear" as a
sensor entity even when it's on the I²C bus — you need the custom
polling state machine that `tank_ultrasonic.yaml` provides. Include
that package in your top-level YAML, or fork it and adapt for a
different ultrasonic chip.

### 1. Source the sensor

[3.3 V Ultrasonic Distance Sensor](https://core-electronics.com.au/33v-ultrasonic-distance-sensor.html)
from Core Electronics — bare RCWL-9610 module that mounts flat,
which is what you need to aim the transducer down at a water surface.
Avoid the PiicoDev-branded variant (see Hardware section above for
why).

> **Buy at least one spare.** SH1.0 cables are easy to break and the
> chip itself is cheap. I keep two on the bench.

### 2. Bridge the I²C-mode pads + wire to bus_external

The bare module ships in HC-SR04 (TRIG/ECHO) mode. Bridge the two
I²C-mode solder pads on the underside, then hand-wire the SH1.0 cable
to the four-pin header. Full procedure with wire-colour map, the
"two reds are not interchangeable" warning, and the chip-side
pad-locations is in [`docs/pinout.md`](docs/pinout.md). **Read it
before you crimp anything.**

Default I²C pins on the Waveshare board are SDA = GPIO15, SCL = GPIO16.
For other ESP32 boards, override the substitutions in your top-level
YAML:

```yaml
substitutions:
  sda_pin: GPIO21    # whatever your board uses
  scl_pin: GPIO22
```

### 3. Mount it physically

The sensor reads distance from itself to the **water surface** by
ultrasonic time-of-flight. Mounting requirements:

- **Above the tank, pointing straight down** at the water. Off-axis
  mounting throws the ping into the tank wall and gives spurious long
  readings.
- **Sensor face ≥ 30 mm above the highest expected water level.** The
  RCWL-9610's acoustic dead zone is ~30 mm; closer than that returns
  noise/NaN. The firmware handles the dead zone (flips to FULL after
  sustained no-signal), but you lose granularity for the top ~2 cm.
- **Through the tank lid is fine** — drill a 16 mm hole, slot the
  sensor through, secure with foam tape or a 3D-printed bracket.
- **Avoid right above the inlet/outlet** — turbulence at refill or
  during pump-on will read as noise.

![Sensor mounted under the tank lid](docs/screenshots/sensor-mount.jpg)

> Maintainer's actual mount: RCWL-9610 (the green PCB with the two
> transducer eyes) attached to the underside of the Synchronika's
> tank lid with foam tape, transducer facing down toward the water.
> The smaller blue board to its left is a leftover VL53L1X laser
> from an earlier iteration — still powered (green LED) but no
> longer read by the firmware (see [`CHANGELOG.md`](CHANGELOG.md)).
> Cable is the spliced SH1.0 from the Waveshare board's external
> bus connector.

### 4. Verify on the bus

Plug in via USB, flash the firmware, watch the logs. Look for the I²C
scan output:

```
[I][i2c.arduino:096]: Results from i2c bus scan:
[I][i2c.arduino:102]: Found i2c device at address 0x57   ← RCWL-9610
[I][i2c.arduino:102]: Found i2c device at address 0x19   ← LIS3DH (if present)
```

If 0x57 isn't there, double-check SDA/SCL aren't swapped, the sensor
has 3V3 (not 5V), and the SH1.0 connector is fully seated.

### 5. Calibrate via the web UI

The firmware exposes two-point linear calibration as runtime number
entities + capture buttons. No YAML edit / reflash needed:

1. Empty the tank to your "0 %" mark (e.g. just above the refill
   cutout).
2. In the web UI, scroll to the **Tank** group and press **Calibrate
   Tank: Empty**. The current sensor reading is captured into
   `Tank Cal — Empty (mm)`.
3. Mark the geometric mid-point between brim and your empty mark on
   the tank wall (a strip of tape works). Fill to that mark.
4. Press **Calibrate Tank: 50%**. Reading captured.
5. Done. The dial now reads 0 %–100 % linearly.

Initial values (`tank_d_empty: 184`, `tank_d_brim: 6`) are the
maintainer's Synchronika anchors — if you have a Synchronika tank with
the sensor on the lid, the dial does something sensible from first
boot. Your calibration overrides them via `restore_value: true`.

Full algorithm explanation (median filter + trust gate +
all-NaN-flips-to-FULL) in [`docs/calibration.md`](docs/calibration.md).

## Troubleshooting

| Symptom | Likely cause / fix |
|---------|--------------------|
| **Device not visible on the network** | (1) WiFi creds wrong → check `secrets.yaml`. (2) Watch USB serial logs (`esphome logs firmware/coffee-tank.yaml`) for connect failures. (3) WiFi networks > 2.4 GHz only — ESP32-S3 doesn't do 5 GHz. |
| **Web UI not loading at the device IP** | (1) Device hasn't finished booting (~10 s). (2) Wrong IP — mDNS is disabled, check your router's DHCP table. (3) Browser cached old version after the OTA — Cmd+Shift+R / Ctrl+Shift+R for a hard reload. |
| **I²C scan doesn't show 0x57 (RCWL)** | (1) SDA/SCL swapped at the sensor end. (2) Sensor on 5 V instead of 3.3 V (chip dead — replace, can't recover). (3) SH1.0 connector not fully seated. (4) Cable cut/crushed. |
| **Tank reads NaN constantly** | (1) Sensor ≥ 30 mm from water surface? (2) Surface calm? (Refill turbulence kills readings for ~10 s.) (3) Run with `logger.level: DEBUG` in `core.yaml` and watch for `tank` lines. |
| **MQTT not connecting** | (1) `mqtt_broker` in `secrets.yaml` is the broker's IP, not hostname. (2) Broker is up and listening on 1883 (`mosquitto_sub -h <ip> -t '#' -v` from another box). (3) For fully-offline builds, drop the `mqtt: !include packages/mqtt.yaml` line. |
| **Acaia not pairing** | (1) `acaia_mac` substitution matches your scale's actual MAC (find it in serial logs once the scale is on: `Found device XX:XX:XX:XX:XX:XX ... name='LUNAR-XXXXXX'`). (2) Scale is on (it auto-sleeps; tap the button). (3) BLE adapter healthy — try the **Reconnect BLE** action page button. |
| **Pump detection mis-firing on kitchen noise** | The firmware uses a 3 s sustain + Acaia-paired gate to filter most kitchen footsteps. If you're still seeing false triggers, raise `Pump Threshold` slightly via the web UI; it persists across reboots. |
| **Watchdog reboots after pulling shots** | Should not happen on the current build. If it does, MQTT raw-archive is the usual culprit — check `_full.yaml` for the `pump_persistence` section and either disable temporarily or report a bug. |

## Documentation

| | |
|---|---|
| [`docs/calibration.md`](docs/calibration.md) | Tank calibration procedure (sensor distance → water %) |
| [`docs/pinout.md`](docs/pinout.md) | Cable wiring + GPIO assignments + RCWL-9610 sensor build (pad-bridging + soldering) |
| [`docs/alternative-hardware.md`](docs/alternative-hardware.md) | Using the on-board QMI8658 instead of an external LIS3DH for pump detection (3D-printed mount option) |
| [`docs/home-assistant.md`](docs/home-assistant.md) | Native ESPHome → HA integration + push-notification automation |
| [`docs/mqtt-architecture.md`](docs/mqtt-architecture.md) | MQTT topic schema + receiver / dashboard design |
| [`CHANGELOG.md`](CHANGELOG.md) | Per-build change log |

## Architecture

ESPHome firmware on the ESP32-S3, with two vendored components:

- `firmware/components/qmi8658/` — patched [dala318/esphome-qmi8658](https://github.com/dala318/esphome-qmi8658)
  with added Wake-on-Motion support
- `firmware/components/acaia/` — patched [open-lcc/esphome-acaia-component](https://github.com/open-lcc/esphome-acaia-component)
  with Lunar 2021 protocol support, an `on_tare` trigger, and a flow
  calculation fix

Two I²C buses: `bus_internal` (touchscreen + on-board IMU) and
`bus_external` (RCWL-9610 ultrasonic + LIS3DH accel through the SH1.0
cable). Putting them on separate buses avoids polling contention and
the watchdog reboots that an earlier single-bus design hit.

Shot detection is a hybrid: the LIS3DH detects pump-on/pump-off via an
envelope-decline algorithm at 100 Hz over the chip's hardware-filtered
output, and the Acaia drives weight + flow + tare-abort. A retrospective
scan over the per-shot accel ring buffer pinpoints `pump_off_ms` to the
sample where the envelope first departs steady-state — usually within
one Acaia weight-sample interval (~100 ms) of physical pump-off.

## License

[MIT](LICENSE). Vendored components retain their upstream MIT licenses
— see [`firmware/components/acaia/LICENSE`](firmware/components/acaia/LICENSE)
and [`firmware/components/qmi8658/LICENSE`](firmware/components/qmi8658/LICENSE).

## Acknowledgements

- [open-lcc/esphome-acaia-component](https://github.com/open-lcc/esphome-acaia-component) — Acaia BLE base
- [dala318/esphome-qmi8658](https://github.com/dala318/esphome-qmi8658) — QMI8658 IMU base
- [lspr98/profitec-go-waterlevel-shottimer](https://github.com/lspr98/profitec-go-waterlevel-shottimer) — design inspiration
