# Firmware packages

This directory contains modular feature units that can be composed
into different firmware builds. The top-level YAML at
`firmware/coffee-tank.yaml` and the ones in `firmware/examples/` are
each just a `packages:` list pulling in some subset of these.

Pick the example that matches your hardware. If none match, copy the
closest one and adjust the `packages:` list.

## Available packages

| Package | What it provides | Hardware required | Depends on |
|---------|------------------|-------------------|------------|
| `core.yaml` | WiFi, native API, OTA, logger, mDNS, SNTP, base MQTT, web_server v3 base | Any ESP32 | — |
| `theme.yaml` | "Italian Dark Roast Cabinetry" theme + dashboard sorting groups | — (web UI only) | `core` |
| `tank_ultrasonic.yaml` | RCWL-9610 water level sensor with two-point calibration, MQTT publish, web UI calibration buttons | RCWL-9610 on I²C bus_external | `core` |
| `motion_wake.yaml` | QMI8658 IMU in Wake-on-Motion mode → bumps `last_motion_ms` to wake the display | QMI8658 on I²C bus_internal at 0x6B (Waveshare round-LCD board's on-PCB sensor) | `core`, soft dep on display package providing `last_motion_ms` |
| `_full.yaml` | **Temporary** holding area for the un-carved remainder: display LVGL screens, pump detection, Acaia BLE, shot detection, raw archive. Will eventually split into `display_round.yaml` + `pump_detection.yaml` + `acaia.yaml` + `shot_detection.yaml` + `pump_persistence.yaml` + `espresso_ui.yaml`. | Waveshare ESP32-S3-Touch-LCD-1.28-B + LIS3DH + Acaia Lunar (the maintainer's daily setup) | `core`, `tank_ultrasonic`, `motion_wake` |

## Examples

| Example | Combines | Audience |
|---------|----------|----------|
| `firmware/coffee-tank.yaml` | `core` + `theme` + `tank_ultrasonic` + `motion_wake` + `_full` | Maintainer's full espresso build (Synchronika + Acaia + round LCD) |
| `firmware/examples/water-tank-headless.yaml` | `core` + `tank_ultrasonic` + `theme` | Anyone wanting just water-level monitoring on any ESP32 with an RCWL-9610 |

## Package merge mechanics

ESPHome's `packages:` directive merges every YAML it includes into a
single config. Multiple packages declaring the same component (like
`mqtt:` or `web_server:`) get their keys merged. Lists like
`mqtt.on_connect:` get concatenated in declaration order. Singleton
ids (like `mqtt_client`) must be declared exactly once across all
included packages.

If a package references an entity defined in another package, that
other package must be in your `packages:` list or compilation fails
with `'foo' was not declared in this scope`. Hard cross-package
dependencies are listed in the table above.

## Substitutions

Most packages declare default substitutions for hardware-specific
values (pin assignments, MAC addresses, calibration anchors). These
can be overridden by the top-level example:

```yaml
substitutions:
  sda_pin: GPIO21    # different from the package default GPIO15
  acaia_mac: "AA:BB:CC:DD:EE:FF"
```

## Open work

The maintainer is incrementally splitting the monolithic firmware.
Already done:
- [x] `core.yaml` — network/api/ota/logger/time/mqtt/web_server
- [x] `theme.yaml` — espresso theme + sorting groups
- [x] `tank_ultrasonic.yaml` — RCWL-9610 + two-point calibration
- [x] `motion_wake.yaml` — QMI8658 wake-on-motion

Still to carve out of `_full.yaml`:
- [ ] `display_round.yaml` — SPI, ili9xxx, fonts, colors, backlight,
      touchscreen + the LVGL screen scaffolding (idle dial, diag page)
- [ ] `pump_detection.yaml` — LIS3DH config, PSRAM ring buffers, 50 ms
      FIFO drain interval, envelope/Schmitt detector, pump entities
- [ ] `acaia.yaml` — esp32_ble_tracker, ble_client, vendored acaia
      component, scale weight + flow sensors, button-event handlers
- [ ] `shot_detection.yaml` — shot_state machine globals + 200 ms
      housekeeping interval (state transitions, finalise → MQTT
      summary on coffee/shot/end)
- [ ] `pump_persistence.yaml` — coffee_raw_capture.h include,
      LittleFS persist + ack handshake on coffee/shot/raw
- [ ] `espresso_ui.yaml` — espresso-specific LVGL pages (extracting
      screen, done screen, diag overlays)

Once those land, the `_full.yaml` holding area goes away and the
maintainer's full build becomes a clean composition of all packages.
