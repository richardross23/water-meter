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
| Tank empty (refill threshold) | _TBD_ | _TBD_ | |
| Tank full (normal max)        | _TBD_ | _TBD_ | |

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
