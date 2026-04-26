# Tank calibration

The dial maps **VL53L1X laser distance** (mm, sensor-to-water-surface) to a **water-level percent (0–100%)** and a categorical **FULL** state. The mapping is non-linear because the sensor's bias grows as the water surface approaches the lid (off-axis returns from the lid edge dominate at close range), so a simple two-point empty/full doesn't fit.

## Current calibration (sensor centred on lid, 2026-04-26)

Three **piecewise-linear anchors**:

| Sensor distance | Dial % | Physical water level (above float-trip) |
|----------------:|-------:|---------------------------------------|
| 211 mm | **0%** | zero (just below float-trip) |
| 134 mm | **25%** | +5 cm |
| 80 mm | **50%** | +10 cm |
| <80 mm | extrapolated | +10 cm to brim |

The lambda interpolates linearly between anchors. Past the 50% anchor, it extrapolates using the 134→80 mm slope (54 mm of sensor change per 25% on the dial).

## How readings are filtered

The VL53L1X produces three things:
1. **Reliable readings** when the laser cleanly returns from the water surface (~70% of the time at mid-tank levels)
2. **NaN** (`Couldn't get distance`) when the surface is too noisy or out of range (~30% at mid-tank, more as water gets close)
3. **Junk readings** (very small distances) when water is in the dead-zone (~30 mm minimum range) — laser bounces off the lid via specular reflection on the surface

Filter logic in `tank_pct` lambda:
1. Push current sensor reading (or NaN) into a 31-sample ring buffer (~6 s of data)
2. If **all 31 entries are NaN**: sensor is silent → forced to 100% with `tank_pct_is_full` flag set
3. Else: take **MAX** of valid entries → run through piecewise calibration table
   - **MAX is correct** because mounting wobble + lid-edge bounces produce only-shorter readings; the longest distance is closest to physical truth

## FULL state

Display swaps the centre digit to "FULL" (with the arc filled green all the way around) when:
- All-NaN buffer (sensor in deep dead-zone), OR
- Computed pct ≥ `Full Display Threshold (%)` (web-UI tunable, default **85%**)

Both conditions set the `tank_pct_is_full` global. The 85% threshold corresponds to roughly +12.5 cm on Richard's tank — the empirical edge of where the sensor still gives meaningful readings before the dead-zone artefacts dominate.

## Live tuning

All thresholds and the FULL cutoff are exposed as `number:` entities via the ESPHome web server at `http://coffee-tank.local/`. To re-tune without re-flashing:

1. **Validate calibration anchors**: drain to zero, sample, watch raw `Tank Distance (mm)` reading. Repeat at +5 cm, +10 cm. If anchor distances drift (e.g. after re-mounting the sensor), the calibration table needs updating in `firmware/coffee-tank.yaml`.
2. **Adjust FULL cutoff**: in web UI, `Full Display Threshold (%)`. Lower = FULL kicks in earlier.

## Re-mounting

If you move the sensor (e.g. install the 3D-printed bracket), the calibration anchors will shift. Procedure:

1. Drain tank to float-trip (just-tripped); capture max distance over 10 s → new "0%" anchor
2. Add 5 cm; capture max → new "25%" anchor
3. Add another 5 cm; capture max → new "50%" anchor
4. Update the three constants in `tank_pct` lambda; reflash
5. Watch real shots, tune `Full Display Threshold (%)` in web UI to taste

## Memory note

Earlier iterations used 75th-percentile filtering. Switched to MAX after Richard's insight that wobble is one-sided (only undershoots). MAX is exact for our noise model; 75th-percentile was a robust approximation.
