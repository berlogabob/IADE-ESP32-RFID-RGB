// Connection diagram — IADE-ESP32-RFID-RGB
// Build:  typst compile WIRING.typ WIRING.pdf

#import "common.typ": *

#set document(
  title: "IADE-ESP32-RFID-RGB — Connection Diagram",
  author: "Andrey Dyakov",
  date: datetime(year: 2026, month: 8, day: 11),
)

#set page(
  paper: "a4",
  margin: (top: 1.8cm, bottom: 1.6cm, x: 1.8cm),
  header: context {
    if counter(page).get().first() > 1 [
      #set text(size: 8.5pt, fill: luma(110))
      IADE-ESP32-RFID-RGB — Connection Diagram
      #h(1fr)
      `RFID_BLE.ino`
      #v(-0.6em)
      #line(length: 100%, stroke: 0.4pt + luma(200))
    ]
  },
  footer: context {
    set text(size: 9pt, fill: luma(110))
    align(center, counter(page).display("1"))
  },
)

#set text(font: "Libertinus Serif", size: 10pt, lang: "en")
#set par(justify: false, leading: 0.58em, spacing: 0.8em)
#show raw: set text(font: "Menlo", size: 8pt)
#show: table-style

// ─── Masthead ──────────────────────────────────────────────────────────────

#grid(
  columns: (1fr, auto),
  align: (left + horizon, right + horizon),
  {
    text(size: 15.5pt, weight: 700, font: "Helvetica Neue")[
      IADE-ESP32-RFID-RGB — Connection Diagram
    ]
    v(0.3em, weak: true)
    text(size: 9.5pt, fill: luma(95), font: "Helvetica Neue")[
      As built · `RFID_BLE/RFID_BLE.ino`
    ]
  },
  text(size: 9.5pt, fill: luma(95), font: "Helvetica Neue")[
    Engineer: Andrey Dyakov \
    11 August 2026
  ],
)

#v(0.3em)
#line(length: 100%, stroke: 0.8pt + luma(150))
#v(0.7em)

#warn[
  *Three rules that kill hardware.* RC522 on *3.3 V only*, never the 5 V rail ·
  MP3-TF-16P on its *own 5 V supply*, never the ESP32's 5 V pin · that supply's
  ground *tied to the ESP32's*, or the serial link has no reference.
]

#v(0.7em)

#grid(
  columns: (auto, 1fr),
  column-gutter: 10pt,
  card(width: auto)[Wiring overview][#wiring-ascii],
  stack(
    spacing: 10pt,
    card[Shared bus — 6 nodes, 12 wires][
      Each row is *one electrical node*: ESP32 → Reader 1 pad → Reader 2 pad, two
      wires in one hole. Both readers see the full 3.3 V.

      #v(0.4em)
      #tbl-shared-bus
    ],
    card[Chip selects — 2 wires][
      The only per-reader signal. Point-to-point, no junction.

      #v(0.4em)
      #tbl-chip-selects

      #v(0.5em)
      *Total: 14 wires* — 12 shared + 2 selects. On a breadboard, skip soldering:
      two jumpers into the same rail row form the identical node.
    ],
  ),
)

#v(0.7em)

#duo(
  card[Sound — MP3-TF-16P][
    #tbl-sound

    #v(0.5em)
    470–1000 µF across the module's VCC/GND, close to the module. SD card FAT32,
    `/01/001.mp3` … `/01/004.mp3` from `TONES/make_tones.sh`.
  ],
  card[Light — RGB strip over BLE][
    No wires. Controller and strip run from their own USB 5 V; the ESP32 is just
    a BLE client. Verified on hardware 2026-07-31.

    #v(0.4em)
    #tbl-ble

    #v(0.5em)
    *One connection at a time.* Disconnect the phone app or the ESP32 cannot
    connect at all — `target not found` in the scan.
  ],
)

#v(0.7em)

#card[If something misbehaves][#tbl-symptoms]
