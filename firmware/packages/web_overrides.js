// coffee-tank web_server v3 theme + tooltips
// ─────────────────────────────────────────────────────────────────
// "Italian Dark Roast Cabinetry" theme. The bundled UI is Lit web
// components with open shadow DOM. Outer-document CSS doesn't
// penetrate shadow boundaries (except inheritable properties + CSS
// custom properties), so the visual theme is delivered by injecting
// a <style> element into every shadow root. MutationObserver catches
// new roots as they appear (Vue-style re-renders, tab switches).
//
// Also adds native browser tooltips on hover for the cryptic
// pump-tuning entities (see TOOLTIPS dict).
//
// Loaded as ES module from /0.js after the bundled app.

// ════════════════════════════════════════════════════════════════
// Shadow-DOM theme styles
// ════════════════════════════════════════════════════════════════

const THEME_CSS = `
  /* All values reference custom properties defined on :root in
   * /0.css. Custom properties cascade through shadow boundaries
   * so var(--crema) resolves correctly inside any shadow root. */

  :host, * {
    box-sizing: border-box;
  }

  /* ── Base typography flowing into shadow ── */
  /* Force DM Sans on every element in the shadow root — the bundle
   * sets monospace,system-ui,Helvetica,Roboto,Oxygen,Ubuntu,sans-serif
   * with !important on its :root, which we can't override from outer
   * CSS via cascade alone. Universal selector + !important wins. */
  :host, :host *, * {
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
  }
  :host {
    color: var(--text-primary, #f3e6d3) !important;
    font-optical-sizing: auto;
    font-variant-numeric: tabular-nums;
    /* Re-define inside every shadow root: the bundle's components set
     * their own --primary-color: #03a9f4 on :host, which beats anything
     * we declare on outer-document :root. Reasserting on :host here
     * inside the shadow CSS wins because we're at the same scope. */
    --primary-color: var(--crema, #d4a574) !important;
  }
  /* Mono only where we explicitly want it */
  input[type=number], input[type=text],
  .range-value span, .range, label,
  .logs, .logs * {
    font-family: var(--font-mono, 'JetBrains Mono', ui-monospace, monospace) !important;
  }

  /* ── HEADER ── */
  /* The bundle wraps the title in some structure — boost it visually */
  h1, h2, h3, .title, [class*="header"] {
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
    font-weight: 500 !important;
    letter-spacing: -0.025em !important;
    color: var(--text-primary, #f3e6d3) !important;
  }

  /* ── TAB NAVIGATION ── */
  .tab-header {
    display: flex !important;
    gap: 4px !important;
    padding: 0 16px !important;
    border-bottom: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
    background: transparent !important;
    margin-bottom: 16px !important;
  }
  .tab-header > * {
    padding: 12px 20px !important;
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
    font-weight: 500 !important;
    font-size: 0.95rem !important;
    letter-spacing: 0.02em !important;
    color: var(--text-muted, #93745a) !important;
    cursor: pointer !important;
    border: none !important;
    background: transparent !important;
    position: relative !important;
    transition: color var(--duration, 300ms) var(--easing) !important;
  }
  .tab-header > *:hover {
    color: var(--text-secondary, #d4ba99) !important;
  }
  .tab-header > *.active,
  .tab-header > *[selected],
  .tab-header > *.selected {
    color: var(--crema, #d4a574) !important;
  }
  /* Crema underline on active tab — like a coffee ring on a saucer */
  .tab-header > *.active::after,
  .tab-header > *[selected]::after,
  .tab-header > *.selected::after {
    content: '' !important;
    position: absolute !important;
    bottom: -1px !important;
    left: 16px !important;
    right: 16px !important;
    height: 2px !important;
    background: var(--crema, #d4a574) !important;
    border-radius: 2px 2px 0 0 !important;
    box-shadow: 0 0 8px var(--crema-glow, rgba(212,165,116,0.32)) !important;
  }

  /* ── ENTITY ROWS as cards ── */
  /* IMPORTANT: do NOT use !important on min-height here — the bundle
   * sets .entity-row.expanded { min-height: 240px } to grow the row
   * when the user clicks to reveal the chart. Our !important would
   * win that cascade and trap the row at 56px. Plain min-height
   * (no !important) lets the expanded state take over. */
  .entity-row {
    background: var(--bg-elevated, #14100a) !important;
    border: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
    border-radius: var(--radius-md, 10px) !important;
    margin: 8px 0 !important;
    padding: 14px 18px !important;
    box-shadow: var(--shadow-sm), var(--shadow-inset) !important;
    /* Include min-height in the transition so chart expansion animates */
    transition:
      border-color var(--duration, 300ms) var(--easing),
      box-shadow var(--duration, 300ms) var(--easing),
      transform var(--duration, 300ms) var(--easing),
      background var(--duration, 300ms) var(--easing),
      min-height var(--duration, 300ms) var(--easing) !important;
    min-height: 56px;  /* no !important — see above */
    /* Override the bundled alternating-row stripe */
    background-color: var(--bg-elevated, #14100a) !important;
  }
  .entity-row:nth-child(2n) {
    background-color: var(--bg-elevated, #14100a) !important;
  }
  .entity-row:hover {
    border-color: var(--line-medium, rgba(168,117,76,0.22)) !important;
    background: var(--bg-elevated-2, #1d1610) !important;
    box-shadow: var(--shadow-md), var(--shadow-crema), var(--shadow-inset) !important;
    transform: translateY(-1px) !important;
  }
  /* When expanded (chart open), explicitly preserve the bundle's
   * expanded height so our card-card hover transform doesn't
   * shrink-and-translate into the chart pane. Slightly taller
   * than the default 240px so chart + entity row both have room. */
  .entity-row.expanded {
    min-height: 280px !important;
    transform: none !important;
    background: var(--bg-elevated-2, #1d1610) !important;
    border-color: var(--line-medium, rgba(168,117,76,0.22)) !important;
    box-shadow: var(--shadow-md), var(--shadow-crema), var(--shadow-inset) !important;
  }
  /* The chart canvas inside an expanded row — give it breathing room
   * and a slightly inset look against the warm card background. */
  .entity-row.expanded canvas,
  .entity-row.expanded [class*="chart"] {
    background: var(--bg-deep-shadow, #050302) !important;
    border-radius: var(--radius-sm, 4px) !important;
    padding: 4px !important;
  }

  /* Icon column — round amber chip */
  .entity-row > :nth-child(1) {
    flex: 0 0 40px !important;
    color: var(--crema, #d4a574) !important;
    line-height: 40px !important;
    text-align: center !important;
  }
  .entity-row iconify-icon {
    color: var(--crema, #d4a574) !important;
    filter: drop-shadow(0 0 4px var(--crema-glow, rgba(212,165,116,0.32)));
  }

  /* Name column */
  .entity-row > :nth-child(2) {
    flex: 1 1 40% !important;
    margin-left: 12px !important;
    margin-right: 12px !important;
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
    font-weight: 450 !important;
    font-size: 0.97rem !important;
    color: var(--text-primary, #f3e6d3) !important;
    letter-spacing: -0.01em !important;
    text-overflow: ellipsis !important;
    overflow: hidden !important;
    white-space: nowrap !important;
    min-width: 150px !important;
  }

  /* Value/control column — values get monospace + crema accent */
  .entity-row > :nth-child(3) {
    flex: 1 1 50% !important;
    margin-right: 8px !important;
    margin-left: 16px !important;
    font-family: var(--font-mono, ui-monospace, monospace) !important;
    font-feature-settings: 'tnum' !important;
    color: var(--text-secondary, #d4ba99) !important;
    font-size: 0.92rem !important;
  }

  /* ── BUTTONS — vintage espresso machine switches ── */
  button, .btn, .abutton {
    cursor: pointer !important;
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
    font-weight: 500 !important;
    font-size: 0.92rem !important;
    letter-spacing: 0.04em !important;
    text-transform: uppercase !important;

    color: var(--crema-bright, #e8be8a) !important;
    background: linear-gradient(180deg,
      var(--bg-elevated-2, #1d1610) 0%,
      var(--bg-elevated, #14100a) 100%) !important;
    border: 1px solid var(--line-medium, rgba(168,117,76,0.22)) !important;
    border-radius: var(--radius-md, 10px) !important;
    padding: 10px 18px !important;

    box-shadow:
      var(--shadow-sm),
      var(--shadow-inset),
      inset 0 -1px 0 rgba(0,0,0,0.4) !important;

    transition:
      border-color var(--duration-fast, 150ms) var(--easing),
      box-shadow var(--duration-fast, 150ms) var(--easing),
      transform 80ms var(--easing),
      color var(--duration-fast, 150ms) var(--easing) !important;
  }
  button:hover, .btn:hover, .abutton:hover {
    border-color: var(--line-brass, rgba(212,165,116,0.55)) !important;
    color: var(--crema-bright, #e8be8a) !important;
    box-shadow:
      var(--shadow-sm),
      var(--shadow-crema),
      var(--shadow-inset),
      inset 0 -1px 0 rgba(0,0,0,0.4) !important;
  }
  button:active, .btn:active, .abutton:active {
    transform: translateY(1px) !important;
    box-shadow:
      inset 0 2px 4px rgba(0,0,0,0.4),
      inset 0 0 8px rgba(0,0,0,0.2) !important;
  }
  button:focus-visible, .btn:focus-visible, .abutton:focus-visible {
    outline: 2px solid var(--crema, #d4a574) !important;
    outline-offset: 2px !important;
  }

  /* ── SLIDERS — brass dials ── */
  /* IMPORTANT: keep input height close to bundle default (12px) so the
   * bubble's top:-50% positioning aligns with the thumb. A taller input
   * pushes .slider-wrap height up, which pushes the bubble proportionally
   * higher above the thumb — the misalignment seen earlier. */
  input[type=range] {
    -webkit-appearance: none !important;
    appearance: none !important;
    background: transparent !important;
    cursor: pointer !important;
    height: 14px !important;
    /* Width: must be 100% of .slider-wrap. The bundle's bubble-positioning
     * JS sets the value bubble at calc(PCT% + (10 - PCT*0.2)px), where
     * PCT is relative to .slider-wrap. If the input is narrower than its
     * parent (e.g. width: calc(100% - 3rem)), the thumb's pixel position
     * no longer matches the bubble's, and the bubble drifts off the
     * thumb proportionally to slider value. */
    width: 100% !important;
    margin: 0 !important;
  }
  /* Track — embossed groove */
  input[type=range]::-webkit-slider-runnable-track {
    height: 6px !important;
    background: linear-gradient(180deg,
      var(--bg-deep-shadow, #050302) 0%,
      var(--bg-elevated, #14100a) 100%) !important;
    border-radius: var(--radius-pill, 999px) !important;
    border: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
    box-shadow:
      inset 0 1px 2px rgba(0,0,0,0.5),
      inset 0 -1px 0 rgba(255,240,220,0.04) !important;
  }
  input[type=range]::-moz-range-track {
    height: 6px;
    background: linear-gradient(180deg, #050302 0%, #14100a 100%);
    border-radius: 999px;
    border: 1px solid rgba(168,117,76,0.10);
    box-shadow: inset 0 1px 2px rgba(0,0,0,0.5);
  }
  /* Thumb — chrome-and-brass dial */
  input[type=range]::-webkit-slider-thumb {
    -webkit-appearance: none !important;
    appearance: none !important;
    width: 18px !important;
    height: 18px !important;
    margin-top: -6px !important;
    border-radius: 50% !important;
    background:
      radial-gradient(circle at 30% 30%,
        var(--crema-bright, #e8be8a) 0%,
        var(--crema, #d4a574) 40%,
        var(--crema-deep, #b08555) 100%) !important;
    border: 1px solid var(--crema-deep, #b08555) !important;
    box-shadow:
      0 1px 2px rgba(0,0,0,0.6),
      0 2px 8px rgba(0,0,0,0.4),
      inset 0 1px 0 rgba(255,240,220,0.4),
      inset 0 -1px 1px rgba(0,0,0,0.3) !important;
    transition: transform var(--duration-fast, 150ms) var(--easing),
                box-shadow var(--duration-fast, 150ms) var(--easing) !important;
  }
  input[type=range]::-moz-range-thumb {
    width: 18px;
    height: 18px;
    border-radius: 50%;
    background: radial-gradient(circle at 30% 30%, #e8be8a 0%, #d4a574 40%, #b08555 100%);
    border: 1px solid #b08555;
    box-shadow:
      0 1px 2px rgba(0,0,0,0.6),
      0 2px 8px rgba(0,0,0,0.4),
      inset 0 1px 0 rgba(255,240,220,0.4);
  }
  input[type=range]:hover::-webkit-slider-thumb {
    transform: scale(1.08) !important;
    box-shadow:
      0 1px 2px rgba(0,0,0,0.6),
      0 2px 12px rgba(0,0,0,0.5),
      0 0 12px var(--crema-glow, rgba(212,165,116,0.32)),
      inset 0 1px 0 rgba(255,240,220,0.4),
      inset 0 -1px 1px rgba(0,0,0,0.3) !important;
  }
  input[type=range]:active::-webkit-slider-thumb {
    transform: scale(0.96) !important;
  }

  /* Range value bubble — small label flag pointing at the dial.
   *
   * The bundle hard-codes #03a9f4 (sky blue) for both the span
   * background AND the :before pointer arrow. Override the colors
   * AND the vertical positioning. The default bundle CSS uses
   * translate(-50%, +80%) which puts the bubble awkwardly straddling
   * the slider track. Replace with translateX-only and a fixed
   * negative top on the .range-value container so the bubble sits
   * cleanly above the slider with the arrow tip landing at thumb
   * center.
   */
  .range-value {
    /* Container is absolutely positioned by the bundle inside
     * .slider-wrap. Push it up by exactly enough that the bottom of
     * the bubble's arrow lands at the slider track's vertical centre. */
    top: -24px !important;
  }
  .range-value span {
    background: var(--crema, #d4a574) !important;
    color: var(--bg-base, #0a0604) !important;
    font-family: var(--font-mono, ui-monospace, monospace) !important;
    font-size: 11px !important;
    font-weight: 600 !important;
    letter-spacing: 0.02em !important;
    border-radius: 4px !important;
    /* Strip the bundle's vertical translate that overlaps the slider —
     * keep only the horizontal centring from the bundle's left:50%. */
    transform: translateX(-50%) !important;
    top: 0 !important;
    box-shadow:
      0 2px 6px rgba(0,0,0,0.5),
      inset 0 1px 0 rgba(255,240,220,0.4) !important;
  }
  /* Override the Firefox-specific media query that uses translate +150% */
  @-moz-document url-prefix() {
    .range-value span {
      transform: translateX(-50%) !important;
    }
  }
  /* The arrow pointing down from the bubble's bottom edge toward the
   * thumb. Override colour and add a soft drop-shadow so it reads
   * against the dark background. */
  .range-value span:before {
    border-top-color: var(--crema, #d4a574) !important;
  }
  .range, label {
    color: var(--text-muted, #93745a) !important;
    font-family: var(--font-mono, ui-monospace, monospace) !important;
    font-size: 0.78rem !important;
  }

  /* ── NUMBER INPUTS (when text mode) ── */
  input[type=number], input[type=text] {
    background: var(--bg-deep-shadow, #050302) !important;
    color: var(--crema-bright, #e8be8a) !important;
    border: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
    border-radius: var(--radius-sm, 4px) !important;
    padding: 6px 10px !important;
    font-family: var(--font-mono, ui-monospace, monospace) !important;
    font-size: 0.92rem !important;
    font-feature-settings: 'tnum' !important;
    box-shadow: inset 0 1px 2px rgba(0,0,0,0.5) !important;
    transition: border-color var(--duration-fast, 150ms) var(--easing),
                box-shadow var(--duration-fast, 150ms) var(--easing) !important;
  }
  input[type=number]:focus, input[type=text]:focus {
    outline: none !important;
    border-color: var(--line-brass, rgba(212,165,116,0.55)) !important;
    box-shadow:
      inset 0 1px 2px rgba(0,0,0,0.5),
      0 0 0 3px var(--crema-soft, rgba(212,165,116,0.15)) !important;
  }

  /* ── SWITCHES (binary toggle) ── ESPHome v3 esp-switch component
   * renders <label class="switch"><input type="checkbox"><span class="slider round">.
   * Bundle's own CSS hard-codes #03a9f4 for the "on" state in a few
   * places; override every selector we know of so the toggle reads as
   * a tactile espresso-machine switch. */
  .sw, [class*="switch"] { cursor: pointer !important; }
  /* Breathing room when a switch lives next to a slider on the same
   * row (light entities render slider + toggle inline; the bundle's
   * default packs them tight so the slider thumb's bubble overlaps
   * the toggle and the max-value label gets squeezed underneath). */
  .switch {
    margin-left: 1.5rem !important;
    flex-shrink: 0 !important;
  }
  /* Track — off state */
  .switch .slider, .switch .slider.round {
    background-color: var(--bg-elevated-2, #1d1610) !important;
    border: 1px solid var(--line-medium, rgba(168,117,76,0.22)) !important;
    box-shadow: inset 0 1px 2px rgba(0,0,0,0.5) !important;
    transition: background-color var(--duration, 300ms) var(--easing, ease) !important;
  }
  /* Thumb circle — off state (cool latte) */
  .switch .slider:before {
    background-color: var(--text-muted, #93745a) !important;
    box-shadow: 0 1px 2px rgba(0,0,0,0.6) !important;
    transition: transform var(--duration, 300ms) var(--easing, ease),
                background-color var(--duration, 300ms) var(--easing, ease) !important;
  }
  /* Track — on state (crema glow) */
  .switch input:checked + .slider {
    background-color: var(--crema-soft, rgba(212,165,116,0.15)) !important;
    border-color: var(--crema, #d4a574) !important;
    box-shadow:
      inset 0 1px 2px rgba(0,0,0,0.4),
      0 0 12px var(--crema-glow, rgba(212,165,116,0.32)) !important;
  }
  /* Thumb circle — on state (full crema) */
  .switch input:checked + .slider:before {
    background-color: var(--crema, #d4a574) !important;
    box-shadow:
      0 1px 3px rgba(0,0,0,0.6),
      0 0 8px var(--crema-glow, rgba(212,165,116,0.32)) !important;
  }
  /* Focus ring */
  .switch input:focus-visible + .slider {
    outline: 2px solid var(--crema-glow, rgba(212,165,116,0.32)) !important;
    outline-offset: 2px !important;
  }

  /* ── LOGS PANEL — instrument-cluster glass ── */
  .logs {
    background: linear-gradient(180deg,
      var(--bg-deep-shadow, #050302) 0%,
      var(--bg-base, #0a0604) 100%) !important;
    border: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
    border-radius: var(--radius-lg, 16px) !important;
    padding: 16px !important;
    box-shadow:
      inset 0 2px 8px rgba(0,0,0,0.6),
      inset 0 -1px 0 rgba(255,240,220,0.03),
      var(--shadow-md) !important;
    font-family: var(--font-mono, ui-monospace, monospace) !important;
    font-size: 0.84rem !important;
    overflow-x: auto !important;
  }
  .logs .thead {
    background: var(--bg-elevated-2, #1d1610) !important;
    color: var(--crema, #d4a574) !important;
    text-transform: uppercase !important;
    letter-spacing: 0.08em !important;
    font-weight: 500 !important;
    font-family: var(--font-display, 'DM Sans', -apple-system, system-ui, sans-serif) !important;
    font-size: 0.72rem !important;
    border-radius: var(--radius-sm, 4px) var(--radius-sm, 4px) 0 0 !important;
    padding: 8px 10px !important;
    border-bottom: 1px solid var(--line-subtle, rgba(168,117,76,0.10)) !important;
  }
  .logs .tbody {
    background: transparent !important;
  }
  .logs .trow {
    padding: 6px 10px !important;
    border-bottom: 1px solid rgba(168, 117, 76, 0.05) !important;
    line-height: 1.45 !important;
  }
  .logs .trow:hover {
    background: rgba(212, 165, 116, 0.04) !important;
  }
  .logs .trow:nth-child(2n) {
    background: rgba(168, 117, 76, 0.025) !important;
  }
  /* Tag column wider than default + don't truncate */
  .logs .trow > div:nth-child(3) {
    flex: 5 0 !important;
    min-width: 12em !important;
    overflow: visible !important;
    text-overflow: clip !important;
    white-space: nowrap !important;
    color: var(--copper, #b07645) !important;
    font-weight: 500 !important;
  }
  .logs .trow > div:last-child {
    flex: 10 0 !important;
    color: var(--text-secondary, #d4ba99) !important;
  }
  /* Time column */
  .logs .trow > div:nth-child(1) {
    color: var(--text-muted, #93745a) !important;
    font-size: 0.78rem !important;
    padding-top: 1px !important;
  }
  /* Level column with color-coded states (espresso palette) */
  .logs .trow > div:nth-child(2) {
    font-weight: 600 !important;
    text-transform: uppercase !important;
    letter-spacing: 0.05em !important;
    font-size: 0.74rem !important;
  }
  .logs .e { color: var(--rust, #b04a2f) !important; font-weight: 700 !important; }
  .logs .w { color: var(--burnt-orange, #d6643a) !important; }
  .logs .i { color: var(--sage, #8fa67a) !important; }
  .logs .d { color: var(--debug, #7a8aa8) !important; }
  .logs .v { color: var(--text-faint, #5a4636) !important; }
  .logs .c { color: var(--copper, #b07645) !important; }

  /* ── DARK COLOR SCHEME OVERRIDES ── */
  /* The bundle has [color-scheme=light] and [color-scheme=dark] selectors;
   * force our palette to win regardless. */
  .logs[color-scheme=light],
  .logs[color-scheme=dark] {
    background: linear-gradient(180deg,
      var(--bg-deep-shadow, #050302) 0%,
      var(--bg-base, #0a0604) 100%) !important;
  }

  /* ── PROGRESS / STATUS INDICATORS ── */
  [class*="binary_sensor_on"], .binary_sensor_on {
    color: var(--sage, #8fa67a) !important;
    text-shadow: 0 0 8px rgba(143, 166, 122, 0.3) !important;
  }
  [class*="binary_sensor_off"], .binary_sensor_off {
    color: var(--text-faint, #5a4636) !important;
  }

  /* ── TAB CONTAINER & MAIN PANEL ── */
  .tab-container, [class*="container"], main {
    background: transparent !important;
  }

  /* Nice card around major panels */
  .tbody, .tab-container > div {
    border-radius: var(--radius-lg, 16px) !important;
  }

  /* ── STAGGER ANIMATION on entity rows on first paint ── */
  .entity-row {
    animation: row-fade-up var(--duration-slow, 600ms) var(--easing) both;
  }
  /* Stagger via CSS counter — first 30 rows get progressively delayed */
  .entity-row:nth-child(1)  { animation-delay: 30ms; }
  .entity-row:nth-child(2)  { animation-delay: 60ms; }
  .entity-row:nth-child(3)  { animation-delay: 90ms; }
  .entity-row:nth-child(4)  { animation-delay: 120ms; }
  .entity-row:nth-child(5)  { animation-delay: 150ms; }
  .entity-row:nth-child(6)  { animation-delay: 180ms; }
  .entity-row:nth-child(7)  { animation-delay: 210ms; }
  .entity-row:nth-child(8)  { animation-delay: 240ms; }
  .entity-row:nth-child(9)  { animation-delay: 270ms; }
  .entity-row:nth-child(10) { animation-delay: 300ms; }
  .entity-row:nth-child(n+11) { animation-delay: 320ms; }

  @keyframes row-fade-up {
    from { opacity: 0; transform: translateY(6px); }
    to   { opacity: 1; transform: translateY(0); }
  }

  /* "Fresh pour" pulse on the Calibrate Pump button when idle —
   * subtle breathing glow to invite the click. Targets buttons whose
   * text contains "Calibrate" — Lit components don't expose IDs in
   * shadow DOM, so we apply via a JS-set class instead (see below). */
  button.coffee-calibrate-button {
    animation: cal-breathe 3.5s var(--easing) infinite;
  }
  @keyframes cal-breathe {
    0%, 100% {
      box-shadow:
        var(--shadow-sm),
        var(--shadow-inset),
        0 0 0 rgba(212, 165, 116, 0),
        inset 0 -1px 0 rgba(0,0,0,0.4);
    }
    50% {
      box-shadow:
        var(--shadow-sm),
        var(--shadow-inset),
        0 0 24px rgba(212, 165, 116, 0.25),
        inset 0 -1px 0 rgba(0,0,0,0.4);
    }
  }

  /* ── HEADLINE / TITLE TREATMENT ── */
  /* The bundled UI has a header somewhere — look for h1, h2 or
   * common header containers. Make them feel like a label plate. */
  h1, h2, .title {
    margin: 0 0 4px 0 !important;
    font-weight: 500 !important;
    font-size: 1.6rem !important;
    line-height: 1.2 !important;
    color: var(--text-primary, #f3e6d3) !important;
    letter-spacing: -0.025em !important;
  }
`;

// ════════════════════════════════════════════════════════════════
// Tooltip dictionary — applied as native title attributes
// ════════════════════════════════════════════════════════════════

const TOOLTIPS = {
  "Pump Threshold":
    "Engage threshold for pump-on detection (g). The 100 ms RMS envelope of HPF'd accelerometer magnitude must cross this to fire pump_on. Watch the 'Pump Envelope' sensor while flushing to see typical values; engage threshold should sit ~30-50% of steady-state envelope. Use 'Calibrate Pump' to auto-tune.",
  "Pump Engage Count":
    "LEGACY parameter from the old sliding-window detector. Not used by the current envelope-based Schmitt-trigger detector. Safe to ignore.",
  "Pump Disengage Ratio":
    "Schmitt hysteresis: disengage threshold = engage threshold × this ratio. 0.5 = disengage fires below half of engage. Lower (0.3-0.4) for noisy installs where ambient sits close to engage; higher (0.5-0.7) for clean installs.",
  "Pump Decline Fraction":
    "Retrospective pump_off detection threshold. The retro scan finds the first sample where envelope drops to (this fraction × steady-state envelope value). 0.70 = 70% crossing = ~50 ms after physical lever close. Lower = catch decay earlier (more aggressive); higher = more conservative.",
  "Full Display Threshold (%)":
    "Tank percentage above which the dial shows FULL (green ring + green center). Purely cosmetic — does not affect refill alerts.",
  "Pump Envelope":
    "100 ms RMS envelope of HPF'd accelerometer magnitude. This is the smoothed signal the pump detector operates on. Watch this during a flush to set 'Pump Threshold' manually — typical pump-running envelope is 0.030-0.080 g depending on mount + back-pressure.",
  "Accel Magnitude":
    "Raw per-sample HPF accelerometer magnitude (latest FIFO sample). Jittery — useful only for chip liveness checks. For tuning, use 'Pump Envelope' instead.",
  "Calibrate Pump":
    "Auto-tune the Pump Threshold. Click, then run a 5-10 second flush within 10 seconds. Firmware captures envelope, takes the 90th percentile, sets engage threshold to 0.40 × P90, and saves to flash. Useful after changing sensor mount.",
};

// ════════════════════════════════════════════════════════════════
// Shadow-root injection
// ════════════════════════════════════════════════════════════════

// Walk every element + every shadow root descendant. Open shadow
// mode means we can read shadowRoot through .shadowRoot.
function* allElementsWithShadow(root) {
  for (const el of root.querySelectorAll("*")) {
    yield el;
    if (el.shadowRoot) {
      yield* allElementsWithShadow(el.shadowRoot);
    }
  }
}

// Inject the theme stylesheet into a given root (either document or
// a shadow root). Idempotent — checks for the marker element first.
function injectStylesInto(root) {
  const marker = "data-coffee-theme";
  // Determine where to append
  const target =
    root === document
      ? document.head
      : root; // shadow roots accept appendChild directly
  if (target.querySelector(`[${marker}]`)) return false;
  const style = document.createElement("style");
  style.setAttribute(marker, "");
  style.textContent = THEME_CSS;
  target.appendChild(style);
  return true;
}

let lastInjectCount = 0;
function injectStylesEverywhere() {
  let count = 0;
  if (injectStylesInto(document)) count++;
  for (const el of allElementsWithShadow(document)) {
    if (el.shadowRoot && injectStylesInto(el.shadowRoot)) count++;
  }
  if (count > 0) {
    lastInjectCount += count;
    console.log(
      `[coffee-tank] theme injected into ${count} new shadow root(s) (${lastInjectCount} total)`
    );
  }
}

// ════════════════════════════════════════════════════════════════
// Tooltips + per-element classes
// ════════════════════════════════════════════════════════════════

function applyEnhancements() {
  let tooltipsApplied = 0;
  let calButtonsTagged = 0;

  for (const el of allElementsWithShadow(document)) {
    if (!el.classList) continue;

    // Entity-row tooltips
    if (el.classList.contains("entity-row") && !el.dataset.tt) {
      const nameCell = el.children[1];
      if (nameCell) {
        const name = nameCell.textContent.trim();
        if (TOOLTIPS[name]) {
          el.title = TOOLTIPS[name];
          el.dataset.tt = "1";
          tooltipsApplied++;
        }
      }
    }

    // Tag the Calibrate button so the breathing animation finds it.
    // The bundle doesn't expose IDs in shadow DOM, so we identify by
    // visible text content matching the button label.
    if (el.tagName === "BUTTON" && !el.dataset.calTagged) {
      const text = el.textContent.trim();
      if (text === "PRESS" || text === "Press" || /calibrate/i.test(text)) {
        // Walk up to find an entity-row whose name is "Calibrate Pump"
        let row = el.closest(".entity-row");
        if (!row) {
          // shadowRoot bubbles don't go up via closest; try parent shadow host
          let n = el;
          while (n) {
            if (n.classList && n.classList.contains("entity-row")) {
              row = n;
              break;
            }
            n = n.parentNode || (n.getRootNode && n.getRootNode().host);
          }
        }
        if (row && row.children[1]) {
          const name = row.children[1].textContent.trim();
          if (name === "Calibrate Pump") {
            el.classList.add("coffee-calibrate-button");
            el.dataset.calTagged = "1";
            calButtonsTagged++;
          }
        }
      }
    }
  }

  if (tooltipsApplied > 0 || calButtonsTagged > 0) {
    console.log(
      `[coffee-tank] tooltips:${tooltipsApplied} cal-buttons:${calButtonsTagged}`
    );
  }
}

// ════════════════════════════════════════════════════════════════
// Main
// ════════════════════════════════════════════════════════════════

function tick() {
  injectStylesEverywhere();
  applyEnhancements();
}

// Run immediately + on DOM mutations + as a polling backup (Vue/Lit
// can render shadow roots without the outer DOM mutating in ways the
// observer catches).
tick();
new MutationObserver(tick).observe(document.body, {
  childList: true,
  subtree: true,
});
setInterval(tick, 1000);
