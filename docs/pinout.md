# SH1.0 12-pin cable pinout

> **Status: Phase 2 not yet complete.** This file is a stub. Richard fills it in once he has identified the wires with a multimeter.

## What we need to identify

The Waveshare ESP32-S3-Touch-LCD-1.28-B exposes 6 GPIOs plus power and ground on its 12-pin SH1.0 header. The wire colour ↔ signal mapping is not standardised across batches — we identify it locally with continuity testing against the PCB silkscreen.

We need:
- **3V3** (the regulated 3.3V rail — *not* the 5V/VBUS pin)
- **GND**
- One free GPIO for **external I²C SDA** (any GPIO except 5/6/7/13)
- One free GPIO for **external I²C SCL** (same constraint)

GPIO5 is touch INT, GPIO13 is touch RST — both connected to the onboard touch chip even though we're not using it. GPIO6/7 are the internal I²C bus (touch + IMU). Stay clear of all four.

## Identified mapping

| Signal | Wire colour | GPIO |
|--------|-------------|------|
| 3V3    | _TBD_       | —    |
| GND    | _TBD_       | —    |
| SDA    | _TBD_       | _TBD_ |
| SCL    | _TBD_       | _TBD_ |

Once filled in, also update `firmware/coffee-tank.yaml` substitutions `sda_pin` and `scl_pin` (currently placeholder `GPIO15`/`GPIO16`).

## Method

1. Plug the SH1.0 cable into the Waveshare board.
2. With a multimeter on continuity, touch one probe to a known PCB pad on the silkscreen (e.g. `3V3`) and touch the other probe to each cable end in turn until it beeps. Record the colour.
3. Repeat for `GND`, then for two free GPIO pads. Choose pads whose silkscreen number is *not* 5, 6, 7, or 13.
