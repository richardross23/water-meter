Richard's rules and preferences load from the brain (~/brain/LOAD.md); this file holds only what is specific to this repo.

# water-meter

ESPHome firmware for the coffee-machine tank sensor. Read [docs/sensor-notes.md](docs/sensor-notes.md) before touching the distance or calibration logic (use max/p75-p90, never the mean; range a floating diffuse disc, not the water). The public repo must contain no addresses or secrets. The grinder and shot-logger tooling lives in `~/docker/coffee-telemetry`.
