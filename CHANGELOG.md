# Changelog

Per-phase progress log. See `README.md` for the full build brief.

## Phase 1 — scaffolding (in progress)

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
