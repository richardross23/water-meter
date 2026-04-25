# SH1.0 12-pin cable pinout

Connector: header **P2** on the Waveshare ESP32-S3-Touch-LCD-1.28-B (labelled `GPIO_OUT` in the schematic). Pin assignments are derived from the official Waveshare schematic at <https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-1.28/ESP32-S3-Touch-LCD-1.28-Sch.pdf>.

## Pin map (PCB-side, fixed across batches)

| Pin | Signal       | This project       |
|-----|--------------|--------------------|
| 1   | GND          | **sensor GND**     |
| 2   | VSYS (5V)    | unused — don't wire to VL53L1X (would damage it) |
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

## Wire-colour mapping (cable-side, varies per batch)

The 12-wire harness shipped with the board has 12 different-coloured wires. The colour-to-pin order is unique per cable batch, so the mapping below is for *this specific cable*.

| Pin | Signal       | Wire colour | Joins PiicoDev wire |
|-----|--------------|-------------|---------------------|
| 1   | GND          | _TBD_       | Black               |
| 6   | 3V3          | _TBD_       | Red                 |
| 7   | GPIO15 (SDA) | _TBD_       | Blue                |
| 8   | GPIO16 (SCL) | _TBD_       | Yellow              |

The other 8 wires (pins 2, 3, 4, 5, 9, 10, 11, 12) get snipped off close to the housing — they're unused for this project.

## How the colours are identified (no multimeter needed)

1. Look at the SH1.0 cable's plastic housing. There is a keyway on one side and pin numbering on the housing — pin 1 is marked with a small triangle, dot, or "1" stamp. (Or: with the keyway facing up and the wires entering the housing toward you, pin 1 is conventionally on the left.)
2. Without removing the housing, sight down the connector and read the wire colours in order from pin 1 to pin 12.
3. We only care about the colours on pins 1, 6, 7, 8.

If the keyway / marker is ambiguous, photographing the connector from straight above with a phone camera and zooming in is enough.
