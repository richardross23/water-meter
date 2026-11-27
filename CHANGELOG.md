# Changelog

Reverse-chronological. Dates are local (Australia/Sydney).

> **Note:** entries before 2026-05-03 reference a VL53L1X laser distance
> sensor that has since been replaced by the RCWL-9610 ultrasonic — see
> the 2026-05-05 entry. Old entries are kept for historical interest.

## 2026-11-27

- **Shorter grind advice on the post-shot screen.** "28.3s  6µm coarser" is
  about 200 px wide in the 22 px font, wider than the circle inside the ring at
  the subtitle's height (about 157 px). The advice now reads HOLD, `+6µm`
  (coarser: the grinder reading goes up) or `−6µm` (finer), about 132 px with
  the time. The small font gains H, + and −.
- **Post-shot time no longer jumps.** The DONE screen worked the time out
  afresh from the latest pump-off, so a boiler refill within its minute showed
  84.0 s for a 31.7 s shot. It now shows the duration frozen when the shot is
  saved, the same figure the shot logger gets.

## 2026-11-26

- **Grind advice from the shot trend.** The post-shot screen used to judge each
  shot on its own against 22-32 s (GOOD, FINER, COARSER). It now shows the
  advice the coffee-telemetry shot logger publishes on `coffee/grind/advice`:
  hold, or a 2 or 4 µm step finer or coarser once shot time has drifted from
  the target for about two mornings. It only shows advice tagged with the shot
  just pulled; otherwise the time shows alone. The idle screen still says READY.
- **Build with ESPHome 2025.5.2.** That is the release the dial runs. 2026.4 and
  later don't build yet: they leave Arduino's bundled SPI and Wire libraries out
  (the QMI8658 component's SensorLib needs both), and 2026.5 runs ESP-IDF's web
  server on ESP32, which the raw-capture download routes in
  `coffee_raw_capture.h` don't support.

## 2026-05-05

- **Modular package refactor.** Split the monolithic `coffee-tank.yaml` into
  `firmware/packages/`: `core` (wifi/api/ota/logger/web_server),
  `mqtt` (optional — drop for fully-offline builds), `theme` (espresso CSS/JS),
  `tank_ultrasonic` (RCWL-9610 + two-point calibration), `motion_wake` (QMI8658
  WoM). Remaining display + pump + acaia + shot-detection bits stay in
  `_full.yaml` until cleanly extractable. New `firmware/examples/water-tank-headless.yaml`
  demonstrates a non-coffee build at 991 KB / 12.2 % RAM (vs 1.81 MB / 19 % for the
  full daily-driver build). See `firmware/packages/README.md`.
- **Raw shot archive with ack handshake.** Every shot persisted to a 4 MB
  LittleFS partition; chunked over MQTT to the dashboard with a QoS-1 completion
  marker; dashboard publishes an ack on `coffee/shot/ack/<id>`; device deletes the
  local file on receipt. On reconnect, any unacked files are replayed. Means a
  broker outage during a shot doesn't lose data — verified end-to-end against a
  12-shot backlog. Schema bumped to v3 (added `shot_start_utc` for replayed-shot
  wallclock anchoring).
- **Pump-on gate.** Detection now requires 3 s of sustained envelope-above-threshold
  AND Acaia BLE connected before firing, with `shot_start_ms` backdated to the
  start of the qualifying streak. Eliminates kitchen-noise false positives that
  were starting phantom flushes.
- **Runtime tank calibration.** Two new `number:` entities (`tank_cal_d_empty_mm`,
  `tank_cal_d_50_mm`) plus matching capture buttons in the web UI. Recalibration
  no longer requires a YAML edit + reflash — empty the tank, press a button,
  fill to mid, press another. The YAML substitutions (`tank_d_empty`, `tank_d_brim`)
  are now first-boot defaults only.
- **Removed the dormant VL53L1X laser pipeline** (sensor platform, watchdog,
  `last_laser_publish_ms` global, `tank_distance` template, `m5k10/vl53l1x_sensor`
  external component). The RCWL-9610 ultrasonic has driven `tank_pct` since
  2026-05-03.
- **MIT licence** at top level, plus vendored MIT licences for the patched
  Acaia and QMI8658 components.

## 2026-04-28

- **UI overhaul — three-page swipeable interface.**
  - **Status icon row** at the top of the dial: WiFi, MQTT broker, laser
    sensor (lightning-bolt), Acaia scale (bluetooth). Material Symbols
    glyphs, coloured by state. At-a-glance health check.
  - **Diagnostics page** (swipe left): RSSI, IP, broker state, raw tank
    distance, scale weight + age, uptime, free heap, last reset reason.
    1 Hz update.
  - **Actions page** (swipe again): Reconnect BLE (toggles `lunar_ble`
    enable for stuck-on-amber recovery without rebooting) and Restart
    (full `App.safe_reboot`). Status feedback below the buttons walks
    the user through the action progress.
- **Shot-progress arc.** During a shot the dial repurposes from tank-%
  to weight-progress on a 0-50 g scale (40 g target = 80 % fill, >45 g
  red). Same widget, two modes — visual feedback on whether the pour is
  on track without needing a chart widget.
- **Average flow rate on DONE summary.** Final subtitle now reads
  `27.4s  1.3g/s` instead of just duration.
- **Shot duration backdated.** `shot_start_ms` is now set to the
  earliest weight rise above 0.2 g that led to a confirmed shot, so
  reported duration matches what the dashboard sees via its rolling-
  buffer prepend instead of starting at the 3-rise sustain trigger ~1-3 s
  later.
- **Tank diagnostic distance** now reads from the buffer's last valid
  max-distance (not the live `tank_distance.state` which is NaN in the
  dead zone). Brim-full tank shows `Tank   brim   100%` instead of dashes.
- **Visual refresh.** Inter typography (Inter@200 for the headline,
  Inter@400 for subtitles), JetBrains Mono on the diagnostics page,
  refined palette (emerald/saffron/coral/crimson) replacing Material
  primary colours, soft glow around the active arc indicator, black
  inactive track for high contrast.
- **Touch swipe gesture detection.** New `on_update` capture of last
  touch X coordinate, `on_release` computes dx and triggers
  `lvgl.page.next` / `lvgl.page.previous` on horizontal travel >60 px.
  Falls through to tap/double-tap if not a swipe.
- **Reliability tweaks.** Laser icon health based on sensor publishing
  (any value, NaN included) rather than valid range — brim-full no
  longer triggers a false red. Scale icon uses a 30 s freshness window
  (was 5 s) to accommodate the Lunar's quiet-on-static behaviour.
- **Custom partition table** lifts each OTA slot from 1.75 → 1.94 MB
  by reclaiming unused flash at the chip's tail. ~225 KB more headroom.
- **mDNS disabled** to save ~24 KB. Reach the device by IP.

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
