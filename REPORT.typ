// Project report — IADE-ESP32-RFID-RGB
// Build:  typst compile REPORT.typ REPORT.pdf

#import "common.typ": *

#set document(
  title: "IADE-ESP32-RFID-RGB — Project Report",
  author: "Andrey Dyakov",
  date: datetime(year: 2026, month: 8, day: 11),
)

#set page(
  paper: "a4",
  margin: (top: 2.2cm, bottom: 2.0cm, x: 2.2cm),
  header: context {
    if counter(page).get().first() > 1 [
      #set text(size: 8.5pt, fill: luma(110))
      IADE-ESP32-RFID-RGB — Project Report
      #h(1fr)
      2026-08-11
      #v(-0.6em)
      #line(length: 100%, stroke: 0.4pt + luma(200))
    ]
  },
  footer: context {
    set text(size: 9pt, fill: luma(110))
    align(center, counter(page).display("1"))
  },
)

#set text(font: "Libertinus Serif", size: 10.5pt, lang: "en")
#set par(justify: true, leading: 0.62em, spacing: 1.1em)
#show raw: set text(font: "Menlo", size: 8.5pt)
#show link: set text(fill: rgb("#1a4f8a"))

#set heading(numbering: "1.1")
#show heading: set text(font: "Helvetica Neue")
#show heading.where(level: 1): it => {
  v(1.2em, weak: true)
  block(text(size: 15pt, weight: 700, it))
  v(0.4em, weak: true)
}
#show heading.where(level: 2): it => {
  v(0.8em, weak: true)
  block(text(size: 11.5pt, weight: 600, it))
  v(0.2em, weak: true)
}

#show: table-style

#let sev(level) = if level == "medium" {
  pill("MEDIUM", tone: "warn")
} else {
  pill("LOW", tone: "ok")
}

// ─── Title block ───────────────────────────────────────────────────────────

#grid(
  columns: (1fr, auto),
  align: (left + horizon, right + horizon),
  {
    text(size: 23pt, weight: 700, font: "Helvetica Neue")[
      IADE-ESP32-RFID-RGB
    ]
    v(0.25em, weak: true)
    text(size: 12pt, fill: luma(90), font: "Helvetica Neue")[
      Project Report — RFID-driven light and sound
    ]
  },
  text(size: 9.5pt, fill: luma(95), font: "Helvetica Neue")[
    Engineer: Andrey Dyakov \
    11 August 2026
  ],
)

#v(0.35em)
#line(length: 100%, stroke: 0.8pt + luma(150))
#v(1em)

#kpi((
  ("3 / 3", "subsystems on hardware", "input · light · sound"),
  ("8 of 9", "issues closed", "one blocked on €1 of parts"),
  ("84%", "of the flash partition", "no partition change needed"),
  ("14", "wires to the readers", "3 to sound, 0 to the light"),
))

#v(1em)

#note[
  *Status.* The core system runs on hardware: two RFID readers, an RGB strip
  driven over Bluetooth LE, and a sound module playing from an SD card, all from
  a single sketch. One end-to-end acceptance test remains outstanding
  (@open-behaviour).
]

#v(1em)

#duo(
  card[The build][
    #table(
      columns: (auto, 1fr),
      [Platform], [NodeMCU ESP-32S (ESP32-WROOM-32, CP2102)],
      [Toolchain], [Arduino core `esp32:esp32` 3.3.11, `arduino-cli` 1.5.1],
      [Repository], [`IADE-ESP32-RFID-RGB`],
      [Primary sketch], [`RFID_BLE/RFID_BLE.ino`],
    )
  ],
  card[Where the effort went][
    #bar("Light", "reverse-engineered", 1.0)
    #v(0.35em)
    #bar("Sound", "3 revisions", 0.72, tone: "warn")
    #v(0.35em)
    #bar("Input", "worked first time", 0.3, tone: "ok")

    #v(0.5em)
    #text(size: 8.5pt, fill: luma(95))[
      Three of the four significant faults were electrical, not software.
    ]
  ],
)

#v(1.2em)

#[
  #show outline.entry: set block(spacing: 0.32em)
  #set text(size: 9pt)
  #outline(depth: 2, indent: 1.1em)
]

#pagebreak()

// ─── 1. Summary ────────────────────────────────────────────────────────────

= Summary

The piece is an interactive object. Two RFID readers act as _holders_, each
accepting a tagged _sphere_. Which sphere sits in which holder determines a
colour on an RGB light and a musical note played through a speaker.

All three subsystems now run together on one ESP32 from a single sketch,
`RFID_BLE/RFID_BLE.ino`:

#table(
  columns: (auto, 1fr, auto),
  table.header[Subsystem][Implementation][State],
  [Input], [2 × RC522 on a shared SPI bus], [#pill("working · verified", tone: "ok")],
  [Light], [BJ-5VRGB strip controller over Bluetooth LE], [#pill("working · verified", tone: "ok")],
  [Sound], [MP3-TF-16P playing tones from an SD card], [#pill("working · verified", tone: "ok")],
)

The most significant outcome is not any single feature but a change of approach
on the light. The original design drove a discrete RGB LED from three PWM pins
and never produced light despite extended debugging. Replacing it with a
commercial Bluetooth strip controller removed the failing hardware from the
system rather than continuing to explain it. The same instinct later applied to
the projection lamp, which is driven by impersonating its infrared remote
instead of opening it.

#callout(tone: "warn")[
  *The main lesson of this phase.* Three of the four significant faults were
  *electrical, not software* — a power budget overrun, a dead ground pin, and a
  speaker outside its usable range. Each first presented as a firmware bug.
  The misdiagnosis cost more time than any of the fixes.
]

// ─── 2. Objective ──────────────────────────────────────────────────────────

= Objective and scope

== In scope

- Read two RFID tags on two independent readers and determine which is where.
- Map every sphere/holder combination to a colour and to a sound.
- Drive a real, purchasable light and a real speaker, not simulations.
- Keep the mapping table in one place, so the artistic behaviour can change
  without touching hardware code.

== Out of scope for this phase

- Enclosure, mounting and cable management.
- Final audio content. The four tones are deliberately placeholders, replaced by
  copying different files onto the SD card with no code change.
- Control of the SG-DL-PMMA projection lamp. The code is written, but the
  required infrared components have not arrived (@open-ir).

== Behaviour specification <behaviour-spec>

Derived from the project brief (`RAW/Produto e funcionamento`), reduced to the
two-sphere case:

#table(
  columns: (auto, auto, auto, auto),
  table.header[Sphere][Holder][Colour][Sound],
  [#swatch(c-pink, "A (pink)")], [#swatch(c-pink, "A (pink)")], [#swatch(c-pink, "pink")], [E5],
  [#swatch(c-pink, "A (pink)")], [#swatch(c-blue, "B (blue)")], [#swatch(c-purple, "purple")], [E5 + G5],
  [#swatch(c-blue, "B (blue)")], [#swatch(c-pink, "A (pink)")], [#swatch(c-purple, "purple")], [E5 + G5],
  [#swatch(c-blue, "B (blue)")], [#swatch(c-blue, "B (blue)")], [#swatch(c-blue, "blue")], [G5],
  [—], [—], [#swatch(c-off, "off")], [—],
  [_power-on_], [], [], [C5],
)

#text(size: 8.5pt, fill: luma(95))[
  Swatches are the exact values the sketch sends — `PINK` 255,40,90 ·
  `BLUE` 0,0,255 · `PURPLE` 110,0,200 — before the `GAIN_G` white balance.
]

Matching sphere and holder show that colour; a mismatch shows the mixture of the
two. The purple tone is the two matching notes sounded together, mirroring the
colour mix rather than inventing a third pitch.

// ─── 3. System ─────────────────────────────────────────────────────────────

= System as built

#let node(title, sub, accent: luma(150)) = block(
  width: 100%,
  fill: white,
  stroke: 0.6pt + accent,
  radius: 3pt,
  inset: (x: 8pt, y: 7pt),
)[
  #set align(center)
  #text(size: 9pt, weight: 600)[#title] \
  #text(size: 8pt, fill: luma(100))[#sub]
]

#let arrow(label) = align(center)[
  #set text(size: 7.5pt, fill: luma(100))
  #label \
  #text(size: 12pt, fill: luma(120))[#sym.arrow.r]
]

#card[Signal flow][
  #grid(
    columns: (1.05fr, 0.62fr, 1fr, 0.72fr, 1.15fr),
    align: horizon,
    gutter: 4pt,

    grid(rows: 2, gutter: 6pt,
      node("RC522 — Holder A", "SS = P5"),
      node("RC522 — Holder B", "SS = P21"),
    ),
    arrow("SPI · shared bus"),
    node("ESP32", "RFID_BLE.ino", accent: rgb("#1a4f8a")),
    grid(rows: 2, gutter: 6pt,
      arrow("Bluetooth LE"),
      arrow("UART2 · P17/P16"),
    ),
    grid(rows: 2, gutter: 6pt,
      node("BJ-5VRGB controller", "+ RGB strip"),
      node("MP3-TF-16P", "+ speaker"),
    ),
  )

  #v(0.7em)
  #align(center)[
    #set text(size: 8pt, fill: luma(100))
    Power: ESP32 #sym.arrow.l USB #h(1.2em) strip #sym.arrow.l wall USB 5 V
    #h(1.2em) module #sym.arrow.l own supply
    #linebreak()
    #text(style: "italic")[all three domains share a common ground]
  ]
]

Three separate power domains, joined only by ground. This is a deliberate
consequence of @issue-power.

== Hardware inventory

#table(
  columns: (auto, auto, 1fr),
  table.header[Item][Identification][Notes],
  [Microcontroller], [NodeMCU ESP-32S], [CP2102 USB-serial, `/dev/cu.usbserial-0001`],
  [RFID readers], [2 × RFID-RC522 (MFRC522)], [*3.3 V only*, never the 5 V rail],
  [Light controller], [BJ-5VRGB, Shenzhen Bojia], [inline USB, DC5V/1A, BLE + mic],
  [Light], [5 V analog RGB strip], [driven entirely by the controller],
  [Sound module], [MP3-TF-16P (DFPlayer clone)], [own supply, SD card FAT32],
  [Speaker], [small driver on SPK_1 / SPK_2], [module's internal bridged amp],
  [Projection lamp], [SG-DL-PMMA, Shenzhen FiO], [USB 5V/1A, IR remote — not yet driven],
)

== Connection diagram <wiring>

The same drawing is issued separately as `WIRING.pdf`, a single bench sheet.
Both are generated from one source, so they cannot disagree.

#v(0.4em)

#warn[
  *Three rules that kill hardware.* RC522 on *3.3 V only*, never the 5 V rail ·
  MP3-TF-16P on its *own 5 V supply*, never the ESP32's 5 V pin (@issue-power) ·
  that supply's ground *tied to the ESP32's*, or the serial link has no
  reference (@issue-gnd).
]

#v(0.6em)

#card[Wiring overview][#align(center)[#wiring-ascii]]

#v(0.7em)

#duo(
  card[Shared bus — 6 nodes, 12 wires][
    Each row is *one electrical node*: ESP32 → Reader 1 pad → Reader 2 pad, two
    wires in one hole. Both readers see the full 3.3 V — the daisy chain is
    routing convenience, not a series connection.

    #v(0.4em)
    #tbl-shared-bus
  ],
  card[Chip selects — 2 wires][
    The only per-reader signal, and how the sketch addresses them.

    #v(0.4em)
    #tbl-chip-selects

    #v(0.5em)
    *Total: 14 wires.* RST on P0 is a strapping pin (@open-gpio0). GPIO
    25/26/27, once the discrete LED, are *now free* (@issue-led).
  ],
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
    No wires, no pins. Controller and strip run from their own USB 5 V; the
    ESP32 is a BLE client. Verified on hardware 2026-07-31.

    #v(0.4em)
    #tbl-ble
  ],
)

== Software structure

`RFID_BLE/RFID_BLE.ino` is roughly 420 lines with no external libraries beyond
`MFRC522`. Both the Bluetooth stack (`BLEDevice`) and the serial port used for
the sound module are part of the Arduino ESP32 core. (The separate `IR_LAMP/`
sketch, not part of the piece, additionally needs `IRremoteESP8266`.)

The behaviour table lives in two adjacent functions, `comboColour()` and
`comboTrack()`, which take _(sphere, holder)_ and return a colour and a track
number. Changing the piece's behaviour means editing those and nothing else.
Four assertions in `selfTest()` check the table at boot and print
`SELFTEST PASS` or `FAIL`.

Design decisions worth stating:

/ No DFPlayer library: The protocol is a ten-byte frame with a checksum,
  reproduced in `mp3Cmd()` in about ten lines. The common libraries add an
  acknowledgement and reset handshake that MP3-TF-16P clones frequently fail.

/ Folder addressing, not track index: The bare "play track N" command indexes
  files by the order they were _copied_ to the card, which is not the order of
  their filenames — a notorious source of "the wrong sound plays".

/ Presence by wake-up, not request: `PICC_IsNewCardPresent()` sends REQA, which
  a card that has already been read ignores, so a resting sphere would read as
  removed. `PICC_WakeupA` is used instead.

/ Write to the light only on a change: Each Bluetooth write costs roughly 80 ms.
  Spending that on every polling pass would starve the readers.

// ─── 4. Work completed ─────────────────────────────────────────────────────

= Work completed

== Light — reverse-engineering the Bluetooth controller

No published protocol existed for this controller. The route to a working
implementation was:

+ *Scan.* An ESP32 BLE scan found the device advertising as `BJ_LED_M` at
  `be:30:fb:00:38:36`, manufacturer data `ELKBJH30V008`.

+ *Enumerate.* Connecting and walking the GATT tree revealed a single
  undocumented service `eea0` with two writable characteristics, `ee01`
  (write-without-response, notify) and `ee02` (write, write-without-response).
  The advertised services — HID and Battery — are decoration and do not exist on
  the device.

+ *Probe.* The three widely documented protocol families (ELK-BLEDOM,
  Triones/LEDBLE, Mohuan) were tried against both characteristics: six
  combinations. Each identified itself by blinking the strip red a different
  number of times, so the result was readable without instruments. *All six were
  ignored.*

+ *Search.* With the device name known, a published reverse-engineering effort
  was found — #link("https://github.com/8none1/bj_led")[8none1/bj_led] —
  documenting a `69 96` frame family.

+ *Confirm.* Two further probes, one per characteristic, identified `ee02` as the
  one that responds. `ee01` accepts writes and does nothing.

The resulting protocol:

```
colour     69 96 05 02 RR GG BB
power on   69 96 06 01 01
power off  69 96 02 01 00
```

#note[
  *For future work:* the `ELK` prefix in the manufacturer string is misleading
  and cost a full probe cycle. It is recorded in `WIRING.md` so the dead ends
  are not re-explored.
]

== Light — calibration

Two corrections were needed before the output looked right. Both are preserved
as adjustable values rather than hard-coded constants.

*White balance.* The strip's green die is brighter per unit drive than red and
blue, so an uncorrected `255,255,255` reads distinctly green. A per-channel gain
was introduced and tuned by eye over three iterations — 170, then 140, then
*`GAIN_G = 110`*, which produced neutral white. Red and blue remain at 255. This
is the only place in the codebase where the physical strip is compensated for;
everything else works in ideal RGB.

*Power-cycle flash.* Using the controller's power-off command and then powering
back on made it restore its previous colour for one frame, producing a visible
white blip. "Off" is now the colour black. The power commands remain available
for genuinely turning the lamp off.

== Sound

Four tones were generated with `sox` and committed as `TONES/make_tones.sh`, so
regenerating at a different pitch is one edit rather than four remembered
commands. Three revisions were needed:

+ *The first attempt used `ffmpeg`.* Verification against a known reference
  showed its `sine` source produces output at about 0.125 amplitude — roughly
  18 dB down, inaudible through a small amplifier. Switched to `sox`.

+ *The second attempt produced correct tones at proper level*, confirmed by
  measurement, but on the actual speaker they were heard as vibration rather
  than pitch.

+ *The final version* raised everything an octave (C5/E5/G5), replaced sine with
  triangle, and added a 250 Hz high-pass and a plucked envelope. Rationale in
  @issue-speaker.

The purple tone is E5 and G5 mixed, each at half amplitude to prevent clipping,
then normalised back to match the level of the single notes. Two notes beating
against each other otherwise land about 6 dB quieter, which reads as a fault.

== Diagnostics built along the way

These were written to answer specific questions and are worth keeping.

/ `MP3_TEST/`: The sound module in isolation, dumping every byte it returns.
  `#raw("#define LOOPBACK 1")` turns it into a UART self-test: with the module
  unplugged and GPIO16 jumpered to GPIO17, it reports whether the ESP32's own
  serial port is at fault before any time is spent on the module.

/ `mp3Drain()`: Decodes the module's replies, which nothing had ever listened
  to. This is the difference between "no sound" and "the module reports error
  02, file not found".

/ A five-second status heartbeat: Re-reads both readers' registers and reports
  Bluetooth state, holder occupancy and free heap. It replaced boot-only
  diagnostics that proved unreadable in practice (@issue-diag).

// ─── 5. Verification ───────────────────────────────────────────────────────

= Verification and evidence

All evidence below is from captured serial output on the assembled hardware.

#v(0.3em)

#kpi((
  ("90 s", "continuous run", "heartbeat unchanged"),
  ("143 108 B", "free heap, flat", "no leak, no resets"),
  ("4 / 4", "tracks played to completion", "`0x3D` observed for each"),
))

#v(0.9em)

*All three subsystems running together:*

```
mp3 <- 7E FF 06 48 00 00 04 FE AF EF    module reports 4 files on the SD card
mp3 <- 7E FF 06 3D 00 00 04 FE BA EF    module reports a track played to completion
status:  R1 ver 0x92/ant 0x83  R2 ver 0x92/ant 0x83  BLE ok  holders A=- B=-  heap 143108
```

Reader version `0x92` and antenna `0x83` are the healthy values. `0x00` or `0xFF`
would mean a reader not answering on the bus, and antenna `0x80` would mean the
RF drivers are off. `BLE ok` means the write characteristic is resolved.

#table(
  columns: (auto, 1fr),
  table.header[Check][Result],
  [Stability], [90-second run, heartbeat unchanged, free heap flat at 143 108 bytes — no leak, no reconnects, no resets],
  [Light], [verified by eye through the full colour cycle, including the white-balance iterations],
  [Sound], [`0x3D` "track finished" observed for tracks 1–4 in the order requested; confirmed audible by the operator],
  [Build], [1 106 603 bytes — *84% of the default 1.31 MB partition*; no partition change needed],
)

#v(0.6em)

#card[Flash budget][
  #bar("Firmware · 1 106 603 B", "84%", 0.84, tone: "warn")
  #v(0.3em)
  #bar("Default partition · 1.31 MB", "100%", 1.0, tone: "neutral")
]

// ─── 6. Issues ─────────────────────────────────────────────────────────────

= Issues encountered

#table(
  columns: (1.3fr, 1fr, 1fr, auto),
  table.header[Symptom][Root cause][Resolution][Status],
  [Discrete RGB LED never lit], [not conclusively identified], [replaced the approach with a BLE strip], [#pill("closed", tone: "ok")],
  [Strip ignored all known protocols], [undocumented vendor protocol], [probed, then found published research], [#pill("closed", tone: "ok")],
  [BLE, audio and uploads all broke at once], [5 V budget overrun], [separate supply for the sound module], [#pill("closed", tone: "ok")],
  [Speaker vibrated instead of sounding], [tones below the driver's range], [octave up, triangle, high-pass], [#pill("closed", tone: "ok")],
  [Serial logs unreadable or misleading], [capture method, not firmware], [status heartbeat + correct recipe], [#pill("closed", tone: "ok")],
  [Module answered once, then never again], [one dead GND pin on the devkit], [moved the ground wire], [#pill("closed", tone: "ok")],
  [Bluetooth client leaked per reconnect], [core has no `deleteClient()`], [create one client, reuse it], [#pill("closed", tone: "ok")],
  [IR receiver on hand was wrong part], [reflective sensor is not a receiver], [specified the correct part], [#pill("open", tone: "bad")],
)

The four that carry lessons are expanded below. The strip-protocol issue is not
repeated here — its full story is the reverse-engineering section and the
Bluetooth protocol appendix.

== The discrete RGB LED that never lit <issue-led>

*Symptom.* A common-cathode RGB LED on GPIO 25/26/27 through series resistors
produced no light in any configuration.

*Investigation.* Common-anode versus common-cathode was ruled out. The LED was
tested from a bench supply outside the circuit. A minimal sketch holding all
three pins permanently high (`LED_MAX/`) was flashed. A GPIO sweep (`LED_TEST/`)
tried fourteen candidate pins.

*Resolution.* The cause was never conclusively identified. Rather than continue,
the light output moved to a commercial RGB strip with its own controller and
power supply — hardware already known to work, because it worked with its own
phone app.

*Lesson.* When a component has resisted several independent hypotheses, consider
whether it needs to exist at all. Replacing it removed the failing part from the
system rather than explaining it, and freed three GPIOs.

== Powering the sound module from the ESP32 <issue-power>

The worst fault of the project.

*Symptom.* With the module's VCC and GND connected to the ESP32, three
apparently unrelated failures appeared simultaneously:

- the Bluetooth light stopped responding;
- the speaker produced a pulsing buzz instead of playing;
- `arduino-cli upload` began failing with _"Serial data stream stopped: possible
  serial noise or corruption"_.

*Why it misled.* Each symptom points somewhere else. The upload failure looks
like a wiring fault on the serial pins; the buzz looks like an audio or file
problem; the Bluetooth failure looks like a firmware regression. Considerable
time went into the hypothesis that the module had been wired to GPIO1/GPIO3 —
the USB serial pins — which would have explained the upload corruption
convincingly. It was wrong.

*Root cause.* A 5 V budget overrun. A laptop USB port supplies 500 mA. This
build wants more:

#card[Peak 5 V draw against a 500 mA laptop USB port][
  #bar("ESP32, Bluetooth radio transmitting", "≈250 mA", 250 / 950)
  #v(0.3em)
  #bar("2 × RC522 during RF bursts", "≈200 mA", 200 / 950)
  #v(0.3em)
  #bar("MP3-TF-16P amplifier driving a speaker", "500 mA+", 500 / 950, tone: "bad")
  #v(0.5em)
  #bar("Total demand", "≈950 mA", 1.0, tone: "bad")
  #v(0.3em)
  #bar("What the port supplies", "500 mA", 500 / 950, tone: "neutral")
]

The amplifier's draw is bursty at audio rate, so it modulates the supply rail in
time with the sound — which is precisely why the buzz _pulsed_.

*Resolution.* The module runs from its own supply, with grounds tied to the
ESP32 through a common terminal block. A 470–1000 µF capacitor across its
VCC/GND absorbs the remainder.

#callout(tone: "warn")[
  *Lesson.* Multiple unrelated subsystems failing at the same moment is a power
  signature, not a coincidence. It should be the _first_ hypothesis, not the
  last. The diagnostic is nearly free: disconnect the newest load and see what
  recovers.
]

== A note that was felt rather than heard <issue-speaker>

*Symptom.* With the module verified working and the correct files playing, the
speaker produced vibration rather than a recognisable pitch.

*Root cause.* The tones were C4/E4/G4 (261–392 Hz), generated as pure sine waves.
A small speaker cannot move enough air at those frequencies to produce a
fundamental; the cone simply travels. A pure sine compounds this by offering no
harmonic content — and for a small driver, the harmonics are what actually
carries the perceived pitch.

*Resolution.* Three changes together:

- *Up an octave* to C5/E5/G5 (523–784 Hz), within the driver's usable range.
- *Triangle wave instead of sine*, so there is harmonic content to reproduce.
  Not square, which is harsh and reads as buzz.
- *High-pass at 250 Hz*, removing excursion that cannot become sound, plus a
  plucked envelope so each tone reads as a struck note rather than a burst.

*Lesson.* "Correct signal" and "audible signal" are different requirements. The
files measured perfectly at every stage — right frequency, right amplitude — and
were still wrong for the transducer. Verification has to end at the output the
audience actually experiences.

== Note on diagnostic method <issue-diag>

Two capture problems produced actively misleading evidence:

- A naive `cat` on the serial device *re-emitted its stale buffer* whenever
  output was sparse, producing a 961 KB log containing 44 000 repetitions of a
  single line. It read exactly like a boot loop. Nothing was wrong with the
  firmware.
- The same reader *lost the first lines of output* while terminal settings were
  being applied, so boot-time diagnostics — reader versions, self-test result —
  were never captured.

Both were addressed structurally rather than by being more careful: the sketch
now prints a full status line every five seconds, so any capture window sees the
system state regardless of when it starts, and `screen` replaced the ad-hoc
reader.

#note[
  *The general point:* if a diagnostic can lie, it will, and the fix belongs in
  the instrument rather than in the operator's vigilance.
]

== One dead ground pin <issue-gnd>

*Symptom.* After the power fix, the sound module replied to commands exactly once
and then went silent permanently. Its own IO1/IO2 buttons continued to play tones
perfectly, proving the module, SD card, files, amplifier and speaker were all
sound.

*Root cause.* One of the devkit's two GND pins made no connection.

*Resolution.* Move the ground wire to the other pin.

*Lesson.* Two devices' UARTs cannot communicate without a shared reference. A
ground that is present-but-intermittent produces symptoms indistinguishable from
a protocol bug — including working once and then never again, a pattern that
strongly suggests software state. It is not. The isolating test that would have
found this immediately is the loopback mode now built into `MP3_TEST/`.

// ─── 7. Open issues ────────────────────────────────────────────────────────

= Open issues and risks

== The behaviour table has not been exercised end to end <open-behaviour>

#sev("medium")

Every subsystem is verified independently, and they coexist. But no captured run
shows a tag being placed and the corresponding colour _and_ sound occurring. The
mapping is asserted at boot by `selfTest()`, which checks the table's logic but
cannot check that the right physical thing happens.

*Action.* Place each sphere in each holder in turn — four placements — and
confirm colour and note against the table in @behaviour-spec. Include placing a
sphere on the second reader while the first is still occupied, which is the case
where the roughly 110 ms of Bluetooth and audio latency could cause a missed
read.

== The projection lamp is not driven <open-ir>

#sev("medium") — blocked externally

`IR_LAMP/IR_LAMP.ino` is written and compiles but has never run. It needs a
*TSOP38238* (or VS1838B / TSOP4838) demodulating receiver to learn the remote's
codes, and a *940 nm IR LED* to send them. Together, about €1.

Two components already on hand were examined and rejected: a bq ZUM BLOQS sensor
and a Grove Infrared Reflective Sensor (RPR220). Both are reflective
emitter/detector pairs for line-following. Neither contains the 38 kHz
demodulator that makes remote-code reception possible, and in both the emitter is
hardwired on, so neither can transmit either.

== Bluetooth reconnection blocks the readers for 10 seconds

#sev("low")

If the strip controller becomes unreachable, the sketch retries every 30 seconds,
and each attempt runs a 10-second blocking scan during which tags are not polled.
This was a deliberate trade — a dark lamp is preferable to readers that stop
working when the lamp is unplugged — but it is visible behaviour.

*Possible improvement.* Reconnect directly to the cached address rather than
rescanning, falling back to a scan only if that fails. Near-instant in the common
case.

== Reader reset is on GPIO0, a strapping pin <open-gpio0>

#sev("low")

GPIO0 selects boot mode. If an RC522 ever holds it low at reset, the board will
not boot or accept uploads. It has worked throughout. If uploads begin failing
with "wrong boot mode detected", move RST to the free GPIO22 and update
`RST_PIN`.

== One Bluetooth connection at a time

#sev("low") — inherent

The strip controller accepts a single connection. While the phone app is
connected, the ESP32 cannot find the device at all. The symptom is
`target not found` in the scan, which does not obviously suggest the app. This is
a property of the hardware and can only be documented, not fixed.

== Repository contains superseded sketches

#sev("low")

`SPHERE_LAMP/` is the predecessor of `RFID_BLE/` and still drives the discrete
LED that never worked. `LED_TEST/` and `LED_MAX/` exist solely to debug that LED.
Keeping them invites editing the wrong file.

*Action.* Delete `LED_TEST/` and `LED_MAX/`; either delete `SPHERE_LAMP/` or mark
it clearly as historical.

== Placeholder audio

By design, not a defect. The four tones are explicitly temporary. Because the
sketch refers only to track numbers, replacing them means copying different files
to `/01/` on the card — no code change, no reflash. Real content should keep the
same four-file structure.

// ─── 8. Recommendations ────────────────────────────────────────────────────

= Recommendations

== Immediate

+ Run the four-placement acceptance test in @open-behaviour and record the result.
+ Delete the dead sketches listed above.
+ Mark the devkit's faulty GND pin physically, so the fault from @issue-gnd is
  not rediscovered by whoever next wires the board.

== Short term

4. Order the two infrared components (@open-ir) and complete the projection lamp
   path, which is written and waiting.
5. Replace the placeholder tones with the intended audio.
6. Implement the fast Bluetooth reconnection described above.

== Before installation

7. Move off laptop USB to a supply with real current headroom, keeping the three
   power domains separate and grounds common. A worked option (bare Li-ion cell
   through an MT3608 boost converter) is in `WIRING.md`, "Alternative: bare
   Li-ion cell".
8. Soak-test for several hours with tags going in and out, watching the `heap`
   figure in the status line for drift.
9. Decide the enclosure's constraint on Bluetooth range and reader placement —
   the RC522's usable range is only a few centimetres and is degraded by metal.

#pagebreak()

// ─── Appendices ────────────────────────────────────────────────────────────

#counter(heading).update(0)
#set heading(numbering: "A.1")

= Bluetooth protocol reference

```
Device          BJ_LED_M   be:30:fb:00:38:36   mfr data "ELKBJH30V008"
Service         0000eea0-0000-1000-8000-00805f9b34fb
Characteristic  0000ee02-0000-1000-8000-00805f9b34fb
                (ee01 accepts writes and does nothing)

colour          69 96 05 02 RR GG BB
power on        69 96 06 01 01
power off       69 96 02 01 00
```

Frames must be spaced roughly 80 ms apart; back-to-back writes are dropped.
Source: #link("https://github.com/8none1/bj_led")[8none1/bj_led]. The ELK-BLEDOM
(`7E … EF`), Triones (`56 … AA`) and Mohuan formats were tested against both
characteristics and do not work — do not retry them.

#grid(
  columns: (1fr, 1fr),
  column-gutter: 12pt,
  [
    = Sound module reply codes

    Printed by the sketch as `mp3 <- 7E FF 06 XX ...`, where `XX` is the code.

    #table(
      columns: (auto, 1fr),
      table.header[Code][Meaning],
      [`3F`], [initialisation complete; parameter says which media mounted (`02` = SD)],
      [`3A` / `3B`], [media inserted / removed],
      [`3D`], [track finished playing],
      [`40`], [error — parameter `01` card not ready, `02` file not found],
      [`48`], [reply to the file-count query issued every 5 seconds],
    )
  ],
  [
    = Audio specification

    Generated by `TONES/make_tones.sh`. SD card FAT32, files at `/01/00N.mp3`.

    #table(
      columns: (auto, auto, 1fr),
      table.header[Track][Note][Frequency],
      [001], [C5], [523.25 Hz],
      [002], [E5], [659.26 Hz],
      [003], [G5], [783.99 Hz],
      [004], [E5 + G5], [mixed],
    )

    All triangle waves; track 004 normalised. 0.7 s duration, 5 ms attack,
    500 ms decay, 250 Hz high-pass, 44.1 kHz mono MP3.
  ],
)

= Working commands

```sh
# Build and flash
arduino-cli compile --fqbn esp32:esp32:nodemcu-32s RFID_BLE
arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:nodemcu-32s RFID_BLE

# Regenerate the tones
sh TONES/make_tones.sh

# Capture serial reliably; the obvious methods produce misleading logs
screen -dmS ser -L /dev/cu.usbserial-0001 115200   # logs to screenlog.0
screen -S ser -X quit                              # stop; frees the port for uploads
```

The uploader and any serial monitor cannot hold the port simultaneously. Stop the
monitor before flashing.

= Repository contents

#[
#show table: set text(size: 8.5pt)
#grid(
  columns: (1.15fr, 0.85fr),
  column-gutter: 10pt,
  table(
    columns: (auto, 1fr),
    table.header[Sketch][Contents],
    [`RFID_BLE/`], [*the complete piece* — readers, light, sound],
    [`LED_BLE/`], [Bluetooth strip in isolation],
    [`MP3_TEST/`], [sound module in isolation, with UART loopback mode],
    [`SS_SCAN/`], [finds which GPIO a reader's chip select is really on],
    [`IR_LAMP/`], [projection lamp over infrared — written, untested],
    [`SPHERE_LAMP/`], [predecessor of `RFID_BLE`; superseded],
    [`IADE-ESP32-RFID-RGB/`], [original starting sketch — stock MFRC522 example adapted to two readers; superseded],
    [`LED_TEST/`, `LED_MAX/`], [debugging for the discrete LED; dead],
  ),
  table(
    columns: (auto, 1fr),
    table.header[Everything else][Contents],
    [`TONES/`], [the four tones and the script that generates them],
    [`REPORT.typ`], [the source of this document],
    [`WIRING.typ`], [the source of `WIRING.pdf`, the bench sheet],
    [`common.typ`], [shared styling and the wiring tables both use],
    [`WIRING.md`], [wiring, pin maps, and the electrical traps],
    [`README.md`], [orientation and build instructions],
    [`RAW/`], [project brief and reference photographs],
  ),
)
]
