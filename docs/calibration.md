# Tank calibration

> **Status: Phase 8 not yet complete.** This file is a stub. Filled in once the sensor is mounted in the tank lid and Richard has logged the readings at empty and full.

## What gets calibrated

Two values in `firmware/coffee-tank.yaml`:

```yaml
substitutions:
  tank_empty_mm: "200"   # distance reading when tank is at refill threshold
  tank_full_mm:  "30"    # distance reading when tank is at normal-full level
```

These are millimetres from the sensor face down to the water surface. `tank_empty_mm` should be larger than `tank_full_mm` (lower water = longer distance).

The percentage formula in the template sensor is:

```
pct = 100 * (empty - dist) / (empty - full)
```

clamped to 0–100.

## Measured values

| Condition | Distance (mm) | Date | Notes |
|-----------|---------------|------|-------|
| Tank empty (bottom) | 241 | 2026-04-25 | Stable across 5+ samples (247, 243, 241, 241, 241). Sensor blue-tacked to underside of water hatch. |
| Tank full (brim)    | 0–4 (dead zone) | 2026-04-25 | VL53L1X minimum range is ~30mm; sensor sits in the dead zone when tank is brim-full. |

## Dead-zone handling

Richard fills brim-full deliberately, and prefers a stable 100% reading there over precise full-range measurement. The lambda treats any of the following as 100%:

- Distance reading is NaN (sensor couldn't get a phase lock — most often a dead-zone artefact when mounted)
- Distance reading is below `tank_full_mm` (i.e. closer than the configured "full" threshold)

The lambda also clamps anything past `tank_empty_mm` to 0%. Between the two, percent is linear:

```
pct = 100 * (empty_mm - dist_mm) / (empty_mm - full_mm)
```

Practical behaviour:

| Water level | Sensor distance | Reported % |
|-------------|-----------------|------------|
| Brim-full (sensor dead zone) | 0–30 mm or NaN | **100%** |
| 30 mm drained | ~30 mm | 100% (boundary) |
| ~half | ~135 mm | ~50% |
| at bottom | 241 mm | **0%** |
| past bottom (impossible) | >241 mm | 0% (clamped) |

Below 15% the display will flash red with a `REFILL` warning at 1 Hz. Below 20% the percentage colour goes red; 20–50% amber; above 50% green.

## Method

Once the sensor is mounted in the tank lid (Phase 7 complete) and the device is on WiFi:

1. Empty the tank to your acceptable minimum (just above the refill point — never let it run completely dry on a Synchronika).
2. Tail logs: `esphome logs firmware/coffee-tank.yaml` — watch the `Tank Distance` value settle for ~30 seconds, record the mm value.
3. Refill the tank to your normal maximum level (don't overfill past the lid mounting line).
4. Watch `Tank Distance` settle, record that mm value.
5. Update both substitutions in `firmware/coffee-tank.yaml`.
6. Flash OTA: `esphome run firmware/coffee-tank.yaml` (no `--device`, picks up via mDNS).
7. Verify the percentage reads ~100% full and ~0% at the recorded empty level.

## Sanity checks

- `tank_empty_mm` must exceed `tank_full_mm` by at least ~50mm or the percentage gauge will be twitchy.
- Both values must be ≥30mm (sensor minimum range) and ≤1300mm (SHORT distance mode max).
- If the empty reading is suspiciously close to the full reading, the sensor isn't pointed at water — check it's perpendicular and not bouncing off the tank wall.
