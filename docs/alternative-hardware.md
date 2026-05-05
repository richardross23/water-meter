# Alternative hardware paths

Two parts of the standard build have legitimate alternatives. Worth
calling out for anyone forking with different parts in the box.

## Bare RCWL-9610 instead of PiicoDev

The [PiicoDev Ultrasonic Rangefinder](https://core-electronics.com.au/piicodev-ultrasonic-rangefinder.html)
is the easy path — packaged module, SH1.0 connector, 3.3 V tolerance
built in. **But its chip is mounted at 90° to the PCB**, which makes
it impossible to orient if you're trying to point straight down at a
water surface from a horizontal mounting plane (e.g. a tank lid).

The maintainer's actual build uses the [bare 3.3 V Ultrasonic Distance
Sensor from Core Electronics](https://core-electronics.com.au/33v-ultrasonic-distance-sensor.html)
— same RCWL-9610 silicon, but mounted flat so the transducer points
the right way. Costs ~30 minutes of bench work.

### Steps

1. **Bridge the IIC mode pads.** The bare module ships in HC-SR04
   compatibility mode (TRIG / ECHO). The chip only speaks I²C once
   you bridge the two solder-jumper pads on the underside that select
   I²C mode. A tiny blob of solder across each pad does it.
2. **Solder PiicoDev (or any I²C) cable wires to the pin header.**
   - VCC → 3.3 V (pin 6 / 2nd red on the SH1.0 cable, see [`pinout.md`](pinout.md))
   - GND → GND (pin 1 / 1st black)
   - TRIG pin → SDA (pin 7 / brown — `${sda_pin}` substitution, default GPIO15)
   - ECHO pin → SCL (pin 8 / orange — `${scl_pin}` substitution, default GPIO16)
3. **Heat-shrink + strain-relief.** The bare module has no enclosure
   so the soldered joints are mechanically fragile. A bit of heat-shrink
   + hot glue on the back goes a long way.
4. **Verify on the bus.** Same as the PiicoDev path — flash, watch the
   I²C scan output for `Found i2c device at address 0x57`.

> ⚠️ **TBD: bare-module pin order.** The exact silkscreen labels on
> the bare module's 4-pin header (V / G / T / E vs. V / G / E / T or
> similar) vary between batches. The maintainer's notes don't specify
> the silkscreen order on theirs. Verify with a multimeter before
> soldering — VCC and GND will read 0 Ω to the relevant chip pads
> when in continuity mode. PRs welcome with definitive labelling.

If you have specific pin labels on YOUR board, please open a PR
updating this file with a photo.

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
