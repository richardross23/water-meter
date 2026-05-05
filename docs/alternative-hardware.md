# Alternative hardware paths

## Pump detection without an external accelerometer

The full coffee-tank build uses an external [LIS3DH](https://core-electronics.com.au/piicodev-3-axis-accelerometer-lis3dh.html)
mounted on the espresso machine itself, picking up pump vibration via
direct mechanical coupling. This gives clean pump-on / pump-off
detection because the LIS3DH's hardware HPF rejects everything below
~11 Hz (kitchen footsteps, fridge hum, etc.) at the silicon level.

But the Waveshare ESP32-S3-Touch-LCD-1.28-B already has an **on-board
QMI8658 IMU** that we currently only use for Wake-on-Motion (waking
the display on case-tap). For someone willing to physically attach
the device to the machine — magnetically, with a 3D-printed
bracket, or just double-sided tape on a flat surface that vibrates
when the pump runs — the QMI8658 could replace the external LIS3DH
entirely.

### What this would need

This is **not implemented** in the current firmware — the QMI8658
component is configured for WoM-only operation (zero polling during
steady-state, interrupt-driven only), which is great for power but
useless for envelope detection. To use it for pump detection you'd
need to:

1. Reconfigure the QMI8658 component for streaming-sample mode
   (poll-based at ~50 Hz, similar to how `pump_detection.yaml`'s
   future LIS3DH carve will work).
2. Apply software HPF to the magnitude (the QMI8658 has no hardware
   HPF for accel; the bare signal includes 1 g gravity + low-frequency
   building motion, both of which need filtering out).
3. Re-tune the envelope threshold for the QMI8658's noise floor —
   probably ~3-5× higher than the LIS3DH's ~5 mg sustained pump-on
   signal because of the missing hardware HPF.
4. Pick a mounting solution that reliably couples machine vibration
   into the device case (the round LCD doesn't have great surface
   area for adhesion).

Net: a couple of hours of work + bench tuning, but it eliminates the
external accelerometer and the SH1.0 splice. Tracked as
[future open work](../firmware/packages/README.md#open-work).

If you build this and want to upstream it, please file a PR — it's
the kind of contribution that immediately helps anyone who wants a
single-board build with no external sensors.
