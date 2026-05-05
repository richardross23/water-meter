# Coffee Tank

A water-level meter and espresso telemetry device for an ECM Synchronika
(or any espresso machine with a removable water tank). Sits on or near
the machine, shows tank percentage on a round LCD watch face, and — if
paired with an Acaia Lunar 2021 — captures every shot's weight, time,
and flow rate, publishing them to MQTT for live and historical graphing.

> Status: built, working, daily-driven on a Synchronika E61.
> Pre-1.0; expect rough edges.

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
| [PiicoDev Ultrasonic Rangefinder RCWL-9610](https://core-electronics.com.au/piicodev-ultrasonic-rangefinder.html) | 30 mm – 4 m range; reads water surface through the tank lid. Replaced an earlier VL53L1X laser — see [`CHANGELOG.md`](CHANGELOG.md). |
| [PiicoDev Motion Sensor LIS3DH](https://core-electronics.com.au/piicodev-3-axis-accelerometer-lis3dh.html) | External accelerometer mounted near the machine's pump. Hardware-filtered to pump-vibration frequencies so the firmware sees clean pump-on/pump-off events without any signal processing on its hot path. |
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

```sh
git clone https://github.com/richardross23/water-meter.git
cd water-meter

# 1. Configure secrets
cp firmware/secrets.yaml.example firmware/secrets.yaml
$EDITOR firmware/secrets.yaml   # WiFi creds + Mosquitto broker IP

# 2. (Coffee-tank build only) set your Acaia's MAC address in
#    firmware/coffee-tank.yaml — substitution `acaia_mac` near the
#    top, find it via device logs once your Lunar is on.

# 3. Install ESPHome (one of):
brew install esphome
# or
pipx install esphome

# 4. Flash. Coffee-tank wants USB the first time (bootloader + custom
#    partition table). Water-tank-headless can OTA from any board:
esphome run firmware/coffee-tank.yaml --device /dev/cu.usbmodem<XXX>
# or
esphome run firmware/examples/water-tank-headless.yaml

# 5. Reach the web UI by the device's IP. mDNS is disabled to save
#    flash; check your DHCP server or set a router-side reservation.
open http://192.168.X.Y/
```

After first boot, calibrate the tank — see [`docs/calibration.md`](docs/calibration.md).

## Documentation

| | |
|---|---|
| [`docs/calibration.md`](docs/calibration.md) | Tank calibration procedure (sensor distance → water %) |
| [`docs/pinout.md`](docs/pinout.md) | Cable wiring + GPIO assignments |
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
cable). Putting them on separate buses avoids polling contention and the
watchdog reboots that plagued earlier passes.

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
