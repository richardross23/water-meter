# Changelog

Per-phase progress log. See `README.md` for the full build brief.

## Phase 3 — first clean compile

- VL53L1X external component: brief's `kahrendt/esphome@vl53l1x` is dead (branch removed). Switched to `m5k10/vl53l1x_sensor` (last commit 2026-04-11, actively maintained).
- The fork's API differs from the brief: platform name is `vl53l1x_sensor` (not `vl53l1x`), and `distance_mode` enum is `SHORT|MEDIUM|LONG` (not `LOW|MEDIUM|HIGH` as the README of the fork claims). Using `SHORT` for our 30–200mm tank.
- Temporary placeholder pins `GPIO15`/`GPIO16` for SDA/SCL until Phase 2 wire identification — clearly marked in the YAML.
- First compile: 387s (downloading PlatformIO espressif32@5.4.0, Arduino framework, libs). Ended in a "FAILED" report from PlatformIO before output buffer exhaustion — likely buffer truncation, not a real failure.
- Second compile: 17s, `[SUCCESS]`, RAM 12.6%, Flash 48.8%. `firmware.factory.bin` built.

## Phase 1 — scaffolding

- Repo lives at `~/Documents/github/water-meter/` (deviation from brief, which proposed `~/projects/coffee-tank-sensor/`)
- ESPHome installed via `pipx` instead of Docker
  - **Why:** the brief assumed Plex/*arr were already containerised on this Mac Mini; they are not (Plex runs natively). With no existing Docker stack to match, `pipx` is lighter and gives direct USB access without container device-passthrough.
  - **How:** `python3 -m pip install --user pipx` then `pipx install esphome`
  - **Caveat:** system Python is 3.9.6 (Xcode's), which caps esphome at version 2025.5.2. If a later esphome feature is needed, install a newer Python via Homebrew/python.org and reinstall.
- Original brief preserved as `README.md` with Docker→pipx and path references rewritten in place
- Directory structure created: `firmware/`, `docs/`
- `.gitignore` covers `secrets.yaml`, `.esphome/`, build artefacts, macOS/IDE noise, Claude Code session state
- Starter `firmware/coffee-tank.yaml` written verbatim from brief §7 (GPIO placeholders for SDA/SCL still TBD in Phase 2)
- `firmware/secrets.yaml` written as template — Richard to fill in real WiFi credentials before first flash
