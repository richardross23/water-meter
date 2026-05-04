# Tank calibration

The dial maps **RCWL-9610 ultrasonic distance** (mm, sensor-to-water-surface) to a **water-level percent (0–100 %)** and a categorical **FULL** state. Two-point linear: the chip is acoustically well-behaved against a calm water surface, so a simple slope from empty to full holds.

## Default calibration

Two anchors, measured with the sensor centred on the lid of a Synchronika tank:

| Sensor distance | Dial % | Physical water level |
|----------------:|-------:|----------------------|
| 184 mm | **0 %** | refill cutout (−20 cm below brim) |
| 6 mm   | **100 %** | physical brim (linear extrapolation) |

The dial extrapolates linearly between these. The chip's usable range bottoms out around 30 mm; below that, the read state machine returns `NaN` and the dial flips to FULL via the all-NaN trust gate (see below).

The constants are exposed as YAML substitutions at the top of `firmware/coffee-tank.yaml` (`tank_d_empty`, `tank_d_brim`). Recalibration requires a one-line edit + reflash; no lambda surgery.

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

## Re-calibration

If you move the sensor (e.g. install a different mount), the anchors will shift. Procedure:

1. Drain tank to refill cutout; sample raw `Tank Distance (mm)` for ~10 s → new value for `tank_d_empty`
2. Fill to brim; sample raw → new value for `tank_d_brim` (or extrapolate from the slope of two known points if the sensor is in dead zone at brim)
3. Update the two substitutions at the top of `firmware/coffee-tank.yaml` and reflash
4. Tune `Full Display Threshold (%)` in the web UI
