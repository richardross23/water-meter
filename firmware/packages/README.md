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
| `core.yaml` | WiFi, native API, OTA, logger, mDNS, SNTP, web_server v3 base, sorting_groups | Any ESP32 | — |
| `mqtt.yaml` | MQTT broker connection, birth/will state messages | — | `core` (drop the include for fully-offline builds) |
| `theme.yaml` | "Italian Dark Roast Cabinetry" theme | — (web UI only) | `core` |
| `tank_ultrasonic.yaml` | RCWL-9610 water level + two-point calibration + 1 Hz MQTT publish | RCWL-9610 on I²C bus_external | `core` (mqtt optional — publishes guard internally) |
| `motion_wake.yaml` | QMI8658 IMU in Wake-on-Motion mode → bumps `last_motion_ms` to wake the display | QMI8658 on I²C bus_internal at 0x6B (Waveshare round-LCD board's on-PCB sensor) | `core`, soft dep on display package providing `last_motion_ms` |
| `_full.yaml` | **Temporary** holding area for the un-carved remainder: display LVGL screens, pump detection, Acaia BLE, shot detection, raw archive. Will eventually split into `display_round.yaml` + `pump_detection.yaml` + `acaia.yaml` + `shot_detection.yaml` + `pump_persistence.yaml` + `espresso_ui.yaml`. | Waveshare ESP32-S3-Touch-LCD-1.28-B + LIS3DH + Acaia Lunar (the maintainer's daily setup) | `core`, `mqtt`, `tank_ultrasonic`, `motion_wake` |

## Build modes

The four common combinations and where each one stands today:

| Mode | What | Packages | Status |
|------|------|----------|--------|
| **1. Tank only (headless)** | RCWL → MQTT/HTTP, no display | `core` + `mqtt` + `tank` | ✅ shipping as `examples/water-tank-headless.yaml` |
| **2. Tank + Acaia (offline)** | RCWL + scale, fully local, no broker | `core` + `tank` + (acaia) | ⏳ deferred — needs `acaia.yaml` carved out of `_full.yaml`, with mqtt-publish guards added so it compiles without `mqtt.yaml` |
| **3. Tank + Acaia + MQTT** | RCWL + scale + remote dashboard | `core` + `mqtt` + `tank` + (acaia) | ⏳ deferred — needs `acaia.yaml` carved out of `_full.yaml` |
| **4. Tank + Acaia + accel + MQTT** | All sensors, full pump/shot detection (with or without LCD) | `core` + `mqtt` + `tank` + (acaia) + (pump_detection) + (shot_detection) [+ display, espresso_ui, persistence] | ⏳ deferred — needs all of `acaia.yaml`, `pump_detection.yaml`, `shot_detection.yaml` carved |
| **Maintainer build** | All of the above + LCD + raw archive | everything in `_full.yaml` | ✅ shipping as `coffee-tank.yaml` |

The deferred carves (`acaia.yaml`, `pump_detection.yaml`, `shot_detection.yaml`) are blocked by a single architectural knot: the Acaia weight handler is one inseparable lambda chain that touches shot_state, peak_weight_g, the events ring, the weight ring, `mqtt_client`, and several other globals across what *should* be 5+ packages. Cleanly splitting it requires either a focused multi-hour session OR a different abstraction (event-bus / observer pattern between packages). Tracked as the open work below.

## Examples

| Example | Combines | Audience |
|---------|----------|----------|
| `firmware/coffee-tank.yaml` | `core` + `mqtt` + `theme` + `tank_ultrasonic` + `motion_wake` + `_full` | Maintainer's full espresso build (mode "all of the above") |
| `firmware/examples/water-tank-headless.yaml` | `core` + `mqtt` + `tank_ultrasonic` | Mode 1 — anyone wanting just water-level monitoring on any ESP32 with an RCWL-9610 |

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
