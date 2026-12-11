# Tank calibration

The dial maps **RCWL-9610 ultrasonic distance** (mm, sensor-to-water-surface) to a **water-level percent (0–100 %)** and a categorical **FULL** state. Two-point linear: the chip is acoustically well-behaved against a calm water surface, so a simple slope from empty to full holds.

## TL;DR — runtime calibration via the web UI

For a **first-time setup or sensor re-mounting**:

1. Empty the tank to your "0 %" mark (the level at which the machine will refuse to pull a shot — typically the refill cutout pickup tube).
2. In the device web UI (the **Tank** group), press **Calibrate Tank: Empty**. The current smoothed sensor reading is captured into `Tank Cal — Empty (mm)`.
3. Mark the tank's **physical mid-depth** between brim and your empty mark. A strip of tape works. Fill to that mark.
4. Press **Calibrate Tank: 50%**. Reading captured.
5. Done. Calibration persists across reboots (`restore_value: true`).

If you only have time for one anchor, do step 1 — running out of water mid-shot is the failure case worth detecting. The 50 % anchor pins the slope; without it the dial uses the YAML-substitution defaults to extrapolate.

## Default anchors (first-boot)

Initial values shipped with `firmware/coffee-tank.yaml` are the maintainer's Synchronika baseline:

| Sensor distance | Dial % | Physical water level |
|----------------:|-------:|----------------------|
| 184 mm | **0 %** | refill cutout (−20 cm below brim) |
| 95 mm  | **50 %** | mid-depth |
| 6 mm   | **100 %** | physical brim (linear extrapolation) |

Linear extrapolation between the anchors. The chip's usable range bottoms out around 30 mm; below that, the read state machine returns `NaN` and the dial flips to FULL via the all-NaN trust gate (see below).

The first-boot defaults live as YAML substitutions (`tank_d_empty`, `tank_d_brim`) at the top of `firmware/coffee-tank.yaml`. They're used as fallback when the runtime number entities are NaN (uninitialised, or set to invalid order). After your first calibrate-button press, the runtime values take over; the substitutions become irrelevant.

## How readings are filtered

The RCWL-9610 produces:
1. **Reliable readings** when the surface is calm and sensor-to-surface distance is in the chip's working range
2. **NaN** at very short range (< ~30 mm — the chip's acoustic dead zone, which the read state machine maps to NaN)
3. **Outliers** — occasional wall reflections that read longer than truth

Filter logic in the `tank_pct` lambda:

1. Push current reading (or NaN) into a 10-sample ring buffer (~3 s of data)
2. Take the **median** of the valid entries — robust against both directions of outlier
3. Trust the result when ≥ 70 % of the buffer is valid; hold the last trusted value if some signal but not enough; flip to FULL after a sustained no-signal window (water at brim, sensor in dead zone)

## FULL state

The dial swaps the centre digit to `FULL` (with the arc filled green all the way around) when:

- The buffer has been all-NaN for long enough (sensor in deep dead-zone), OR
- Computed pct ≥ `Full Display Threshold (%)` (web-UI tunable, default **85 %**)

Both conditions set the `tank_pct_is_full` global. 85 % corresponds to roughly +12.5 cm above the zero anchor — the empirical edge of where the sensor still gives meaningful readings before dead-zone artefacts dominate.

## Live tuning

Thresholds are exposed as `number:` entities via the ESPHome web server at the device's IP. Adjust without re-flashing:

- **Full Display Threshold (%)** — lower = FULL kicks in earlier
- **Pump Threshold** — engage threshold for the LIS3DH envelope (not tank-related, but lives on the same page)

## Pump threshold after changes to the machine

Anything that changes how vibration reaches the LIS3DH moves the pump signal, and the threshold has to follow. Sound deadening fitted inside the panels on 11/12/26 cut the pump's envelope (100 ms RMS, g) by about three times:

| | Before (30/11 to 11/12/26) | After (3 captures, 11 to 12/12/26) |
|---|---|---|
| Pump running, median | 0.035 to 0.091 | 0.018 to 0.020 |
| Pump running, lowest 10% | 0.024 to 0.075 | about 0.014 |
| Background, median | 0.006 to 0.012 | about 0.005 |

With the threshold still at 0.020 g the pump sat right on it, so one shot never registered and another was logged as starting 4.5 s after the pump did (23.1 s instead of about 27.6 s). Replaying the three captures, a threshold from 0.012 to 0.015 g engages about 3 s after pump-on every time. **Calibrate Pump** would pick about 0.009 g (0.6 of the lowest 10%), which puts the disengage level (half the threshold) under the background, so pump-off would be detected late and false starts become likelier: set the threshold by hand instead. Richard kept the sensor where it is, and the threshold was set to 0.012 g on 12/12/26 at 09:17. A flush at 09:18 with the Acaia connected registered 3 s in, with its start placed at the real pump-on, and the pump-off was found 4.9 s in.

Three short flushes on 12/12/26, read from the 1 Hz Accel Magnitude feed, agreed: single readings of about 0.017 g with the pump on, the same as the shots that morning, against 0 to 0.007 g at rest.

The LIS3DH readings come in 4 mg steps per axis (every small magnitude is 4, 5.7, 6.9, 8 mg and so on), although `CTRL_REG4` asks for high-resolution mode at 1 mg per step. Before the deadening that didn't matter; at about 0.019 g the pump is only four or five steps above zero. Why the chip isn't giving 1 mg steps hasn't been checked.

## Re-calibration

If you move the sensor or reseat its mount, the anchors will shift. Use the runtime capture buttons (TL;DR section above) — no YAML edit, no reflash needed. The new values persist across reboots via `restore_value: true` on the `tank_cal_d_empty_mm` and `tank_cal_d_50_mm` number entities.

### Manual / typed calibration

If you'd rather measure once with a ruler and type the values directly (e.g. for a build with a non-standard mounting), edit the **Tank Cal — Empty (mm)** and **Tank Cal — 50% (mm)** number entities in the web UI. They're plain mm values; no scaling, no offset.

### YAML-only calibration (advanced)

For someone forking the firmware and wanting different first-boot defaults, edit the substitutions at the top of `firmware/coffee-tank.yaml`:

```yaml
substitutions:
  tank_d_empty: "184.0f"   # mm at 0 %
  tank_d_brim:    "6.0f"   # mm at 100 % (linear extrapolation only)
```

These only kick in when the runtime number entities are NaN — i.e. very-first-boot before any web-UI interaction. Once a user presses **Calibrate Tank: Empty** even once, the substitutions become inert.
