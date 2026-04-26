# Home Assistant integration

Once HA is running on your Mac Mini's Docker stack, the coffee-tank device will integrate natively over its ESPHome API — every sensor and number we've defined becomes a HA entity automatically.

## Setting up the integration

1. **Add the ESPHome integration in HA**: *Settings → Devices & Services → Add Integration → ESPHome*. Enter `coffee-tank.local`. Port 6053 (default). HA will auto-discover all entities.
2. **(Recommended) Add API encryption** so HA's connection is secure. Edit `firmware/coffee-tank.yaml`:
   ```yaml
   api:
     encryption:
       key: !secret api_key
   ```
   And in `firmware/secrets.yaml`:
   ```yaml
   api_key: "32-byte-base64-key-here"
   ```
   Generate a key: `python3 -c "import secrets, base64; print(base64.b64encode(secrets.token_bytes(32)).decode())"`. Reflash, then HA will prompt for the same key.

## Entities you'll see in HA

| Entity | What it is |
|--------|------------|
| `sensor.tank_percent_full` | The dial value (0–100, or 100+with FULL state) |
| `sensor.tank_distance_mm` | Raw VL53L1X reading, post-MAX-filter |
| `sensor.shots_remaining` | Estimated double-shots left in the tank |
| `sensor.scale_weight_g` | Live Acaia weight, grams |
| `sensor.scale_flow` | Live flow rate from Acaia, g/s |
| `light.display_backlight` | Display backlight (controllable) |
| `number.pump_engage_threshold` | Live-tunable IMU threshold |
| `number.full_display_threshold_*` | The %% above which the dial says FULL |
| (IMU accel x/y/z are `internal:` — not exposed to HA, on purpose) |

## Automation: low-water push notification

```yaml
# Drop into your HA automations.yaml
- alias: "Coffee tank low water"
  description: Push when the tank percent drops below 15% for 1+ minute
  trigger:
    - platform: numeric_state
      entity_id: sensor.tank_percent_full
      below: 15
      for: "00:01:00"      # debounce — stop one transient dip from notifying
  condition:
    - condition: time
      after: "06:00:00"     # don't wake you overnight
      before: "23:00:00"
  action:
    - service: notify.mobile_app_<your-phone-id>
      data:
        title: "ECM Synchronika"
        message: "Tank low ({{ states('sensor.tank_percent_full') }}%) — refill before next shot"
        data:
          push:
            sound: default
          tag: coffee-tank-refill   # replaces existing notification rather than stacking
```

`mobile_app_<your-phone-id>` is whatever HA assigned when you installed the Companion app on your phone — check *Settings → Devices*.

## More automation ideas (once MQTT shot logging is up)

- **No-coffee-yet morning nudge**: if no shot pulled by 10:00, optional reminder.
- **Daily summary**: at 22:00, "you pulled N shots today, average Xs preinfusion, average Yg yield".
- **Long preinf alert**: if last shot's preinf > 15s, "puck might be stale or grind too fine".
- **Out-of-cleaning-cycle warning**: count days since last cafiza shot, remind weekly.

These all live HA-side once shot records are flowing into MQTT. The firmware doesn't need to know about any of it.

## Dashboard cards

Once entities are in HA, a useful Lovelace card:

```yaml
type: vertical-stack
cards:
  - type: gauge
    entity: sensor.tank_percent_full
    min: 0
    max: 100
    severity:
      green: 50
      yellow: 25
      red: 0
  - type: entities
    title: Coffee tank
    entities:
      - sensor.tank_distance_mm
      - sensor.shots_remaining
      - sensor.scale_weight_g
      - sensor.scale_flow
      - light.display_backlight
```

That gives you a coffee-machine card on whatever dashboard you put it in.
