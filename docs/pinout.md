# SH1.0 12-pin cable pinout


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

> **The two reds are not interchangeable.** Pin 2 (1st red) is 5V VSYS — both the RCWL-9610 ultrasonic and the LIS3DH accel run on 3V3 (max 3.6 V on the LIS3DH; the RCWL is 3.3 V). Pin 6 (2nd red) is 3V3 and is the one we want. The two reds are separated by black + red sequence, so the 3V3 red is sandwiched between **black (pos 5)** and **brown (pos 7)** — use that as your visual landmark.

## Wiring the RCWL-9610 ultrasonic sensor

The build uses the bare [3.3 V Ultrasonic Distance Sensor from Core Electronics](https://core-electronics.com.au/33v-ultrasonic-distance-sensor.html)
(a packaged RCWL-9610). The PiicoDev-branded variant of the same chip
mounts the transducer at 90° to the PCB, which makes it impossible to
aim straight down at a water surface from a flat tank lid — don't use
that one for this project.

The bare module ships in HC-SR04 compatibility mode (4-pin TRIG/ECHO
header). Two steps to make it speak I²C and join the SH1.0 cable:

### 1. Bridge the I²C-mode solder pads

The RCWL-9610 chip has two solder-jumper pads on the underside of the
module. Bridging both pads with a small blob of solder switches the
chip from HC-SR04 mode (TRIG/ECHO) to I²C mode (SDA/SCL on what were
the TRIG/ECHO pins).

> ⚠️ **TBD: pad location and silkscreen labels.** These vary slightly
> between batches of the bare module. Verify against the chip
> datasheet or use a multimeter in continuity mode against the chip
> pads. PRs welcome with photos of definitive pad layout from a
> known-good build.

### 2. Solder the SH1.0 cable wires to the pin header

After bridging the pads, the four pins on the module's header become
the I²C bus connections. Wire them to the four useful conductors of
the SH1.0 cable (see "Splice plan" above):

| RCWL pin (post-bridge) | SH1.0 wire | Function |
|------------------------|------------|----------|
| VCC | red (2nd, pin 6) | 3.3 V |
| GND | black (1st, pin 1) | GND |
| TRIG → **SDA** | brown (pin 7) | I²C data |
| ECHO → **SCL** | orange (pin 8) | I²C clock |

> ⚠️ **Verify which header pin is which before soldering.** The bare
> module's silkscreen labels the pins for HC-SR04 mode (V / G / T / E)
> but the order on the physical header varies. Continuity-test from
> each pin to the chip's known VCC / GND pads to confirm before
> committing solder. PRs welcome with a definitive answer for the
> Core Electronics SKU.

### 3. Strain-relief

The bare module has no enclosure so the soldered joints are
mechanically fragile. Heat-shrink over the solder points + a dab of
hot-glue on the back of the PCB takes ~2 minutes and saves the joint
from snapping the first time the cable gets tugged.

### 4. Verify on the I²C bus

After flashing, the boot logs should show:

```
[I][i2c.arduino:102]: Found i2c device at address 0x57
```

If 0x57 isn't there: re-check the pad bridges (most common cause —
the chip is still in HC-SR04 mode), confirm 3.3 V on VCC with a
multimeter, and confirm SDA/SCL aren't swapped.
