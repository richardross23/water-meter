# MQTT firmware patch — apply when broker is live

> **Status:** ready-to-apply patch. Holds the changes needed in
> `firmware/coffee-tank.yaml` to wire up MQTT publishing once the
> Mosquitto broker is running on the Mac. See `mqtt-architecture.md` for
> the broader design.

## Apply order

1. Confirm Mosquitto is reachable from the LAN (`mosquitto_pub` round-trip works).
2. Add `mqtt_broker` to `firmware/secrets.yaml`:
   ```yaml
   mqtt_broker: "192.168.1.XXX"   # Mac Mini's LAN IP
   ```
3. Apply the YAML changes below.
4. `esphome run firmware/coffee-tank.yaml --device coffee-tank.local --no-logs`
5. Open the live UI dashboard, pull a shot, watch the curve render in real time.

## YAML changes

### 1. Add the `mqtt:` block (paste alongside `api:` and `ota:`):

```yaml
# MQTT — used for real-time shot telemetry to the home server.
# Connection failures are silent retry; the device is fully functional
# without a broker (it just doesn't publish anywhere).
mqtt:
  broker: !secret mqtt_broker
  port: 1883
  client_id: coffee-tank
  discovery: false                 # HA uses native API, not MQTT discovery
  topic_prefix: coffee/device      # auto-published sensor states land here
  birth_message:
    topic: coffee/device/state
    payload: online
    retain: true
  will_message:
    topic: coffee/device/state
    payload: offline
    retain: true
  on_connect:
    # Republish current tank % on connect so a fresh subscriber gets it
    # immediately (the retained message handles this for late subscribers
    # too — belt-and-braces).
    - mqtt.publish:
        topic: coffee/water/pct
        retain: true
        payload: !lambda |-
          static char buf[8];
          snprintf(buf, sizeof(buf), "%.0f", id(tank_pct).state);
          return buf;
```

### 2. Override per-entity topics where the architecture doc specifies a custom path

In each sensor block, add `state_topic` to override the default
`coffee/device/<id>/state`:

```yaml
sensor:
  - platform: template
    name: "Tank Percent Full"
    id: tank_pct
    state_topic: coffee/water/pct      # <-- ADD
    ...

  - platform: template
    name: "Scale Weight (g)"
    state_topic: coffee/scale/weight   # <-- ADD
    ...

  - platform: acaia
    weight:
      id: scale_weight_kg
      name: "Scale Weight"
      state_topic: coffee/scale/weight_kg   # <-- ADD (kg version, internal)
      ...
    flow:
      id: scale_flow
      name: "Scale Flow"
      state_topic: coffee/scale/flow        # <-- ADD
      ...
```

### 3. Publish shot events (start / end)

In the **scale weight filter lambda** (`platform: acaia` → `weight:` →
`filters:` → `lambda:`), find the IDLE→EXTRACTING transition block and
add an `mqtt.publish_json`-style call. Since ESPHome lambdas don't have
direct MQTT actions, we use the global mqtt client object:

Inside the `if (st == 0 && g > 1.0f && delta > 0.1f && delta < 5.0f)`
branch, append after the existing `id(shot_start_ms) = ...` line:

```cpp
char json[160];
snprintf(json, sizeof(json),
  "{\"shot_id\":\"%u\",\"tank_pct_at_start\":%.0f,\"device\":\"coffee-tank\"}",
  (unsigned) id(shot_start_ms),
  std::isnan(id(tank_pct_at_shot_start)) ? -1.0f : id(tank_pct_at_shot_start));
id(mqtt_client).publish("coffee/shot/start", json);
```

In the **IMU loop's scale-driven shot finalise block** (`if (id(shot_state) == 2 && (millis() - id(pump_off_ms)) > 5000)`),
in the *non-discarded* branch (`else` clause where shot_state → 4), append:

```cpp
char json[256];
snprintf(json, sizeof(json),
  "{\"shot_id\":\"%u\",\"duration_s\":%.1f,\"final_weight_g\":%.1f,"
  "\"peak_flow_g_s\":%.2f,\"tank_pct_at_start\":%.0f}",
  (unsigned) id(shot_start_ms),
  duration / 1000.0f,
  final_g,
  peak,
  std::isnan(tankp) ? -1.0f : tankp);
id(mqtt_client).publish("coffee/shot/end", json);
```

### 4. Give the mqtt component an `id` so lambdas can call it

In the `mqtt:` block from step 1, add `id: mqtt_client` at the top so
the `id(mqtt_client).publish(...)` calls resolve.

## Notes

- We don't publish per-sample shot records from firmware. The receiver
  subscribes to `coffee/scale/weight` continuously and slices between
  `shot/start` and `shot/end` markers — same end result, no firmware
  ring-buffer needed.
- `tank_pct_at_start` uses `-1` to signal "no reading" since JSON has no
  obvious sentinel for NaN. Receiver should treat `< 0` as null.
- The `coffee/device/state` birth/will messages let the dashboard show
  device online/offline at a glance.
