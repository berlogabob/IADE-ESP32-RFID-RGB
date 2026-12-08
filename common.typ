// Shared styling and wiring content for REPORT.typ and WIRING.typ.
// Page setup and fonts stay per-document; everything visual lives here so the
// two PDFs read as one set and the pin data exists in exactly one place.

// ─── Palette ───────────────────────────────────────────────────────────────

#let accent = rgb("#1a4f8a")
#let tone-colour = (
  ok:      rgb("#2f6b2a"),
  warn:    rgb("#a8620a"),
  bad:     rgb("#a8330a"),
  info:    accent,
  neutral: luma(95),
)

// ─── Table styling ─────────────────────────────────────────────────────────

#let table-style(doc) = {
  set table(
    stroke: (x, y) => (
      top: if y == 0 { 0.8pt } else { 0.3pt } + luma(185),
      bottom: 0.3pt + luma(185),
    ),
    fill: (x, y) => if y == 0 { luma(238) } else if calc.odd(y) { luma(250) },
    inset: (x: 6pt, y: 4pt),
  )
  show table.cell.where(y: 0): set text(weight: 600, size: 9pt)
  show table: set text(size: 9pt)
  doc
}

// ─── Blocks ────────────────────────────────────────────────────────────────

// A titled block — the unit both documents are built from.
#let card(title, body, width: 100%, breakable: false) = block(
  width: width,
  breakable: breakable,
  stroke: 0.5pt + luma(205),
  radius: 3pt,
  inset: (x: 9pt, y: 8pt),
  {
    // Cards are narrow columns; justification opens rivers and hyphenates badly.
    set par(justify: false)
    set text(hyphenate: false)
    text(font: "Helvetica Neue", size: 10.5pt, weight: 600, title)
    v(0.45em, weak: true)
    body
  },
)

// Two blocks side by side, equal width.
#let duo(a, b) = grid(columns: (1fr, 1fr), column-gutter: 10pt, a, b)

#let callout(body, tone: "info") = block(
  width: 100%,
  fill: if tone == "bad" { rgb("#fdf0ed") } else if tone == "warn" {
    rgb("#fdf3e7")
  } else { rgb("#eef4fb") },
  stroke: (left: 2.5pt + tone-colour.at(tone)),
  radius: 2pt,
  inset: (x: 10pt, y: 8pt),
  body,
)

#let note(body) = callout(body)
#let warn(body) = callout(body, tone: "bad")

// Status badge. Colour never carries meaning alone — the label always does.
#let pill(label, tone: "neutral") = box(
  fill: tone-colour.at(tone).lighten(88%),
  stroke: 0.5pt + tone-colour.at(tone).lighten(45%),
  radius: 2pt,
  inset: (x: 4pt, y: 1.5pt),
  outset: (y: 1.5pt),
  text(size: 7.5pt, weight: 600, fill: tone-colour.at(tone), label),
)

// Row of stat tiles. tiles = array of (value, label) or (value, label, note).
// ponytail: no height:100% — inside a grid that resolves against the page, not
// the row, and the tiles swallow the whole sheet. Content sets the height.
#let kpi(tiles) = grid(
  columns: tiles.map(_ => 1fr),
  column-gutter: 8pt,
  ..tiles.map(t => block(
    width: 100%,
    fill: luma(247),
    stroke: 0.5pt + luma(215),
    radius: 3pt,
    inset: (x: 8pt, y: 7pt),
    {
      set par(justify: false, leading: 0.5em)
      set text(hyphenate: false)
      text(font: "Helvetica Neue", size: 15pt, weight: 700, t.at(0))
      v(0.15em, weak: true)
      text(size: 8pt, fill: luma(90), t.at(1))
      if t.len() > 2 {
        v(0.1em, weak: true)
        text(size: 7.5pt, fill: luma(120), style: "italic", t.at(2))
      }
    },
  )),
)

// Horizontal bar — a chart with no package dependency. frac is 0..1 of the row.
#let bar(label, value, frac, tone: "info") = grid(
  columns: (auto, 1fr, auto),
  column-gutter: 7pt,
  align: horizon,
  text(size: 9pt, label),
  box(width: 100%, height: 9pt, fill: luma(238), radius: 1.5pt, align(left,
    box(width: calc.min(frac, 1.0) * 100%, height: 9pt, radius: 1.5pt,
        fill: tone-colour.at(tone).lighten(if tone == "info" { 25% } else { 15% })),
  )),
  text(size: 9pt, weight: 600, value),
)

// Colour swatch for the behaviour table — the real RGB the sketch sends.
#let swatch(c, label) = box(baseline: 15%)[
  #box(width: 8pt, height: 8pt, radius: 1.5pt, fill: c,
       stroke: 0.4pt + luma(150))
  #h(3pt) #label
]

#let c-pink   = rgb(255, 40, 90)     // RFID_BLE.ino — const Colour PINK
#let c-blue   = rgb(0, 0, 255)       // const Colour BLUE
#let c-purple = rgb(110, 0, 200)     // const Colour PURPLE
#let c-off    = rgb(0, 0, 0)         // const Colour OFF

// ─── Wiring content — one source of truth for both documents ───────────────

#let wiring-ascii = [
  #show raw.where(block: true): set text(size: 6.6pt)
```
                USB power bank ──USB──> ESP32 micro-USB
                                          (3V3 out feeds both readers)

┌──────────── ESP32 NodeMCU-32S ────────────┐
│ 3V3 ─┬───────────> RC522 #1 3.3V ─┬──────> RC522 #2 3.3V
│ GND ─┼───────────> RC522 #1 GND  ─┼──────> RC522 #2 GND
│ P18 ─┼───────────> RC522 #1 SCK  ─┼──────> RC522 #2 SCK
│ P23 ─┼───────────> RC522 #1 MOSI ─┼──────> RC522 #2 MOSI
│ P19 ─┼───────────> RC522 #1 MISO ─┼──────> RC522 #2 MISO
│ P0  ─┴───────────> RC522 #1 RST  ─┴──────> RC522 #2 RST
│                    one node each — parallel, not series
│ P5  ─────────────> RC522 #1 SDA/SS      holder A, SS_PINS[0]
│ P21 ─────────────> RC522 #2 SDA/SS      holder B, SS_PINS[1]
│
│ P17 ──[1kΩ]──────> MP3-TF-16P RX        SPK_1 ─┬─ speaker ─┬─ SPK_2
│ P16 <─────────────  MP3-TF-16P TX              └───────────┘
│ GND ─┬───────────> MP3-TF-16P GND       bridged — neither side to GND
│      └───────────> separate 5V supply GND   ← common ground, required
│                     its +5V ──> MP3 VCC   (NOT the ESP32 5V pin)
│                     470–1000µF across MP3 VCC/GND
│
│ BLE ))) ── BJ_LED_M controller ──> RGB strip    no wires; own USB 5V
└───────────────────────────────────────────┘
```
]

#let tbl-shared-bus = table(
  columns: (auto, auto, 1fr),
  table.header[Node][ESP32][→ both reader pads],
  [SCK],  [P18], [SCK],
  [MOSI], [P23], [MOSI],
  [MISO], [P19], [MISO],
  [RST],  [P0],  [RST],
  [3V3],  [3V3], [3.3V],
  [GND],  [GND], [GND],
)

#let tbl-chip-selects = table(
  columns: (auto, 1fr, auto),
  table.header[ESP32][Goes to][Sketch],
  [P5],  [Reader 1 · SDA — holder A], [`SS_PINS[0]`],
  [P21], [Reader 2 · SDA — holder B], [`SS_PINS[1]`],
)

#let tbl-sound = table(
  columns: (auto, auto, 1fr),
  table.header[ESP32][Module][Notes],
  [—],   [VCC], [*own 5 V supply*],
  [GND], [GND], [*and* that supply's GND],
  [P17], [RX],  [through 1 kΩ],
  [P16], [TX],  [direct],
  [—],   [SPK_1/2], [speaker across both],
)

#let tbl-ble = table(
  columns: (auto, 1fr),
  table.header[Field][Value],
  [Name], [`BJ_LED_M`],
  [Address], [`be:30:fb:00:38:36`],
  [Service], [`0000eea0-0000-…-00805f9b34fb`],
  [Char.], [`0000ee02` — `ee01` is ignored],
  [Colour], [`69 96 05 02 RR GG BB`],
  [On / off], [`69 96 06 01 01` / `69 96 02 01 00`],
  [Pacing], [\~80 ms between frames],
)

#let tbl-symptoms = table(
  columns: (1fr, 1.35fr),
  table.header[Symptom][Cause],
  [Sound module answers once, then silent forever],
    [A dead GND pin. Move the ground wire to the *other* GND pin before
     suspecting firmware.],
  [BLE stops, module buzzes, uploads fail with "serial noise or corruption"],
    [The module is on the ESP32's 5 V pin. Give it its own supply.],
  [Board won't boot, or `arduino-cli upload` fails],
    [RST is on P0, a strapping pin. Unplug the two RST wires, or move RST to
     the free P22 and change `RST_PIN`.],
  [Board dies after \~30 s of idle],
    [Power-bank auto-shutoff, not the wiring. This build draws \~150–280 mA.],
  [Regulator too hot to touch],
    [Normal — \~0.5 W across the AMS1117. Don't enclose it without airflow.],
  [White reads green on the strip],
    [`GAIN_G = 110` is a calibration, not a magic number. Retune by eye if the
     strip or controller is swapped.],
  [Taps occasionally missed],
    [Only then add \~470 µF across 3V3/GND near the readers.],
)
