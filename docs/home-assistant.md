# Home Assistant integration

The coffee-tank device speaks ESPHome's native API, so HA discovers
every sensor and number entity automatically — no MQTT discovery
fiddling required.

## Setting up the integration

1. **Add the ESPHome integration in HA**: *Settings → Devices & Services → Add Integration → ESPHome*. Enter the device's IP (mDNS is disabled in the firmware to save flash; check your DHCP server or set a router-side reservation). Port 6053 (default). HA will auto-discover all entities.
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
|---|---|
| `sensor.tank_percent_full` | Dial value (0–100; pegs at 100 in FULL state) |
| `sensor.tank_distance_mm` | Raw RCWL-9610 ultrasonic reading (filtered, in mm) |
| `sensor.scale_weight_g` | Live Acaia weight in grams |
| `sensor.scale_flow` | Live flow rate from Acaia in g/s |
| `binary_sensor.qmi_motion` | Wake-on-Motion line state |
| `light.display_backlight` | Display backlight (controllable) |
| `number.full_display_threshold` | % above which the dial says FULL |
| `text_sensor.last_reset_reason` | Cause of the most recent boot |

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

## More automation ideas (with MQTT shot logging)

- **No-coffee morning nudge** — no shot by 10:00 → reminder.
- **Daily summary** — at 22:00, count of shots and average yield.
- **Out-of-cleaning warning** — count days since last cafiza shot, remind weekly.

These live HA-side and consume the MQTT shot stream; the firmware
doesn't need to know about any of it.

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
      - sensor.scale_weight_g
      - sensor.scale_flow
      - light.display_backlight
```
