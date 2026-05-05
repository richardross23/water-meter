# SH1.0 12-pin cable pinout

> Wiring an RCWL-9610 from its bare-module form (TRIG/ECHO pin header
> with I²C-mode solder pads) instead of a PiicoDev-packaged variant?
> See [`alternative-hardware.md`](alternative-hardware.md) for the
> bridge-pads-and-solder procedure.


Connector: header **P2** on the Waveshare ESP32-S3-Touch-LCD-1.28-B (labelled `GPIO_OUT` in the schematic). Pin assignments are derived from the official Waveshare schematic at <https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28/ESP32-S3-Touch-LCD-1.28-Sch.pdf>.

## Pin map (PCB-side, fixed across batches)

| Pin | Signal       | This project       |
|-----|--------------|--------------------|
| 1   | GND          | **sensor GND**     |
| 2   | VSYS (5V)    | unused — wire 3V3 (pin 6) to PiicoDev sensors instead |
| 3   | RUN / RESET  | unused             |
| 4   | BOOT / GPIO0 | unused             |
| 5   | GND          | unused (pin 1 already covers GND) |
| 6   | 3V3 (ADC_AVDD) | **sensor V+**    |
| 7   | GPIO15       | **sensor SDA**     |
| 8   | GPIO16       | **sensor SCL**     |
| 9   | GPIO17       | spare              |
| 10  | GPIO18       | spare              |
| 11  | GPIO21       | spare              |
| 12  | GPIO33       | spare              |

`firmware/coffee-tank.yaml` substitutions `sda_pin: GPIO15` / `scl_pin: GPIO16` are correct.

## Wire-colour mapping (this specific cable)

Reading left to right (pin 1 → pin 12) on the cable shipped with this board:

| Pin | Signal         | Wire colour    |
|-----|----------------|----------------|
| 1   | **GND**        | **black** (1st) |
| 2   | VSYS (5V)      | red (1st)      |
| 3   | RUN / RESET    | green          |
| 4   | BOOT / GPIO0   | yellow         |
| 5   | GND            | black (2nd)    |
| 6   | **3V3**        | **red** (2nd)  |
| 7   | **GPIO15 (SDA)** | **brown**    |
| 8   | **GPIO16 (SCL)** | **orange**   |
| 9   | GPIO17         | green (2nd)    |
| 10  | GPIO18         | purple         |
| 11  | GPIO21         | blue           |
| 12  | GPIO33         | grey           |

Sanity check: the schematic has GND on pins 1 and 5, and the cable has black on positions 1 and 5; the schematic has power on pins 2 and 6, and the cable has red on positions 2 and 6. Pattern matches → pin 1 is definitely on the left.

## Splice plan

**Keep four wires** (the bold rows above):

| Cable (Waveshare) | PiicoDev (sensor side) | Function |
|-------------------|------------------------|----------|
| black (pin 1)     | black                  | GND      |
| red **2nd** (pin 6) | red                  | 3V3      |
| brown (pin 7)     | blue                   | SDA      |
| orange (pin 8)    | yellow                 | SCL      |

**Snip these 8 close to the connector housing** (unused):
red **1st** (pin 2 — 5V VSYS), green (3), yellow (4), black 2nd (5), green 2nd (9), purple (10), blue (11), grey (12).

> **The two reds are not interchangeable.** Pin 2 (1st red) is 5V VSYS — both the RCWL-9610 ultrasonic and the LIS3DH accel run on 3V3 (max 3.6 V on the LIS3DH; the PiicoDev RCWL is 3.3 V). Pin 6 (2nd red) is 3V3 and is the one we want. The two reds are separated by black + red sequence, so the 3V3 red is sandwiched between **black (pos 5)** and **brown (pos 7)** — use that as your visual landmark.
