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
  arc. Bands shift colour from green → amber → orange → red as level
  drops. Below 15 % the dial says `REFILL`. At full it just says `FULL`.
- **Auto-wake.** Display sleeps after 5 min of no activity; wakes on a
  finger tap (touch or vibration via the on-board IMU's wake-on-motion)
  or when the Acaia advertises (i.e. you turn the scale on).
- **Live shot tracking.** When weight rises in espresso range it auto-
  detects a shot start, displays grams + elapsed seconds during the
  pour, holds the final reading for 60 s after, and discards anything
  that looks like a cup placement or a tare bump.
- **MQTT telemetry.** Every shot publishes start / per-sample / end JSON
  to a local Mosquitto broker. A separate repo ([coffee-shots] —
  link TBD) renders the live curve in a browser and stores per-shot
  history.
- **Web UI.** `http://coffee-tank.local/` for live state, threshold
  tuning, and reset-reason monitoring. No reflash needed for routine
  tuning.

## Hardware

| Item | Why |
|---|---|
| [Waveshare ESP32-S3-Touch-LCD-1.28-B](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28-B) | Round 240×240 GC9A01A LCD, CST816 capacitive touch, QMI8658 IMU, ESP32-S3R2 with 2 MB Quad PSRAM, USB-C, machined case |
| [PiicoDev VL53L1X laser ToF](https://core-electronics.com.au/piicodev-laser-distance-sensor-vl53l1x.html) | 30 mm – 4 m range; reads water surface through the tank lid |
| Acaia Lunar 2021 *(optional)* | BLE scale; enables shot tracking |
| 12-pin SH1.0 cable + 2× PiicoDev 500 mm cables | Joins the laser sensor to the board's external I²C |
| USB-C power supply | 5 V / 1 A is plenty |

The QMI8658 INT1 line is wired to **GPIO4** on the Waveshare board (per
the schematic), enabling Wake-on-Motion mode — the IMU watches itself
in silicon at low power and only fires the GPIO on motion above 50 mg.
Zero I²C polling during steady-state.

## Quick start

```sh
git clone https://github.com/<you>/water-meter.git
cd water-meter

# 1. Configure secrets
cp firmware/secrets.yaml.example firmware/secrets.yaml
$EDITOR firmware/secrets.yaml   # WiFi creds + Mosquitto broker IP

# 2. Set your Acaia's MAC address in firmware/coffee-tank.yaml
#    (substitution `acaia_mac` near the top — find it via the device
#    logs once your Lunar is on)

# 3. Install ESPHome (one of):
brew install esphome
# or
pipx install esphome

# 4. Flash (USB the first time, then OTA)
esphome run firmware/coffee-tank.yaml --device /dev/cu.usbmodem<XXX>

# 5. Reach the web UI
open http://coffee-tank.local/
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

ESPHome firmware on the ESP32-S3, with three vendored components:

- `firmware/components/qmi8658/` — patched [dala318/esphome-qmi8658](https://github.com/dala318/esphome-qmi8658)
  with added Wake-on-Motion support
- `firmware/components/acaia/` — patched [open-lcc/esphome-acaia-component](https://github.com/open-lcc/esphome-acaia-component)
  with Lunar 2021 protocol support, an `on_tare` trigger, and a flow
  calculation fix
- `external_components: github://m5k10/vl53l1x_sensor` — laser sensor

Two I²C buses: `bus_internal` (touchscreen + IMU on PCB) and
`bus_external` (laser sensor through the SH1.0 cable). Putting them on
separate buses avoids polling contention and the watchdog reboots that
plagued earlier passes.

The shot state machine is entirely scale-driven — there's no IMU
vibration polling. Weight notifications from the Acaia drive shot start
detection (sustained rise), stay-alive (settling timer), end (5 s
stability), tare aborts (Acaia tare event), and discards (too short or
too light).

## License

TBD before public release. Vendored components retain their upstream
licenses — see each `firmware/components/*/` directory.

## Acknowledgements

- [open-lcc/esphome-acaia-component](https://github.com/open-lcc/esphome-acaia-component) — Acaia BLE base
- [dala318/esphome-qmi8658](https://github.com/dala318/esphome-qmi8658) — QMI8658 IMU base
- [m5k10/vl53l1x_sensor](https://github.com/m5k10/vl53l1x_sensor) — VL53L1X external component
- [lspr98/profitec-go-waterlevel-shottimer](https://github.com/lspr98/profitec-go-waterlevel-shottimer) — design inspiration

[coffee-shots]: https://github.com/<you>/coffee-shots
