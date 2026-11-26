# Shot Logging — Broker + Receiver Architecture

> **Status:** shipped. The firmware publishes shot lifecycle + per-sample
> weight + a chunked raw-archive stream to MQTT, with an ack handshake
> so a broker outage during a shot doesn't lose data — files persist on
> the device's LittleFS partition until acked. See `firmware/packages/mqtt.yaml`
> for the broker config and `firmware/coffee_raw_capture.h` for the
> per-shot payload schema.

## Goal

Capture every espresso shot as a structured time series:

- Pump-on timestamp
- Time-to-first-drop (preinfusion duration)
- Live weight samples at ~10 Hz throughout the pour
- Final weight, peak flow rate, total duration
- Tank water % at shot start (free correlation, lives on the same device)

…and stream it in real time to a server on the home network so a
dashboard can render the curve as the shot is being pulled.

## Why MQTT

- Pub/sub gives live and historical consumers from the same stream:
  one process renders a live graph, another writes to permanent storage,
  a third forwards to Home Assistant — none coupled to the firmware.
- Tiny per-message overhead (vs HTTP-per-sample) — at 10 Hz with
  ~30 B payloads this is ~300 B/s, irrelevant on a LAN.
- Mosquitto runs as a single static binary, ~5 MB RAM, nothing exotic.
- Plays well with Docker Compose alongside Plex / *arr / etc.

The previously-considered alternative — HTTP POST per sample —
saturates the network with TCP handshakes and gives no broadcast
fan-out. The other alternative — buffer in firmware, POST a single
JSON blob at shot end — works but loses the live-graph capability and
loses everything if the device crashes mid-shot.

## Topic structure

All topics are namespaced under `coffee/` so the same broker can be
used for unrelated home automation messages without collisions.

| Topic                        | Retain | Cadence       | Purpose |
|------------------------------|--------|---------------|---------|
| `coffee/scale/weight`        | no     | ~10 Hz, always when scale is connected | Live weight stream — useful even when not pulling a shot (tare, brewing scales, etc) |
| `coffee/scale/flow`          | no     | ~10 Hz | Live flow rate (g/s) — moving-average computed on-device |
| `coffee/scale/connected`     | yes    | on connect/disconnect | Boolean — is the BLE link alive |
| `coffee/shot/start`          | no     | once per shot | Shot has begun (pump on detected) |
| `coffee/shot/sample`         | no     | ~10 Hz during shot | Per-sample records for the live graph |
| `coffee/shot/end`            | no     | once per shot | Final summary including the entire sample buffer |
| `coffee/water/pct`           | yes    | on change | Water tank percentage (already exposed via the API; mirrored here for grinder + scale services to read) |
| `coffee/grinder/last`        | yes    | once per grind | Newest grind seen by the grinder bridge; the receiver attaches it to the next shot |
| `coffee/grinder/report`      | yes    | once a day    | Morning sync result, pushed to a phone by Home Assistant |
| `coffee/grind/advice`        | yes    | once per shot | Trend-based grind advice for the shot just saved; this firmware subscribes and shows it on the post-shot screen |

`retain: yes` on connection-state and tank-pct topics so a fresh
subscriber gets the current state immediately. The `coffee/grinder/*`
topics come from the grinder bridge in
[coffee-telemetry](https://github.com/richardross23/coffee-telemetry/blob/main/tools/README.md#live-sync),
not from this firmware. `coffee/grind/advice` comes from that repo's shot
logger; see its
[docs/grind-advice.md](https://github.com/richardross23/coffee-telemetry/blob/main/docs/grind-advice.md).

## Message schemas

All payloads are JSON. Timestamps are ISO 8601 with timezone
(generated server-side from the receive time, not on-device — the
ESP32 doesn't have a battery-backed RTC).

### `coffee/shot/start`
```json
{
  "shot_id": "1730981234567",
  "tank_pct_at_start": 73,
  "device": "coffee-tank"
}
```
`shot_id` is just the millis() value at pump-on, prefixed by the
device name on the receiver to disambiguate multi-machine setups.

### `coffee/shot/sample`
```json
{
  "shot_id": "1730981234567",
  "t_ms": 4250,
  "weight_g": 7.4,
  "flow_g_s": 1.6
}
```
`t_ms` is milliseconds since `shot_start_ms`. The receiver builds the
absolute time from the start record's wall clock plus this offset.

### `coffee/shot/end`
```json
{
  "shot_id": "1730981234567",
  "duration_s": 27.4,
  "preinfusion_s": 6.8,
  "first_drop_at_ms": 6800,
  "final_weight_g": 36.1,
  "peak_flow_g_s": 1.9,
  "tank_pct_at_start": 73,
  "samples": [
    {"t_ms": 0,    "w": 0.0},
    {"t_ms": 200,  "w": 0.0},
    {"t_ms": 7000, "w": 0.6},
    ...
  ]
}
```
The `samples` array makes `coffee/shot/end` self-contained — a
receiver that subscribed late or missed live samples can still recover
the whole shot from this single record.

### `coffee/scale/weight` / `coffee/scale/flow`
Plain numeric strings (e.g. `"7.4"`) — these are mirrored from the
ESPHome sensor states for convenience. Don't rely on these for shot
reconstruction; use `coffee/shot/sample` instead.

## Broker — Docker Compose recipe

Drop into the existing compose file alongside Plex / *arr:

```yaml
services:
  mosquitto:
    image: eclipse-mosquitto:2
    container_name: mosquitto
    restart: unless-stopped
    ports:
      - "1883:1883"      # MQTT
      - "9001:9001"      # WebSockets — for the live UI in a browser
    volumes:
      - ./mosquitto/config:/mosquitto/config
      - ./mosquitto/data:/mosquitto/data
      - ./mosquitto/log:/mosquitto/log
```

`mosquitto/config/mosquitto.conf`:
```
listener 1883
listener 9001
protocol websockets

# Anonymous LAN-only deployment. Add `password_file` later if exposing
# beyond the home network.
allow_anonymous true
persistence true
persistence_location /mosquitto/data/

# Keep the last 1000 messages on the shot/* topics on disk so a viewer
# that comes online after a shot can replay it.
autosave_interval 30
```

For auth in v2: generate a password file with `mosquitto_passwd`,
mount it via a `password_file` directive, and in the firmware
substitute `mqtt_username` / `mqtt_password`.

## Firmware — MQTT setup

MQTT is wired up via the `mqtt` package. To use it, include
`packages/mqtt.yaml` in your top-level YAML (it's already in
`coffee-tank.yaml` and `examples/water-tank-headless.yaml`) and set
the broker IP via the `mqtt_broker` entry in `secrets.yaml`. To run
fully offline, just drop the `mqtt:` line from your packages list —
no other config changes needed.

Publish points are wired in the relevant feature packages:
`tank_ultrasonic.yaml` for `coffee/water/pct`, `_full.yaml`'s shot
finalise lambda for `coffee/shot/start` / `coffee/shot/end` /
`coffee/shot/sample`, and `coffee_raw_capture.h` for the chunked
raw archive on `coffee/shot/raw` + the QoS-1 `coffee/shot/raw/complete`
marker.

## Receiver — minimum viable logger

A tiny Python script that subscribes to `coffee/shot/end` and writes
one JSON file per shot. Could run alongside Mosquitto in compose.

```python
# logger.py
import json, datetime
import paho.mqtt.client as mqtt

OUT = "/data/shots"

def on_message(client, userdata, msg):
    if msg.topic == "coffee/shot/end":
        payload = json.loads(msg.payload)
        ts = datetime.datetime.now(datetime.UTC).isoformat()
        path = f"{OUT}/{ts}_{payload['shot_id']}.json"
        with open(path, "w") as f:
            json.dump(payload, f, indent=2)
        print(f"saved {path}")

c = mqtt.Client()
c.on_message = on_message
c.connect("mosquitto", 1883)
c.subscribe("coffee/shot/end")
c.loop_forever()
```

Compose entry:
```yaml
  shot-logger:
    image: python:3-slim
    command: sh -c "pip install paho-mqtt && python /app/logger.py"
    volumes:
      - ./logger:/app
      - ./shots:/data/shots
    depends_on: [mosquitto]
    restart: unless-stopped
```

Stored shots go into `./shots/*.json`, one file per shot — easy to
introspectable — `cat`, `jq`, anything.

## Live UI — sketch

Single-page HTML served by anything (could be a Caddy container in the
same compose). Connects to Mosquitto on port 9001 (WebSockets),
subscribes to `coffee/shot/sample`, draws the live curve.

```html
<!doctype html>
<html><head>
<script src="https://cdn.jsdelivr.net/npm/mqtt/dist/mqtt.min.js"></script>
<script src="https://cdn.plot.ly/plotly-2.x.min.js"></script>
</head><body>
<div id="g" style="width:100%;height:600px"></div>
<script>
const samples = [{t: [], w: [], f: []}];
Plotly.newPlot('g', [
  {y: [], name: 'Weight (g)', mode:'lines'},
  {y: [], name: 'Flow (g/s)', yaxis: 'y2', mode:'lines'},
], {
  xaxis: {title: 'Seconds since pump-on'},
  yaxis: {title: 'Weight (g)'},
  yaxis2: {title: 'Flow (g/s)', overlaying: 'y', side: 'right'},
});

const c = mqtt.connect('ws://192.168.1.X:9001');
c.subscribe('coffee/shot/sample');
c.subscribe('coffee/shot/start');
c.subscribe('coffee/shot/end');
c.on('message', (topic, msg) => {
  const m = JSON.parse(msg);
  if (topic === 'coffee/shot/start') {
    Plotly.restyle('g', {x: [[]], y: [[]]}, [0, 1]);
  } else if (topic === 'coffee/shot/sample') {
    const t = m.t_ms / 1000;
    Plotly.extendTraces('g', {
      x: [[t], [t]],
      y: [[m.weight_g], [m.flow_g_s]],
    }, [0, 1]);
  }
});
</script></body></html>
```

Bare-bones, ~30 lines. Two traces: live weight (g) on the primary axis,
flow rate (g/s) on the secondary. Cleared on each `coffee/shot/start`.

## Future extensions

- **Shot quality scoring**: server-side analysis of the curve. Sudden
  flow spikes = channeling. Plateau before target weight = soft puck.
- **Extraction yield**: shots now carry the grinder's measured dose,
  so the receiver could store dose-extraction-yield.
- **HA notification**: subscribe HA to `coffee/shot/end`, fire a
  notification with shot stats. Optional, since the device's local
  display already shows the result.
