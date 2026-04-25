# Morning notes — Pass 4 (Acaia Lunar BLE)

> Written 2026-04-26 ~02:00 while you were asleep, after you left bypass on. Read before going further. Skim this, then the section "What you need to do" near the bottom.

## What got built

Firmware now talks BLE to your Acaia Lunar, detects shots from a combination of pump vibration (IMU) + weight rise (scale), maintains a state machine through preinfusion → extracting → settling → done, and flips the dial display into "shot mode" for the duration. Everything is committed and pushed to `main`. The board is currently running the Pass 4 firmware (OTA was successful and API stayed up post-reboot).

What's working in firmware:

- Water-level dial + everything from Passes 1–3 (dial, IMU backlight, touch gestures) — all still functioning.
- BLE Lunar client, but **not yet connecting** because the MAC address is a placeholder.
- Shot state machine + display-mode switching — runs against IMU-detected pump events even without the scale connected. So even before you set the MAC, you'll see the centre digit turn into a shot timer when the pump runs.
- Each completed shot logs an `INFO` summary line over OTA logs:
  ```
  [shot] DONE | pump=27.4s preinf=6.8s final=36.1g peak=1.92g/s tank=73%
  ```
  …of course `final=` and `peak=` will be 0 until the scale is paired.

## What you need to do

### 1. Find the Lunar's MAC address

Power on your Lunar. With the firmware running on the coffee-tank device, stream logs:

```bash
esphome logs firmware/coffee-tank.yaml --device coffee-tank.local
```

Watch for lines like:

```
[ble_adv] Found device 11:22:33:AA:BB:CC RSSI=-50 ... name='LUNAR'
```

(Or `'PROCH'` — Lunar's BLE name varies by firmware revision.) Copy the MAC.

### 2. Set the MAC and reflash

In `firmware/coffee-tank.yaml`, find:

```yaml
acaia_mac: "00:00:00:00:00:00"
```

Replace with the real MAC. Then:

```bash
esphome run firmware/coffee-tank.yaml --device coffee-tank.local
```

After it lands, the BLE client will connect (you'll see this in the logs). The dial subtitle will start showing live weight when you place something on the scale, and shot mode will engage automatically when you pull a shot.

### 3. (Later, separate session) Stand up the MQTT broker

Read [`docs/mqtt-architecture.md`](mqtt-architecture.md) — full topic structure, message schemas, Docker Compose recipe for Mosquitto, a 30-line Python receiver, and a sketch of a Plotly-based live-graph web UI. None of this is implemented in this repo on purpose; you said you'd put it in your existing compose stack.

When the broker is up, add this block to `firmware/coffee-tank.yaml`:

```yaml
mqtt:
  broker: 192.168.1.X      # your NAS / Mac Mini IP
  port: 1883
  discovery: false
  client_id: coffee-tank
```

…then we add the publish actions on shot start / sample / end. There are stubbed `// TODO mqtt:` comments at the relevant places in the firmware ready to be activated.

## What I'm not 100% sure about

A few things I made calls on without your input — flag any you'd want to revisit:

1. **Lunar firmware compatibility.** The `open-lcc/esphome-acaia-component` is tested against Lunar 2021 (model AL008). If your Lunar is older (white original Lunar, ~2017–2020), the BLE protocol differs slightly and it may not work without patches. Confirmation comes from whether you see the BLE connection succeed in logs after step 2.

2. **Pump-vibration thresholds for shot detection.** Engage at vibration_score `>0.04 G`, disengage at `<0.015 G`. These are guesses based on the bench numbers we saw earlier (stationary ~0.003, taps ~0.05). Real pump vibration is likely 0.1–1.0 G, well above engage threshold. If you find shots are starting/ending at the wrong moments, those numbers in the IMU lambda are easy to tune.

3. **First-drop threshold of 0.5 g.** Some scales don't tare to exactly zero; if your Lunar idles at 0.2–0.3 g residual, this is fine. If the threshold gets tripped by noise before the actual first drop, raise to 1.0 g.

4. **Display layout in shot mode.** I went with: centre digit = elapsed seconds (`12.3s`), subtitle = current weight (`23.5g`). Some folks prefer the opposite priority. Easy to swap.

5. **Settling window of 5 s.** Pump off → wait 5 s → finalize shot. Long enough to capture all post-pump drips on a paddle E61. If you notice the timer keeps running too long after the pump stops, drop to 3 s.

## Memory headroom

After Pass 4, flash is at **85.6%** (was 56% before BLE). One more major feature might fit; two definitely won't without compromises. If we want to squeeze headroom back later, biggest wins are:

- Trim glyph sets on `font_small` and `font_tiny` to only used characters
- Drop unused IMU gyro support (we're only using accel)
- Disable BT Classic (already done — ESP32-S3 only has BLE)
- Move from Arduino framework to ESP-IDF (~15–20% flash saving but bigger rewrite)

None of these are urgent yet — just noting the runway.

## Recovery if things go sideways

If the device hangs or won't OTA after you set the real MAC:

1. Power-cycle (unplug USB-C, count to 3, replug).
2. You have a 60 s safe-mode window post-boot when OTA still works.
3. Roll back to Pass 3 (the last-known-good before BLE):
   ```bash
   git checkout d2606c1 firmware/coffee-tank.yaml
   esphome run firmware/coffee-tank.yaml --device coffee-tank.local
   git checkout main firmware/coffee-tank.yaml   # restore Pass 4 source after rollback flash
   ```

Pass 3 firmware works perfectly without BLE — you've used it tonight.
