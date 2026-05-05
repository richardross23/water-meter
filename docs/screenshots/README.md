# Screenshots

Drop images here with the filenames below and they'll show up in the
top-level README automatically.

| Filename | What | How to capture | Format |
|----------|------|----------------|--------|
| `hero.jpg` | Device mounted on or beside the espresso machine, dial showing tank %. The README's headline image. | Phone camera, slight angle, machine in frame for context. Daylight or warm kitchen light. | JPEG, ~1200 px wide |
| `dial-idle.jpg` | LCD showing the tank dial in its idle state — water % + status icons + bean/grind subtitle if present | Phone camera, square-on to the round LCD, phone close enough to fill ~70% of frame | JPEG |
| `dial-extracting.jpg` | LCD mid-shot — weight grams + elapsed seconds + flow rate on the same face. Pull a shot, snap during extraction. | Phone camera, same framing as `dial-idle.jpg` | JPEG |
| `dial-diagnostics.jpg` | LCD diagnostics page — text-only WiFi/MQTT/sensor health readout. Swipe left from the dial to reach it. | Phone camera | JPEG |
| `web-tank.png` | Browser screenshot of the device web UI's **Tank** group — Tank Distance, Tank Percent Full, calibration entries, calibrate buttons | macOS: Cmd+Shift+4, region select. Crop to the Tank group panel. | PNG |
| `web-pump.png` | Browser screenshot of the **Pump / Shot Detection** group — Pump Running indicator, Pump Threshold + Pump Engage Count sliders, Accel Magnitude live value | Cmd+Shift+4, region select | PNG |
| `dashboard-shot.png` | Companion dashboard's live shot graph — weight + flow curves over the 25–30 s extraction. Helps people imagine what the firmware feeds into. | Cmd+Shift+4 of the dashboard browser tab | PNG |

## Why phone photos for the LCD

Pixel-perfect framebuffer dumps are possible (see "LVGL framebuffer
dump endpoint" idea in the project's open work) but a real photo of
the device in context — slight glare on the LCD glass, espresso
machine in the background — sells the project better than a clean
synthesised render. Goal: make a reader think "I want one of those
on my machine," not "looks like a software demo."

## Sizing

Aim for ~1200 px on the long edge for hero + dial photos, and
whatever the natural pixel dimensions are for browser screenshots.
GitHub serves both fine and resizes for retina displays.

## File size

Keep under ~500 KB each. Use `cwebp -q 80 in.jpg -o out.webp` or
`sips -s format jpeg -s formatOptions 75 in.jpg --out smaller.jpg`
on macOS if individual files are big.
