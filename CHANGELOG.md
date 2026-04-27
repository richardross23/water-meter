# Changelog

Reverse-chronological. Dates are local (Australia/Sydney).

## 2026-04-27

- **QMI8658 Wake-on-Motion mode.** IMU now self-monitors accel in
  silicon and only raises INT1 (→ GPIO4) on motion above 50 mg.
  Eliminates the I²C bus contention with the touchscreen that caused
  intermittent task-watchdog reboots. Patches the vendored qmi8658
  component to expose `wom:` config; pump-detection / vibration-polling
  code paths removed.
- **Acaia flow calculation fix.** The component derives flow locally
  from weight history (the Lunar 2021 protocol doesn't broadcast it).
  Previous timing window assumed exactly 10 Hz notifications; relaxed
  to 100 ms – 1 s pair spacing so real-world fluctuations don't
  collapse the result to 0.
- **Acaia tare-event hookup.** The vendored component now exposes
  `on_tare:` as a YAML trigger. Mid-shot tare (manual or the Lunar's
  brew-mode auto-tare) aborts the shot cleanly and emits
  `coffee/shot/end {aborted: true, reason: "acaia_tare"}` so the
  dashboard can reset live state.
- **Shot-detection hardening.** Sustain check (3 consecutive rises),
  cup-removal heuristic (Δ < −5 g), final-weight floor (< 5 g
  discard) — all defence-in-depth on top of the explicit tare event.
  Every termination path emits an explicit `shot/end`.
- **Display polish.** DONE summary holds 60 s with tap-to-dismiss;
  final weight is frozen so cup removal can't drag the dial negative;
  layout swap so grams is the headline and seconds the subtitle;
  Bluetooth-blue dot above the % digit when Acaia is paired; 0.1 g
  resolution everywhere.
- **MQTT publishing.** Shot start / per-sample (~10 Hz) / end JSON,
  plus retained `coffee/water/pct` and `coffee/device/state` (online/
  offline). Topic schema in `docs/mqtt-architecture.md`.
- **Reset-reason text sensor.** Surfaces last reboot cause via web UI
  and MQTT — no more serial-log scraping.
- **Reliability misc.** API `reboot_timeout: 0s` (we don't depend on
  HA), VL53L1X distance mode set to LONG (lid-open returns real
  ranging instead of NaN), 100 ms laser poll for self-heat keeping the
  optical window above dew point, BLE always armed.

## 2026-04-26

- **Tank calibration → piecewise interpolation.** Three anchors
  (sensor 211 / 134 / 80 mm → 0 / 25 / 50 %), with linear extrapolation
  closer in. Sensor bias is non-linear near the lid; two-point empty/
  full doesn't fit.
- **Tank filter → MAX of valid recent readings.** Mounting wobble
  produces only-shorter readings; the maximum is closest to physical
  truth. 31-sample buffer (~6 s); all-NaN buffer treats sensor as
  dead-zoned and pegs to FULL.
- **Streamlining.** Removed dead globals, `tank_empty_runtime` /
  `tank_full_runtime` (replaced by the calibration table),
  `captive_portal:`, `wifi.ap` fallback, debug-only `Vibration Score`
  sensor.

## 2026-04-25

- **Bench-test → mounted on the machine.** Wago-clamped harness;
  sensor blue-tacked to the underside of the water hatch.
- **Empty calibration:** tank-bottom reads 241 mm; full is in the
  VL53L1X dead zone (~30 mm minimum) so brim-full is treated as 100 %.
- **VL53L1X external component.** The brief's
  `kahrendt/esphome@vl53l1x` fork is dead; switched to
  `m5k10/vl53l1x_sensor` (active). Different API name and
  `distance_mode` enum.
- **Logger fix.** Default `hardware_uart: USB_CDC` for `esp32_s3_arduino`
  goes nowhere on this board — Waveshare routes USB-C through CH343P
  → UART0. Set `hardware_uart: UART0` explicitly.
- **Display polish.** Colour bands (green ≥50, amber 25–49, orange
  15–24, red <15), REFILL warning, shots-remaining estimate.
