// coffee_raw_capture.h
//
// Raw shot data publisher — emits the full per-shot accel/weight/event
// stream to MQTT for offline analysis. Called from coffee-tank.yaml at
// shot finalisation (both real-shot and abort paths).
//
// Design choices:
// • Parallel arrays (not array-of-objects) — ~5× smaller JSON than the
//   verbose form, faster to write in C++, simpler to consume from numpy.
// • Wall-clock window [shot_start − 10 s, shot_end + 5 s] — captures
//   pre-shot ambient (where does noise floor sit?) and post-shot tail
//   (the pump's mechanical wind-down envelope).
// • Chunked over MQTT because esp-mqtt's hardcoded 4 KB buffer caps
//   single-message size. Format per chunk: "<shot_id>|<i>|<n>|<text>".
//   Logger reassembles by concatenating chunks 0..n-1 in order.
// • PSRAM allocation for both the JSON build buffer and the per-chunk
//   send buffer — DRAM headroom is ~50 KB on this build, raw payloads
//   easily reach 40 KB and we don't want to compete with LVGL/WiFi/BLE.
//
// Schema versioning: bump RAW_SCHEMA_VERSION whenever the field layout
// changes, so historical replay tools can branch on it.

#pragma once

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>

#include "esp_heap_caps.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include "esphome/core/application.h"
#include "esphome/components/mqtt/mqtt_client.h"

// LittleFS for on-device shot persistence. Mounted on the "shots"
// partition (see partitions.csv) — survives reboots, broker outages,
// and dashboard downtime. Each shot's raw JSON is written to flash
// FIRST, then published over MQTT — so the device is the canonical
// archive and MQTT is best-effort live-stream for the dashboard.
#include <LittleFS.h>

// HTTP retrieval — register custom routes on the same AsyncWebServer
// instance that ESPHome's web_server: component already runs on port 80.
// Lets the user / their tooling pull stored shot files via curl on
// demand, no MQTT listener required. URI prefixes /shots and /shots/
// don't collide with web_server v3's routes (/, /sensor/..., etc).
#include "esphome/components/web_server_base/web_server_base.h"
#include <ESPAsyncWebServer.h>

// Bounded snprintf into the JSON build buffer. Updates `pos` (caller-
// scoped) and never writes past `cap` (caller-scoped). On truncation,
// pins pos = cap so subsequent appends become no-ops; the receiver
// will see malformed JSON for that one shot but the device keeps going.
//
// Using a macro instead of a generic-variadic-lambda because this
// compiler (esp32-arduino gcc) doesn't accept `auto... args` parameter
// packs in lambdas — it parses them as a single arg silently. Macro
// avoids the issue and the call sites read identically.
#define COFFEE_RAW_APPEND(...) do { \
    if (pos < cap) { \
      int _w = std::snprintf(buf + pos, cap - pos, __VA_ARGS__); \
      if (_w < 0) { /* encoding error, swallow */ } \
      else if ((size_t) _w >= cap - pos) { pos = cap; } \
      else { pos += (size_t) _w; } \
    } \
  } while (0)

namespace coffee_telemetry {

static const char *const RAW_TAG = "rawcap";
// Schema 3: 100 Hz mag-only accel (per-axis x/y/z dropped since the
// sensor is fixed-mounted), parallel weight + flow arrays, events ring,
// and an optional shot_start_utc field (UTC seconds since epoch,
// captured at shot finalise when SNTP is synced — lets the dashboard
// synthesise correct history filenames for shots that arrive only via
// replay-on-reconnect after a broker outage). Field is omitted when
// SNTP hasn't synced; dashboard falls back to receive time.
static constexpr int      RAW_SCHEMA_VERSION = 3;
static constexpr size_t   RAW_BUILD_CAP      = 200000;  // PSRAM JSON build buffer (raised for 100 Hz mag arrays)
static constexpr size_t   RAW_CHUNK_BYTES    = 3500;    // safe under esp-mqtt's 4 KB cap (incl. envelope + protocol)
static constexpr uint32_t RAW_PRE_WINDOW_MS  = 10000;   // ambient context before shot_start
static constexpr uint32_t RAW_POST_WINDOW_MS = 5000;    // wind-down tail after shot_end
static constexpr uint16_t ACCEL_RING_SIZE    = 5000;    // matches on_boot allocation
static constexpr uint16_t WEIGHT_RING_SIZE   = 600;
static constexpr uint8_t  EVENTS_MAX         = 64;

// Persistent storage layout. Partition labelled "shots" in partitions.csv;
// LittleFS mounts it at /littlefs (default). One file per shot, named
// by the firmware's shot_id (== millis() at shot_start, monotonic per
// boot — collisions across reboots are theoretically possible but the
// new file overwrites cleanly with no corruption risk).
//
// Cleanup policy: when free space drops below RAW_FREE_FLOOR, delete
// oldest files (by sorted filename) until free >= RAW_FREE_TARGET.
// Both thresholds intentionally generous so we never block a write.
//
// Capacity: ~4 MB usable / ~50 KB per real shot ≈ 80 shots before cleanup.
static const char *const RAW_SHOTS_DIR    = "/shots";
static const char *const RAW_PARTITION    = "shots";       // partitions.csv label
static constexpr size_t  RAW_FREE_FLOOR   = 50  * 1024;    // start cleanup below this
static constexpr size_t  RAW_FREE_TARGET  = 100 * 1024;    // stop cleanup at this
static constexpr size_t  RAW_PATH_MAX     = 80;

// Type-code → string. Must match the writes in coffee-tank.yaml. Index
// must equal the type byte stored in events_type[]. Add new types at
// the END to preserve historical compatibility (replay tools key on the
// numeric codes recorded in old shot files).
static constexpr const char *RAW_EVENT_NAMES[] = {
    "unknown",         // 0  — never emitted, sentinel
    "shot_start",      // 1  — IDLE→EXTRACT, value = tank_pct_at_start
    "pump_on",         // 2  — accel-detected pump engage, value = mag
    "pump_off_live",   // 3  — accel-detected pump disengage (live), value = mag
    "pump_off_retro",  // 4  — retrospective scan override, value = 0
    "shot_state",      // 5  — state-machine transition, value = new state
    "acaia_tare",      // 6  — Acaia tare event, value = shot_state at trigger
    "acaia_start",     // 7  — Acaia button-start (or auto-start), value = weight_g
    "acaia_stop",      // 8  — Acaia button-stop (or auto-stop), value = weight_g
    "first_drop",      // 9  — first weight rise > 0.5 g, value = weight_g
    "last_drop",       // 10 — synthesised at finalise from last_drop_ms, value = peak_weight_g
    "shot_end",        // 11 — synthesised at finalise, value = final_weight_g
};
static constexpr size_t RAW_EVENT_NAMES_N =
    sizeof(RAW_EVENT_NAMES) / sizeof(RAW_EVENT_NAMES[0]);

// All ring-buffer pointers + sizes packed into one struct so the
// publish_shot_raw() arg list stays manageable. Caller fills this from
// the YAML globals and passes by const-ref.
struct RawShotData {
  // accel ring — magnitude only (HPF'd by LIS3DH at ~11 Hz cutoff at
  // 100 Hz ODR). Schema v1 also carried per-axis x/y/z; v2 dropped
  // them since the sensor is fixed-mounted (axis split is meaningless).
  uint32_t *accel_ts;
  float    *accel_mag;
  uint16_t  accel_count;
  uint16_t  accel_widx;

  // weight ring (g is grams from Acaia BLE, flow is g/s mirror).
  uint32_t *weight_ts;
  float    *weight_g;
  float    *weight_flow;
  uint16_t  weight_count;
  uint16_t  weight_widx;

  // events log (forward-filled, reset at IDLE→EXTRACT).
  uint32_t *events_ts;
  uint8_t  *events_type;
  float    *events_v;
  uint8_t   events_count;

  // shot context (denormalised here for the JSON header section).
  uint32_t shot_start_ms;
  uint32_t shot_start_utc;       // 0 if NTP not synced — field omitted
  uint32_t last_pump_off_ms;     // post retro override (canonical)
  uint32_t live_pump_off_ms;     // pre-retro, for window_hi calculation
                                  // — ensures post-burst tail isn't
                                  // truncated when retro rewinds far
  uint32_t first_drop_ms;        // 0 if never observed
  uint32_t last_drop_ms;         // 0 if never observed
  float    final_weight_g;
  float    peak_flow_g_s;
  float    tank_pct_at_start;
  uint32_t duration_ms;

  // For abort path: whether this shot was rejected and why.
  bool        aborted;
  const char *abort_reason;      // NULL ok if !aborted

  // Capture-pipeline diagnostics — lifetime cumulative counters plus
  // a small ring of recent gaps. All published in accel.diagnostics.
  uint16_t   lis3dh_overruns_total;
  uint8_t    lis3dh_max_fss;
  uint16_t   lis3dh_gap_count_total;
  uint32_t  *lis3dh_gap_ring_ts;
  uint16_t  *lis3dh_gap_ring_ms;
  uint8_t    lis3dh_gap_widx;    // for ring iteration order (oldest is widx)
};

// Resolve event-type byte to a string label. Out-of-range types fall
// through to "unknown" rather than corrupting the JSON.
inline const char *raw_event_name(uint8_t t) {
  return (t < RAW_EVENT_NAMES_N) ? RAW_EVENT_NAMES[t] : "unknown";
}

// Walk a continuous ring buffer in time order and call `visitor(idx)`
// for each entry whose timestamp is in [lo, hi]. The ring is `size`
// entries, write index is `widx`, count is `count` (saturates at size
// once full). `count == size` means the ring has wrapped at least
// once, so the oldest entry is at `widx`; otherwise it's at 0.
template <typename Visitor>
inline void raw_walk_ring(uint32_t *ts, uint16_t count, uint16_t widx,
                          uint16_t size, uint32_t lo, uint32_t hi,
                          Visitor &&visitor) {
  if (ts == nullptr || count == 0) return;
  uint16_t start = (count < size) ? 0 : widx;
  for (uint16_t k = 0; k < count; k++) {
    uint16_t i = (start + k) % size;
    uint32_t t = ts[i];
    if (t >= lo && t <= hi) visitor(i, t);
  }
}

// Build the JSON payload for one shot. Returns the byte length actually
// written (always < cap unless truncated). On truncation we still emit
// what we have — trailing arrays will be malformed JSON and the parser
// on the dashboard side will skip the shot, but other shots aren't
// affected (no shared state across publishes).
inline size_t raw_build_json(char *buf, size_t cap, uint32_t shot_id,
                             const RawShotData &d) {
  const uint32_t shot_start = d.shot_start_ms;
  // Window upper bound uses LIVE pump_off (pre-retro-override) so the
  // post-burst tail isn't truncated when the retrospective scan rewinds
  // pump_off significantly. Fall back to retro value, then to duration,
  // for paths that don't populate live_pump_off_ms.
  uint32_t shot_end_for_window =
      d.live_pump_off_ms ? d.live_pump_off_ms
      : (d.last_pump_off_ms ? d.last_pump_off_ms : shot_start + d.duration_ms);
  // Belt-and-braces: if last_drop landed AFTER our window bound, extend
  // the window to cover it. Two situations this protects against:
  //   1. Normal drainage tail (last_drop is typically 100-2000 ms after
  //      pump_off due to puck drainage + drop-fall surface tension).
  //   2. Retro pump_off bug latching on a preinfusion envelope dip
  //      (shot 52560202 case: pump_off → 2.8 s while real extraction
  //      ran to 28 s). Without this guard the entire extraction's raw
  //      data falls outside window_hi and gets excluded from the JSON,
  //      making the shot unrecoverable. With it, the file still contains
  //      the full extraction even if pump_off is mis-detected — the
  //      shot can be relabelled later from the events ring.
  if (d.last_drop_ms && d.last_drop_ms > shot_end_for_window) {
    shot_end_for_window = d.last_drop_ms;
  }
  const uint32_t window_lo  = shot_start - RAW_PRE_WINDOW_MS;
  const uint32_t window_hi  = shot_end_for_window + RAW_POST_WINDOW_MS;

  size_t pos = 0;

  // ── Header ────────────────────────────────────────────────────────
  COFFEE_RAW_APPEND("{\"shot_id\":\"%u\",\"schema\":%d,"
         "\"shot_start_ms_dev\":%u,"
         "\"window_lo_ms_dev\":%u,\"window_hi_ms_dev\":%u,"
         "\"emit_at_ms_dev\":%u,"
         "\"aborted\":%s",
         (unsigned) shot_id, RAW_SCHEMA_VERSION,
         (unsigned) shot_start,
         (unsigned) window_lo, (unsigned) window_hi,
         (unsigned) millis(),
         d.aborted ? "true" : "false");
  if (d.aborted && d.abort_reason) {
    COFFEE_RAW_APPEND(",\"abort_reason\":\"%s\"", d.abort_reason);
  }
  // shot_start_utc — only emitted if SNTP was synced when the shot
  // started (caller passes 0 if not). Lets the dashboard correctly
  // anchor history filenames for shots that arrive via reconnect
  // replay rather than the live MQTT stream.
  if (d.shot_start_utc != 0) {
    COFFEE_RAW_APPEND(",\"shot_start_utc\":%u", (unsigned) d.shot_start_utc);
  }
  COFFEE_RAW_APPEND(",\"summary\":{\"duration_ms\":%u,\"final_weight_g\":%.2f,"
         "\"peak_flow_g_s\":%.2f,\"tank_pct_at_start\":%.0f,"
         "\"first_drop_ms\":%d,\"last_drop_ms\":%d,"
         "\"pump_off_ms\":%d}",
         (unsigned) d.duration_ms, d.final_weight_g, d.peak_flow_g_s,
         std::isnan(d.tank_pct_at_start) ? -1.0f : d.tank_pct_at_start,
         d.first_drop_ms ? (int)((int32_t)(d.first_drop_ms - shot_start)) : -1,
         d.last_drop_ms  ? (int)((int32_t)(d.last_drop_ms  - shot_start)) : -1,
         d.last_pump_off_ms ? (int)((int32_t)(d.last_pump_off_ms - shot_start)) : -1);

  // ── Accel section ─────────────────────────────────────────────────
  // Magnitude-only (schema v2). Two parallel arrays: t_ms (signed —
  // pre-shot is negative) and mag (HPF'd magnitude in g). Two passes
  // over the ring; each pass is at most ACCEL_RING_SIZE iterations so
  // the cost is bounded. Comma-separated, no trailing comma — `first`
  // tracks whether we've emitted anything yet.
  COFFEE_RAW_APPEND(",\"accel\":{\"hpf_cutoff_hz\":11,\"poll_hz\":100,\"unit_mag\":\"g\"");
  // First pass — count entries in window so consumers can preallocate.
  uint16_t accel_n = 0;
  raw_walk_ring(d.accel_ts, d.accel_count, d.accel_widx, ACCEL_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t /*i*/, uint32_t /*t*/) { accel_n++; });
  COFFEE_RAW_APPEND(",\"n\":%u", accel_n);

  COFFEE_RAW_APPEND(",\"t_ms\":[");
  bool first = true;
  raw_walk_ring(d.accel_ts, d.accel_count, d.accel_widx, ACCEL_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t /*i*/, uint32_t t) {
    COFFEE_RAW_APPEND("%s%d", first ? "" : ",", (int)((int32_t)(t - shot_start)));
    first = false;
  });
  COFFEE_RAW_APPEND("],\"mag\":[");
  first = true;
  raw_walk_ring(d.accel_ts, d.accel_count, d.accel_widx, ACCEL_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t i, uint32_t /*t*/) {
    COFFEE_RAW_APPEND("%s%.4f", first ? "" : ",", d.accel_mag[i]);
    first = false;
  });
  COFFEE_RAW_APPEND("]");

  // Capture-pipeline diagnostics. All counters are LIFETIME cumulative
  // (since boot); compare across shots to see deltas. The gaps array is
  // filtered to entries within the publish window so each shot file
  // shows exactly the dropouts that happened during its capture.
  COFFEE_RAW_APPEND(",\"diagnostics\":{"
                    "\"overruns_total\":%u,"
                    "\"max_fss_lifetime\":%u,"
                    "\"gap_count_total\":%u",
                    (unsigned) d.lis3dh_overruns_total,
                    (unsigned) d.lis3dh_max_fss,
                    (unsigned) d.lis3dh_gap_count_total);
  COFFEE_RAW_APPEND(",\"gaps_in_window\":[");
  first = true;
  if (d.lis3dh_gap_ring_ts != nullptr && d.lis3dh_gap_ring_ms != nullptr) {
    // Walk the 32-entry ring oldest-to-newest. Oldest is at widx (next
    // write position) IF the ring has wrapped, else from index 0. We
    // don't track a "count" for the gap ring (lifetime cumulative is
    // tracked separately), so just walk all 32 slots and skip zeros
    // (uninitialised entries have ts == 0).
    for (uint8_t k = 0; k < 32; k++) {
      uint8_t i = (d.lis3dh_gap_widx + k) % 32;
      uint32_t gt = d.lis3dh_gap_ring_ts[i];
      if (gt == 0) continue;  // uninitialised slot
      if (gt < window_lo || gt > window_hi) continue;
      COFFEE_RAW_APPEND("%s{\"t_ms\":%d,\"ms\":%u}",
                        first ? "" : ",",
                        (int)((int32_t)(gt - shot_start)),
                        (unsigned) d.lis3dh_gap_ring_ms[i]);
      first = false;
    }
  }
  COFFEE_RAW_APPEND("]}}");

  // ── Weight section ────────────────────────────────────────────────
  COFFEE_RAW_APPEND(",\"weight\":{\"unit\":\"g\"");
  uint16_t weight_n = 0;
  raw_walk_ring(d.weight_ts, d.weight_count, d.weight_widx, WEIGHT_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t /*i*/, uint32_t /*t*/) { weight_n++; });
  COFFEE_RAW_APPEND(",\"n\":%u,\"t_ms\":[", weight_n);
  first = true;
  raw_walk_ring(d.weight_ts, d.weight_count, d.weight_widx, WEIGHT_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t /*i*/, uint32_t t) {
    COFFEE_RAW_APPEND("%s%d", first ? "" : ",", (int)((int32_t)(t - shot_start)));
    first = false;
  });
  COFFEE_RAW_APPEND("],\"g\":[");
  first = true;
  raw_walk_ring(d.weight_ts, d.weight_count, d.weight_widx, WEIGHT_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t i, uint32_t /*t*/) {
    COFFEE_RAW_APPEND("%s%.2f", first ? "" : ",", d.weight_g[i]);
    first = false;
  });
  COFFEE_RAW_APPEND("],\"flow\":[");
  first = true;
  raw_walk_ring(d.weight_ts, d.weight_count, d.weight_widx, WEIGHT_RING_SIZE,
                window_lo, window_hi,
                [&](uint16_t i, uint32_t /*t*/) {
    COFFEE_RAW_APPEND("%s%.2f", first ? "" : ",", d.weight_flow[i]);
    first = false;
  });
  COFFEE_RAW_APPEND("]}");

  // ── Events ────────────────────────────────────────────────────────
  // Events are already shot-scoped (reset at IDLE→EXTRACT), so we
  // emit all of them — no window filter needed. Synthesised events for
  // last_drop and shot_end are appended here so the dashboard never
  // has to fish them out of summary.* and the events array is the
  // single source of truth for "what happened during this shot".
  COFFEE_RAW_APPEND(",\"events\":[");
  first = true;
  if (d.events_ts != nullptr) {
    for (uint8_t i = 0; i < d.events_count; i++) {
      COFFEE_RAW_APPEND("%s{\"t_ms\":%d,\"type\":\"%s\",\"v\":%.3f}",
             first ? "" : ",",
             (int)((int32_t)(d.events_ts[i] - shot_start)),
             raw_event_name(d.events_type[i]),
             d.events_v[i]);
      first = false;
    }
  }
  if (d.last_drop_ms != 0) {
    COFFEE_RAW_APPEND("%s{\"t_ms\":%d,\"type\":\"last_drop\",\"v\":%.2f}",
           first ? "" : ",",
           (int)((int32_t)(d.last_drop_ms - shot_start)),
           d.final_weight_g);
    first = false;
  }
  COFFEE_RAW_APPEND("%s{\"t_ms\":%d,\"type\":\"shot_end\",\"v\":%.2f}",
         first ? "" : ",",
         (int)((int32_t)(millis() - shot_start)),
         d.final_weight_g);
  COFFEE_RAW_APPEND("]}");

  return pos;
}

// Chunk the built JSON and publish each chunk to coffee/shot/raw.
// Format per chunk payload: "<shot_id>|<i>|<n>|<chunk_text>"
//   shot_id: ASCII decimal (no quotes; matches the shot_id string used
//            elsewhere in the topic tree)
//   i, n   : ASCII decimal chunk index and total chunk count
//   chunk_text: opaque slice of the JSON bytes, NOT itself parseable
//   The four `|` separators are unambiguous since shot_id is numeric
//   and the JSON itself uses `"` and `:` but never `|`.
//
// Returns number of chunks published (0 on alloc failure).
inline size_t raw_publish_chunks(esphome::mqtt::MQTTClientComponent *mqtt,
                                 uint32_t shot_id,
                                 const char *body, size_t body_len) {
  if (body == nullptr || body_len == 0) return 0;

  size_t n_chunks = (body_len + RAW_CHUNK_BYTES - 1) / RAW_CHUNK_BYTES;

  // Per-chunk send buffer = chunk bytes + envelope ("<id>|<i>|<n>|" =
  // typically 16-20 chars; 64 byte slack is generous).
  char *send = (char *) heap_caps_malloc(RAW_CHUNK_BYTES + 64, MALLOC_CAP_SPIRAM);
  if (!send) {
    ESP_LOGW(RAW_TAG, "send buffer alloc failed");
    return 0;
  }

  for (size_t i = 0; i < n_chunks; i++) {
    size_t off  = i * RAW_CHUNK_BYTES;
    size_t take = (body_len - off > RAW_CHUNK_BYTES) ? RAW_CHUNK_BYTES : (body_len - off);
    int hlen = std::snprintf(send, 64, "%u|%u|%u|",
                             (unsigned) shot_id, (unsigned) i, (unsigned) n_chunks);
    if (hlen < 0) hlen = 0;
    std::memcpy(send + hlen, body + off, take);
    // Construct payload via std::string(data, length) explicitly. The
    // (topic, char*, size_t) publish overload in ESPHome's MQTT client
    // (mqtt_client.cpp:478-481) silently DISCARDS the length argument
    // and constructs MQTTMessage::payload as std::string(const char*),
    // which uses strlen() to find the end. Our send buffer has body
    // bytes + uninitialised PSRAM garbage past it (memcpy doesn't
    // terminate), so strlen walks into the garbage and the published
    // payload has trailing junk bytes (0xa2/0xab/0xad style) appended.
    // The (topic, std::string, qos, retain) overload does the right
    // thing because std::string carries its own length.
    mqtt->publish(std::string("coffee/shot/raw"),
                  std::string(send, (size_t)(hlen + take)), 0, false);
    // Tiny breath so we don't flood the MQTT outbox queue + feed the
    // task watchdog. esp-mqtt queues internally but its outbox has
    // finite slots. Without these yields a long burst of chunks
    // during a real shot's finalisation can exceed the loopTask
    // watchdog (~1.5-2 s budget shared with other components) and
    // safe-reboot the device.
    esphome::App.feed_wdt();
    delay(5);
  }
  heap_caps_free(send);
  return n_chunks;
}

// ─── Persistence ────────────────────────────────────────────────────
//
// Mount LittleFS on the "shots" partition (label set in partitions.csv).
// Format-on-failure handles fresh flashes and partition-table changes.
// Idempotent — safe to call repeatedly; on success returns true and
// leaves LittleFS mounted at /littlefs (default basePath).
//
// LIMITATION: under the current partition table on-device (60 KB
// SPIFFS at the old offset, NOT the new 4 MB "shots" partition),
// LittleFS.begin("shots") will fail because the partition doesn't
// exist with that label. We try the legacy "spiffs" label as a
// fallback so persistence still works in pre-USB-flash state.
// After USB flash with the new partitions.csv, the primary label
// "shots" will succeed.
inline bool persist_init() {
  static bool ready = false;
  if (ready) return true;
  // Try the new partition label first.
  if (LittleFS.begin(true, "/littlefs", 10, RAW_PARTITION)) {
    ESP_LOGI(RAW_TAG, "LittleFS mounted on '%s' partition: total=%uKB used=%uKB",
             RAW_PARTITION,
             (unsigned)(LittleFS.totalBytes() / 1024),
             (unsigned)(LittleFS.usedBytes() / 1024));
    ready = true;
  } else if (LittleFS.begin(true, "/littlefs", 10, "spiffs")) {
    ESP_LOGW(RAW_TAG,
             "LittleFS mounted on legacy 'spiffs' partition: total=%uKB used=%uKB "
             "(USB-flash partitions.csv to expand to %s partition)",
             (unsigned)(LittleFS.totalBytes() / 1024),
             (unsigned)(LittleFS.usedBytes() / 1024),
             RAW_PARTITION);
    ready = true;
  } else {
    ESP_LOGE(RAW_TAG, "LittleFS mount failed on both '%s' and 'spiffs' labels — "
             "persistence DISABLED", RAW_PARTITION);
    return false;
  }
  if (!LittleFS.exists(RAW_SHOTS_DIR)) {
    LittleFS.mkdir(RAW_SHOTS_DIR);
  }
  return true;
}

// Delete oldest files (by sorted name; shot_id from millis() so name
// order ≈ chronological per boot) until free space >= RAW_FREE_TARGET.
// Each pass through the loop reopens the directory because LittleFS
// iterators don't survive deletion. Bounded — worst case deletes
// every file then exits.
inline void persist_cleanup() {
  while (LittleFS.totalBytes() - LittleFS.usedBytes() < RAW_FREE_TARGET) {
    File dir = LittleFS.open(RAW_SHOTS_DIR);
    if (!dir || !dir.isDirectory()) {
      if (dir) dir.close();
      return;
    }
    String oldest;
    File entry;
    while ((entry = dir.openNextFile())) {
      String name = entry.name();
      if (oldest.isEmpty() || name < oldest) oldest = name;
      entry.close();
    }
    dir.close();
    if (oldest.isEmpty()) return;  // empty dir
    char path[RAW_PATH_MAX];
    // openNextFile() returns the basename on most LittleFS impls but
    // some return a full path — handle both.
    if (oldest.startsWith("/")) {
      snprintf(path, sizeof(path), "%s", oldest.c_str());
    } else {
      snprintf(path, sizeof(path), "%s/%s", RAW_SHOTS_DIR, oldest.c_str());
    }
    if (!LittleFS.remove(path)) {
      ESP_LOGW(RAW_TAG, "cleanup: remove failed: %s", path);
      return;
    }
    ESP_LOGI(RAW_TAG, "cleanup: deleted oldest %s", path);
  }
}

// Write the JSON body to /shots/<shot_id>.json. Triggers cleanup
// first if free space is below the floor. Returns true on success.
// Failures are logged but never throw — persistence is best-effort,
// the live MQTT publish still happens.
inline bool persist_write(uint32_t shot_id, const char *body, size_t body_len) {
  if (!persist_init()) return false;
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < RAW_FREE_FLOOR) {
    persist_cleanup();
  }
  char path[RAW_PATH_MAX];
  snprintf(path, sizeof(path), "%s/%u.json", RAW_SHOTS_DIR, (unsigned) shot_id);
  File f = LittleFS.open(path, "w");
  if (!f) {
    ESP_LOGW(RAW_TAG, "persist: open failed: %s", path);
    return false;
  }
  size_t written = f.write((const uint8_t *) body, body_len);
  f.close();
  if (written != body_len) {
    ESP_LOGW(RAW_TAG, "persist: short write %u/%u to %s",
             (unsigned) written, (unsigned) body_len, path);
    return false;
  }
  ESP_LOGI(RAW_TAG, "persist: %s (%uB, free=%uKB)", path,
           (unsigned) body_len,
           (unsigned)((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024));
  return true;
}

// Register HTTP routes on the existing ESPHome web_server's underlying
// AsyncWebServer instance. Two routes:
//
//   GET /shots             — JSON listing of stored shot files with
//                            sizes and partition usage. Use this to
//                            discover what's on the device.
//   GET /shots/<id>.json   — Streams a single shot file directly from
//                            LittleFS (built-in serveStatic, handles
//                            range requests + chunked transfer).
//
// Idempotent — safe to call once at on_boot. The handler captures
// /littlefs/shots/* directly so no extra buffer copies. Failures are
// logged; persistence still works without HTTP retrieval.
//
// Why register here (in firmware) rather than as a separate component:
// keeps the storage producer (persist_write) and storage consumer
// (HTTP routes) in one file with shared constants (RAW_SHOTS_DIR etc).
inline void persist_setup_http(esphome::web_server_base::WebServerBase *web) {
  if (web == nullptr) {
    ESP_LOGW(RAW_TAG, "web_server_base is null — HTTP routes NOT registered");
    return;
  }
  if (!persist_init()) {
    ESP_LOGW(RAW_TAG, "LittleFS not mounted — HTTP routes NOT registered");
    return;
  }

  // Static file serving for /shots/<id>.json. AsyncWebServer's serveStatic
  // streams from the filesystem chunk by chunk so even multi-KB files
  // don't need a full in-memory copy. Cache-control prevents browsers
  // (or curl with --compressed) from caching during active tuning.
  web->get_server()->serveStatic("/shots/", LittleFS, "/shots/")
      .setCacheControl("no-cache");

  // Custom JSON listing handler at /shots (no trailing slash so it
  // doesn't collide with the static handler above). Walks the
  // directory once per request; cheap because LittleFS is in flash
  // and we're talking <100 files at most.
  auto *list = new AsyncCallbackWebHandler();
  list->setUri("/shots");
  list->setMethod(HTTP_GET);
  list->onRequest([](AsyncWebServerRequest *req) {
    String body;
    body.reserve(2048);
    body = "{\"total_kb\":";
    body += String(LittleFS.totalBytes() / 1024);
    body += ",\"used_kb\":";
    body += String(LittleFS.usedBytes() / 1024);
    body += ",\"free_kb\":";
    body += String((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024);
    body += ",\"shots\":[";
    File dir = LittleFS.open(RAW_SHOTS_DIR);
    bool first = true;
    if (dir && dir.isDirectory()) {
      File entry;
      while ((entry = dir.openNextFile())) {
        if (!first) body += ",";
        // openNextFile().name() returns the basename on most LittleFS
        // builds but can return an absolute path; strip leading slash
        // and any /shots/ prefix so the JSON is consistent.
        String name = entry.name();
        if (name.startsWith("/shots/")) name = name.substring(7);
        else if (name.startsWith("/")) name = name.substring(1);
        body += "{\"name\":\"";
        body += name;
        body += "\",\"size\":";
        body += String(entry.size());
        body += "}";
        first = false;
        entry.close();
      }
      dir.close();
    }
    body += "]}";
    AsyncWebServerResponse *res = req->beginResponse(200, "application/json", body);
    res->addHeader("Cache-Control", "no-cache");
    req->send(res);
  });
  web->add_handler(list);

  ESP_LOGI(RAW_TAG, "HTTP routes registered: GET /shots, GET /shots/<id>.json");
}

// Delete /shots/<shot_id>.json. Called from the MQTT on_message handler
// when an ack arrives on coffee/shot/ack/<shot_id>. No-op if the file
// doesn't exist (idempotent — safe if dashboard ever sends a duplicate
// ack or if we've already cleaned up). Logs success / not-found so we
// can audit the ack flow from serial.
inline bool persist_delete(uint32_t shot_id) {
  if (!persist_init()) return false;
  char path[RAW_PATH_MAX];
  snprintf(path, sizeof(path), "%s/%u.json", RAW_SHOTS_DIR, (unsigned) shot_id);
  if (!LittleFS.exists(path)) {
    ESP_LOGD(RAW_TAG, "ack for %u: file already gone (%s)",
             (unsigned) shot_id, path);
    return false;
  }
  bool ok = LittleFS.remove(path);
  if (ok) {
    ESP_LOGI(RAW_TAG, "acked %u: deleted %s (free=%uKB)",
             (unsigned) shot_id, path,
             (unsigned)((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024));
  } else {
    ESP_LOGW(RAW_TAG, "ack for %u: remove failed (%s)",
             (unsigned) shot_id, path);
  }
  return ok;
}

// Publish coffee/shot/raw/complete at QoS 1. This is the durable
// handshake signal: it tells the dashboard "this shot is fully sent;
// if you have all the chunks, ack me; if you don't, ignore — I'll
// retry on next reconnect." QoS 1 means the broker stores it until
// the subscriber receives it, so even a transient dashboard outage
// doesn't lose the completion notification.
inline void publish_complete_marker(esphome::mqtt::MQTTClientComponent *mqtt,
                                    uint32_t shot_id,
                                    size_t n_chunks,
                                    size_t bytes) {
  if (mqtt == nullptr) return;
  char body[96];
  int len = std::snprintf(body, sizeof(body),
                          "{\"shot_id\":%u,\"chunks\":%u,\"bytes\":%u}",
                          (unsigned) shot_id,
                          (unsigned) n_chunks,
                          (unsigned) bytes);
  if (len < 0) return;
  mqtt->publish(std::string("coffee/shot/raw/complete"),
                std::string(body, (size_t) len),
                1,        // QoS 1 — broker holds until delivered
                false);   // not retained — it's a per-event signal, not state
}

// Walk /shots/ and re-publish every persisted file. Called from the
// YAML's mqtt on_connect action. Each file represents an unacked shot
// (acked shots are deleted by persist_delete). The actual chunks go
// out at QoS 0 followed by the QoS-1 completion marker — same flow as
// the live publish, just driven by a file-walk instead of a fresh
// shot's RAM buffer.
//
// Bounded — there's no retry within this call. If the broker drops
// halfway through, the still-on-disk files will be retried on the
// NEXT reconnect (which fires this function again). So each call is
// "publish everything we can right now and stop."
//
// Yields aggressively (App.feed_wdt + delay between files) because
// during a long-broker-outage replay we may have ~10-20 files of
// 30-50 KB each — that's potentially ~1 second of synchronous work
// each, well into WDT-trip territory without breathing.
inline size_t persist_replay_unacked(esphome::mqtt::MQTTClientComponent *mqtt) {
  if (mqtt == nullptr) return 0;
  if (!persist_init()) return 0;

  File dir = LittleFS.open(RAW_SHOTS_DIR);
  if (!dir || !dir.isDirectory()) {
    if (dir) dir.close();
    return 0;
  }

  // Collect filenames first — iterating with openNextFile() while
  // also doing slow MQTT publishes is fragile (some LittleFS impls
  // don't guarantee iterator stability across long pauses). Snapshot
  // the list, close the dir, then process from the snapshot.
  // Cap at 32 to bound stack/memory; if there are more, the rest
  // will be picked up on the next reconnect.
  static constexpr size_t MAX_REPLAY = 32;
  String names[MAX_REPLAY];
  size_t n_files = 0;
  File entry;
  while ((entry = dir.openNextFile()) && n_files < MAX_REPLAY) {
    names[n_files++] = entry.name();
    entry.close();
  }
  dir.close();
  if (n_files == 0) {
    ESP_LOGD(RAW_TAG, "replay: no unacked shots on disk");
    return 0;
  }
  ESP_LOGI(RAW_TAG, "replay: %u unacked shot(s) on disk", (unsigned) n_files);

  // Re-publish buffer — sized to hold any single shot file. Same cap
  // as the build-time buffer in publish_shot_raw.
  char *buf = (char *) heap_caps_malloc(RAW_BUILD_CAP, MALLOC_CAP_SPIRAM);
  if (!buf) {
    ESP_LOGW(RAW_TAG, "replay: PSRAM alloc failed (need %u)",
             (unsigned) RAW_BUILD_CAP);
    return 0;
  }

  size_t replayed = 0;
  for (size_t i = 0; i < n_files; i++) {
    // Reconstruct full path. openNextFile() returns basename or full
    // path depending on LittleFS build — handle both.
    char path[RAW_PATH_MAX];
    if (names[i].startsWith("/")) {
      snprintf(path, sizeof(path), "%s", names[i].c_str());
    } else {
      snprintf(path, sizeof(path), "%s/%s", RAW_SHOTS_DIR, names[i].c_str());
    }

    // Parse shot_id from filename ("12345.json"). Skip files that
    // don't match the pattern.
    String basename = names[i];
    if (basename.startsWith("/shots/")) basename = basename.substring(7);
    else if (basename.startsWith("/")) basename = basename.substring(1);
    long shot_id_l = basename.toInt();
    if (shot_id_l <= 0) {
      ESP_LOGW(RAW_TAG, "replay: skipping unparseable filename %s", path);
      continue;
    }
    uint32_t shot_id = (uint32_t) shot_id_l;

    File f = LittleFS.open(path, "r");
    if (!f) {
      ESP_LOGW(RAW_TAG, "replay: open failed: %s", path);
      continue;
    }
    size_t fsize = f.size();
    if (fsize == 0 || fsize > RAW_BUILD_CAP) {
      ESP_LOGW(RAW_TAG, "replay: size %u out of range for %s",
               (unsigned) fsize, path);
      f.close();
      continue;
    }
    size_t got = f.read((uint8_t *) buf, fsize);
    f.close();
    if (got != fsize) {
      ESP_LOGW(RAW_TAG, "replay: short read %u/%u from %s",
               (unsigned) got, (unsigned) fsize, path);
      continue;
    }

    esphome::App.feed_wdt();
    delay(0);

    size_t chunks = raw_publish_chunks(mqtt, shot_id, buf, fsize);
    publish_complete_marker(mqtt, shot_id, chunks, fsize);
    replayed++;

    ESP_LOGI(RAW_TAG, "replay: re-sent shot %u (%u bytes, %u chunks)",
             (unsigned) shot_id, (unsigned) fsize, (unsigned) chunks);

    // Inter-shot breathing room — replaying a backlog of 10+ shots
    // back-to-back without yielding floods the MQTT outbox and
    // starves the WiFi/LVGL tasks.
    esphome::App.feed_wdt();
    delay(50);
  }

  heap_caps_free(buf);
  return replayed;
}

// Top-level entry point — call from the YAML finalise lambda for both
// real-shot and abort paths. Wraps build + persist + chunk + publish +
// completion marker. Persistence happens BEFORE the MQTT chunks so the
// shot is durable on the device the moment the file lands; the chunks
// + completion marker are the live delivery, and an ack from the
// dashboard will delete the persisted file.
//
// WDT-feeds between every major step: building 5000-sample JSON,
// persisting 50KB to flash, and chunked-publishing 7-15 messages each
// take O(100ms) — without explicit yields the cumulative work runs
// past the loopTask watchdog and reboots the device.
inline void publish_shot_raw(esphome::mqtt::MQTTClientComponent *mqtt,
                             uint32_t shot_id, const RawShotData &d) {
  char *buf = (char *) heap_caps_malloc(RAW_BUILD_CAP, MALLOC_CAP_SPIRAM);
  if (!buf) {
    ESP_LOGW(RAW_TAG, "build buffer alloc failed (need %u in PSRAM)",
             (unsigned) RAW_BUILD_CAP);
    return;
  }
  size_t n = raw_build_json(buf, RAW_BUILD_CAP, shot_id, d);
  esphome::App.feed_wdt();
  delay(0);

  // Persist FIRST — flash write must succeed (or at least be attempted)
  // before the volatile MQTT publish. The device is the canonical
  // archive; MQTT is best-effort live delivery, durability comes from
  // the on-disk file + ack-driven cleanup.
  bool persisted = persist_write(shot_id, buf, n);
  esphome::App.feed_wdt();
  delay(0);

  // MQTT chunks + completion marker. The chunks go at QoS 0 (lossy
  // OK — we have the file on disk to retry), the marker at QoS 1
  // (durable — the dashboard MUST see "shot complete" eventually).
  size_t chunks = 0;
  if (mqtt != nullptr) {
    chunks = raw_publish_chunks(mqtt, shot_id, buf, n);
    publish_complete_marker(mqtt, shot_id, chunks, n);
  }
  ESP_LOGI(RAW_TAG, "shot %u raw: %u bytes, persisted=%d, mqtt_chunks=%u, aborted=%d",
           (unsigned) shot_id, (unsigned) n,
           persisted ? 1 : 0, (unsigned) chunks, d.aborted ? 1 : 0);
  heap_caps_free(buf);
}

}  // namespace coffee_telemetry
