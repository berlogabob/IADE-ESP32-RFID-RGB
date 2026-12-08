# Project Report — IADE-ESP32-RFID-RGB

**Date:** 2026-08-04
**Platform:** NodeMCU ESP-32S (ESP32-WROOM-32, CP2102), Arduino core `esp32:esp32` 3.3.11, `arduino-cli` 1.5.1
**Repository:** `IADE-ESP32-RFID-RGB`
**Status:** Core system working on hardware. One end-to-end acceptance test outstanding (§7.1).

---

## 1. Summary

The piece is an interactive object: two RFID readers act as *holders*, each
accepting a tagged *sphere*. Which sphere sits in which holder determines a
colour on an RGB light and a musical note played through a speaker.

All three subsystems now run together on one ESP32 from a single sketch,
`RFID_BLE/RFID_BLE.ino`:

| Subsystem | Implementation | State |
|---|---|---|
| Input | 2× RC522 on a shared SPI bus | working, verified |
| Light | BJ-5VRGB RGB strip controller over Bluetooth LE | working, verified |
| Sound | MP3-TF-16P playing tones from an SD card | working, verified |

The most significant outcome is not any single feature but a change of approach
on the light: the original design drove a discrete RGB LED from three PWM pins
and never produced light despite extended debugging. Replacing it with a
commercial Bluetooth strip controller removed the failing hardware from the
system entirely rather than continuing to debug it. The same instinct later
applied to the projection lamp, which is driven by impersonating its infrared
remote instead of opening it.

Three of the four significant faults encountered during this work were
**electrical, not software** — a power budget overrun, a dead ground pin, and an
inaudible speaker response. Each initially presented as a firmware bug. This is
recorded in detail in §6 because the misdiagnosis cost more time than the fixes.

---

## 2. Objective and scope

### In scope

- Read two RFID tags on two independent readers and determine which is where.
- Map every sphere/holder combination to a colour and to a sound.
- Drive a real, purchasable light and a real speaker — not simulations.
- Keep the mapping table in one place so the artistic behaviour can be changed
  without touching hardware code.

### Out of scope for this phase

- Enclosure, mounting, cable management.
- Final audio content. The four tones are deliberately placeholders; they are
  replaced by copying different files onto the SD card, with no code change.
- Control of the SG-DL-PMMA projection lamp. The code is written but the
  required infrared components have not arrived (§7.2).

### Behaviour specification

Derived from the project brief (`RAW/Produto e funcionamento`), reduced to the
two-sphere case:

| Sphere | Holder | Colour | Sound |
|---|---|---|---|
| A (pink) | A (pink) | pink | E5 |
| A (pink) | B (blue) | purple | E5 + G5 |
| B (blue) | A (pink) | purple | E5 + G5 |
| B (blue) | B (blue) | blue | G5 |
| — | — | off | — |
| *(power-on)* | | | C5 |

Matching sphere and holder show that colour; a mismatch shows the mixture of
the two. The purple tone is the two matching notes sounded together, mirroring
the colour mix rather than inventing a third pitch.

---

## 3. System as built

```mermaid
flowchart LR
    subgraph IN["Input"]
        R1["RC522 · Holder A<br/>SS = P5"]
        R2["RC522 · Holder B<br/>SS = P21"]
    end

    ESP["ESP32<br/>RFID_BLE.ino"]

    subgraph OUT["Output"]
        STRIP["BJ-5VRGB controller<br/>+ RGB strip"]
        MP3["MP3-TF-16P<br/>+ speaker"]
    end

    R1 -->|"SPI · shared bus"| ESP
    R2 -->|"SPI · shared bus"| ESP
    ESP -.->|"Bluetooth LE<br/>no wires"| STRIP
    ESP -->|"UART2 · P17/P16"| MP3

    PWR1["USB · laptop or power bank"] --> ESP
    PWR2["USB 5V · wall"] --> STRIP
    PWR3["own supply"] --> MP3
    PWR3 -.->|"common ground"| ESP
```

Three separate power domains, joined only by ground. This is a deliberate
consequence of §6.3.

### 3.1 Hardware inventory

| Item | Identification | Notes |
|---|---|---|
| Microcontroller | NodeMCU ESP-32S, ESP32-WROOM-32 | CP2102 USB-serial, `/dev/cu.usbserial-0001` |
| RFID readers | 2× RFID-RC522 (MFRC522) | **3.3V only**, never the 5V rail |
| Light controller | BJ-5VRGB, Shenzhen Bojia | inline USB, DC5V/1A in and out, BLE + mic |
| Light | 5V analog RGB strip | driven entirely by the controller above |
| Sound module | MP3-TF-16P (DFPlayer Mini clone) | own supply, SD card FAT32 |
| Speaker | small driver on SPK_1/SPK_2 | module's internal bridged amplifier |
| Projection lamp | SG-DL-PMMA, Shenzhen FiO | USB 5V/1A, 24-key IR remote — **not yet driven** |

### 3.2 Pin allocation

| Signal | GPIO | Notes |
|---|---|---|
| SPI SCK / MOSI / MISO | 18 / 23 / 19 | shared by both readers |
| Reader reset (RST) | 0 | shared; **strapping pin**, see §7.4 |
| Reader chip selects | 5, 21 | the only per-reader signal |
| Sound module RX | 17 | through a 1 kΩ series resistor |
| Sound module TX | 16 | direct |
| RGB strip | *(none)* | Bluetooth LE — no pins consumed |
| Formerly RGB LED | 25, 26, 27 | **now free**, see §6.1 |

### 3.3 Software structure

`RFID_BLE/RFID_BLE.ino`, ~420 lines, no external libraries beyond `MFRC522`.
Both the Bluetooth stack (`BLEDevice`) and the serial port used for the sound
module are part of the Arduino ESP32 core. (The separate `IR_LAMP/` sketch,
not part of the piece, additionally needs `IRremoteESP8266`.)

The behaviour table lives in two adjacent functions, `comboColour()` and
`comboTrack()`, which take *(sphere, holder)* and return a colour and a track
number. Changing the piece's behaviour means editing those, and nothing else.
Four assertions in `selfTest()` check the table at boot and print
`SELFTEST PASS` or `FAIL`.

Deliberate design decisions worth stating:

- **No DFPlayer library.** The protocol is a 10-byte frame with a checksum,
  reproduced in `mp3Cmd()` in about ten lines. The common libraries add an
  acknowledgement and reset handshake that MP3-TF-16P clones frequently fail.
- **Folder addressing (`0x0F`), not track index (`0x03`).** The bare "play track
  N" command indexes files by the order they were *copied* to the card, which is
  not the order of their filenames — a notorious source of "the wrong sound
  plays" reports.
- **Presence detection by `PICC_WakeupA`, not `PICC_IsNewCardPresent`.** The
  latter sends REQA, which a card that has already been read ignores, so a
  resting sphere would read as removed.
- **Write to the light only on an actual change of colour.** Each Bluetooth
  write costs roughly 80 ms; spending that on every polling pass would starve
  the readers.

---

## 4. Work completed

### 4.1 Light — reverse-engineering the Bluetooth controller

No published protocol existed for this controller. The route to a working
implementation was:

1. **Scan.** An ESP32 BLE scan found the device advertising as `BJ_LED_M` at
   `be:30:fb:00:38:36`, manufacturer data `ELKBJH30V008`.
2. **Enumerate.** Connecting and walking the GATT tree revealed a single
   undocumented service `eea0` with two writable characteristics, `ee01`
   (write-without-response, notify) and `ee02` (write, write-without-response).
   The advertised services — HID and Battery — are decoration and do not exist
   on the device.
3. **Probe.** The three widely-documented protocol families (ELK-BLEDOM,
   Triones/LEDBLE, Mohuan) were tried against both characteristics — six
   combinations. Each combination identified itself by blinking the strip red a
   different number of times, so the result was readable without instruments.
   **All six were ignored.**
4. **Search.** With the device name known, a published reverse-engineering
   effort was found — [8none1/bj_led](https://github.com/8none1/bj_led) —
   documenting a `69 96` frame family.
5. **Confirm.** Two further probes, one per characteristic, identified `ee02`
   as the one that responds. `ee01` accepts writes and does nothing.

The resulting protocol:

```
colour     69 96 05 02 RR GG BB
power on   69 96 06 01 01
power off  69 96 02 01 00
```

**Note for future work: the `ELK` prefix in the manufacturer string is
misleading and cost a full probe cycle.** It is recorded in `WIRING.md` so the
dead ends are not re-explored.

### 4.2 Light — calibration

Two corrections were needed before the output looked right, both preserved as
adjustable values rather than hard-coded constants:

- **White balance.** The strip's green die is brighter per unit drive than red
  and blue, so an uncorrected `255,255,255` reads distinctly green. A per-channel
  gain was introduced and tuned by eye over three iterations — 170, then 140,
  then **`GAIN_G = 110`**, which produced neutral white. Red and blue remain at
  255. This is the only place in the codebase where the physical strip is
  compensated for; everything else works in ideal RGB.
- **Power-cycle flash.** Using the controller's power-off command and then
  powering back on made it restore its previous colour for one frame, producing
  a visible white blip. "Off" is now the colour black. The power commands remain
  available for genuinely turning the lamp off.

### 4.3 Sound

Four tones were generated with `sox` and committed as `TONES/make_tones.sh`, so
regenerating at a different pitch is one edit rather than four remembered
commands. Three revisions were needed:

1. **First attempt used `ffmpeg`.** Verification against a known reference
   showed its `sine` source produces output at ~0.125 amplitude — roughly 18 dB
   down, inaudible through a small amplifier. Switched to `sox`.
2. **Second attempt produced correct 261/329/392 Hz tones at proper level**,
   confirmed by measurement, but on the actual speaker they were heard as
   vibration rather than pitch.
3. **Final version** raised everything an octave (C5/E5/G5), replaced sine with
   triangle, added a 250 Hz high-pass and a plucked envelope. Rationale in §6.4.

The purple tone is E5 and G5 mixed, each at half amplitude to prevent clipping,
then normalised back to match the level of the single notes — two notes beating
against each other otherwise land about 6 dB quieter, which reads as a fault.

### 4.4 Diagnostics built along the way

These were written to answer specific questions and are worth keeping:

- **`MP3_TEST/`** — the sound module in isolation, dumping every byte it returns.
  `#define LOOPBACK 1` turns it into a UART self-test: with the module unplugged
  and GPIO16 jumpered to GPIO17, it reports whether the ESP32's own serial port
  is at fault, before any time is spent on the module.
- **`mp3Drain()`** in the main sketch — decodes the module's replies, which
  nothing had ever listened to. This is the difference between "no sound" and
  "the module reports error 02, file not found".
- **A 5-second status heartbeat** — re-reads both readers' registers, reports
  Bluetooth state, holder occupancy and free heap. It replaced boot-only
  diagnostics that were unreadable in practice (§6.5).

---

## 5. Verification and evidence

All evidence below is from captured serial output on the assembled hardware.

**All three subsystems running together:**

```
mp3 <- 7E FF 06 48 00 00 04 FE AF EF     module reports 4 files on the SD card
mp3 <- 7E FF 06 3D 00 00 04 FE BA EF     module reports a track played to completion
status:  R1 ver 0x92/ant 0x83  R2 ver 0x92/ant 0x83  BLE ok  holders A=- B=-  heap 143108
```

Reader version `0x92` and antenna `0x83` are the healthy values; `0x00`/`0xFF`
would mean a reader not answering on the bus, and antenna `0x80` would mean the
RF drivers are off. `BLE ok` means the write characteristic is resolved.

**Stability:** a 90-second run showed the heartbeat unchanged throughout, with
free heap flat at 143 108 bytes — no leak, no reconnects, no resets.

**Light:** verified by eye through the full colour cycle, including the white
balance iterations described in §4.2.

**Sound:** the module's `0x3D` "track finished" replies were observed for tracks
1 through 4 in the order requested, confirming both that commands are received
and that all four files exist and play. Confirmed audible by the operator.

**Build:** `RFID_BLE` compiles to 1 106 603 bytes, **84% of the default 1.31 MB
application partition**, with 41 500 bytes of static RAM. No partition scheme
change was required, contrary to the initial estimate.

---

## 6. Issues encountered

| # | Symptom | Root cause | Resolution | Status |
|---|---|---|---|---|
| 6.1 | Discrete RGB LED never lit | not conclusively identified | replaced the whole approach with a BLE strip | closed |
| 6.2 | Strip ignored all known protocols | undocumented vendor protocol | probed systematically, then found published research | closed |
| 6.3 | BLE, audio and uploads all broke at once | 5V budget overrun | separate supply for the sound module | closed |
| 6.4 | Speaker vibrated instead of sounding a note | tones below the driver's usable range | octave up, triangle wave, high-pass | closed |
| 6.5 | Serial logs unreadable or misleading | capture method, not firmware | status heartbeat + a correct capture recipe | closed |
| 6.6 | Sound module answered once, then never again | one dead GND pin on the devkit | moved the ground wire | closed |
| 6.7 | Bluetooth client object leaked per reconnect | core has no `deleteClient()` | create one client, reuse it | closed |
| 6.8 | IR receiver on hand was the wrong component | reflective sensor ≠ remote receiver | specified the correct part | open, §7.2 |

The four that carry lessons are expanded below. 6.2 is not repeated here — its
full story is §4.1 and Appendix A.

### 6.1 The discrete RGB LED that never lit

**Symptom.** A common-cathode RGB LED on GPIO 25/26/27 through series resistors
produced no light in any configuration.

**Investigation.** Common-anode versus common-cathode was ruled out. The LED was
tested from a bench supply outside the circuit. A minimal sketch holding all
three pins permanently high (`LED_MAX/`) was flashed. A GPIO sweep (`LED_TEST/`)
tried fourteen candidate pins.

**Resolution.** The cause was never conclusively identified. Rather than
continue, the light output was moved to a commercial RGB strip with its own
controller and power supply — hardware that was already known to work, because
it worked with its own phone app.

**Lesson.** When a component has resisted several independent hypotheses,
consider whether it needs to exist at all. Replacing it removed the failing part
from the system rather than explaining it, and freed three GPIOs. The two
debugging sketches remain in the repository and can now be deleted.

### 6.3 Powering the sound module from the ESP32 — the worst fault of the project

**Symptom.** With the module's VCC and GND connected to the ESP32, three
apparently unrelated failures appeared simultaneously:

- the Bluetooth light stopped responding;
- the speaker produced a pulsing buzz instead of playing;
- `arduino-cli upload` began failing with *"Serial data stream stopped: possible
  serial noise or corruption"*.

**Why it misled.** Each symptom points somewhere else. The upload failure looks
like a wiring fault on the serial pins; the buzz looks like an audio or file
problem; the Bluetooth failure looks like a firmware regression. Considerable
time went into the hypothesis that the module had been wired to GPIO1/GPIO3 —
the USB serial pins — which would have explained the upload corruption
convincingly. It was wrong.

**Root cause.** A 5V budget overrun. A laptop USB port supplies 500 mA. This
build wants more:

| Load | Peak draw |
|---|---|
| ESP32 with the Bluetooth radio transmitting | ~250 mA |
| 2× RC522 during RF bursts | ~200 mA |
| MP3-TF-16P amplifier driving a speaker | 500 mA+ |

The amplifier's draw is bursty at audio rate, so it modulates the supply rail in
time with the sound — which is precisely why the buzz *pulsed*.

**Resolution.** The module runs from its own supply, with grounds tied to the
ESP32 through a common terminal block. A 470–1000 µF capacitor across its
VCC/GND absorbs the remainder.

**Lesson.** Multiple unrelated subsystems failing at the same moment is a power
signature, not a coincidence. It should be the *first* hypothesis, not the last.
The diagnostic is nearly free: disconnect the newest load and see what recovers.

### 6.4 A note that was felt rather than heard

**Symptom.** With the module verified working and the correct files playing, the
speaker produced vibration rather than a recognisable pitch.

**Root cause.** The tones were C4/E4/G4 (261–392 Hz), generated as pure sine
waves. A small speaker cannot move enough air at those frequencies to produce a
fundamental; the cone simply travels. A pure sine compounds this by offering no
harmonic content — for a small driver, the harmonics are what actually carries
the perceived pitch.

**Resolution.** Three changes together:

- **Up an octave** to C5/E5/G5 (523–784 Hz), within the driver's usable range.
- **Triangle wave instead of sine**, so there is harmonic content to reproduce.
  Not square, which is harsh and reads as buzz.
- **High-pass at 250 Hz**, removing excursion that cannot become sound, plus a
  plucked envelope so each tone reads as a struck note rather than a burst.

**Lesson.** "Correct signal" and "audible signal" are different requirements.
The files measured perfectly at every stage — right frequency, right amplitude —
and were still wrong for the transducer. Verification has to end at the output
the audience actually experiences.

### 6.5 Note on diagnostic method

Two capture problems produced actively misleading evidence:

- A naive `cat` on the serial device **re-emitted its stale buffer** whenever
  output was sparse, producing a 961 KB log containing 44 000 repetitions of a
  single line. It read exactly like a boot loop. Nothing was wrong with the
  firmware.
- The same reader **lost the first lines of output** while the terminal settings
  were being applied, so boot-time diagnostics — reader versions, self-test
  result — were never captured.

Both were addressed structurally rather than by being more careful: the sketch
now prints a full status line every five seconds, so any capture window sees the
system state regardless of when it starts, and `screen` replaced the ad-hoc
reader. **The general point: if a diagnostic can lie, it will, and the fix
belongs in the instrument rather than in the operator's vigilance.**

### 6.6 One dead ground pin

**Symptom.** After the power fix, the sound module replied to commands exactly
once and then went silent permanently. Its own IO1/IO2 buttons continued to play
tones perfectly, proving the module, SD card, files, amplifier and speaker were
all sound.

**Root cause.** One of the devkit's two GND pins made no connection.

**Resolution.** Move the ground wire to the other pin.

**Lesson.** Two devices' UARTs cannot communicate without a shared reference. A
ground that is present-but-intermittent produces symptoms indistinguishable from
a protocol bug — including working once and then never again, which is a pattern
that strongly suggests software state. It is not. The isolating test that would
have found this immediately is the loopback mode now built into `MP3_TEST/`.

---

## 7. Open issues and risks

### 7.1 The behaviour table has not been exercised end to end — *medium*

Every subsystem is verified independently, and they coexist. But no captured run
shows a tag being placed and the corresponding colour *and* sound occurring. The
mapping is asserted at boot by `selfTest()`, which checks the table's logic but
cannot check that the right physical thing happens.

**Action:** place each sphere in each holder in turn — four placements — and
confirm colour and note against the table in §2. Specifically include placing a
sphere on the second reader while the first is still occupied, which is the case
where the ~110 ms of Bluetooth and audio latency could cause a missed read.

### 7.2 The projection lamp is not driven — *medium, blocked externally*

`IR_LAMP/IR_LAMP.ino` is written and compiles but has never run. It needs a
**TSOP38238** (or VS1838B/TSOP4838) demodulating receiver to learn the remote's
codes and a **940 nm IR LED** to send them — together about €1.

Two components already on hand were examined and rejected: a bq ZUM BLOQS sensor
and a Grove Infrared Reflective Sensor (RPR220). Both are reflective
emitter/detector pairs for line-following. Neither contains the 38 kHz
demodulator that makes remote-code reception possible, and in both the emitter
is hardwired on, so neither can transmit either.

### 7.3 Bluetooth reconnection blocks the readers for 10 seconds — *low*

If the strip controller becomes unreachable, the sketch retries every 30
seconds, and each attempt runs a 10-second blocking scan during which tags are
not polled. This was a deliberate trade — a dark lamp is preferable to readers
that stop working when the lamp is unplugged — but it is visible behaviour.

**Possible improvement:** reconnect directly to the cached address rather than
rescanning, falling back to a scan only if that fails. Near-instant in the
common case.

### 7.4 Reader reset is on GPIO0, a strapping pin — *low, long-standing*

GPIO0 selects boot mode. If an RC522 ever holds it low at reset the board will
not boot or accept uploads. It has worked throughout. If uploads begin failing
with "wrong boot mode detected", move RST to the free GPIO22 and update
`RST_PIN`.

### 7.5 One Bluetooth connection at a time — *low, inherent*

The strip controller accepts a single connection. While the phone app is
connected, the ESP32 cannot find the device at all — the symptom is
`target not found` in the scan, which does not obviously suggest the app. This
is a property of the hardware and cannot be fixed in code, only documented.

### 7.6 Repository contains superseded sketches — *low, housekeeping*

`SPHERE_LAMP/` is the predecessor of `RFID_BLE/` and still drives the discrete
LED that never worked. `LED_TEST/` and `LED_MAX/` exist solely to debug that LED.
Keeping them invites editing the wrong file.

**Action:** delete `LED_TEST/` and `LED_MAX/`; either delete `SPHERE_LAMP/` or
mark it clearly as historical.

### 7.7 Placeholder audio — *by design, not a defect*

The four tones are explicitly temporary. Because the sketch refers only to track
numbers, replacing them means copying different files to `/01/` on the card. No
code change, no reflash. Real content should keep the same four-file structure.

---

## 8. Recommendations

**Immediate**

1. Run the four-placement acceptance test in §7.1 and record the result.
2. Delete the dead sketches listed in §7.6.
3. Mark the devkit's faulty GND pin physically, so the fault from §6.6 is not
   rediscovered by whoever next wires the board.

**Short term**

4. Order the two infrared components (§7.2) and complete the projection lamp
   path, which is written and waiting.
5. Replace the placeholder tones with the intended audio.
6. Implement the fast Bluetooth reconnection in §7.3.

**Before installation**

7. Move off laptop USB to a supply with real current headroom, keeping the three
   power domains separate and grounds common, as in §3. A worked option (bare
   Li-ion cell through an MT3608 boost converter) is in `WIRING.md`,
   "Alternative: bare Li-ion cell".
8. Soak-test for several hours with tags going in and out, watching the `heap`
   figure in the status line for drift.
9. Decide the enclosure's constraint on Bluetooth range and reader placement —
   the RC522's usable range is only a few centimetres and is degraded by metal.

---

## Appendix A — Bluetooth protocol reference

```
Device        BJ_LED_M   be:30:fb:00:38:36   mfr data "ELKBJH30V008"
Service       0000eea0-0000-1000-8000-00805f9b34fb
Characteristic 0000ee02-0000-1000-8000-00805f9b34fb   (ee01 accepts writes, does nothing)

colour        69 96 05 02 RR GG BB
power on      69 96 06 01 01
power off     69 96 02 01 00
```

Frames must be spaced ~80 ms apart; back-to-back writes are dropped. Source:
[8none1/bj_led](https://github.com/8none1/bj_led). The ELK-BLEDOM (`7E … EF`),
Triones (`56 … AA`) and Mohuan formats were tested against both characteristics
and do not work — do not retry them.

## Appendix B — Sound module reply codes

Printed by the sketch as `mp3 <- 7E FF 06 XX ...`; `XX` is the code.

| Code | Meaning |
|---|---|
| `3F` | initialisation complete; parameter says which media mounted (`02` = SD) |
| `3A` / `3B` | media inserted / removed |
| `3D` | track finished playing |
| `40` | error — parameter `01` card not ready, `02` file not found |
| `48` | reply to the file-count query issued every 5 seconds |

## Appendix C — Audio specification

Generated by `TONES/make_tones.sh`; SD card FAT32, files at `/01/00N.mp3`.

| Track | Note | Frequency | Waveform |
|---|---|---|---|
| 001 | C5 | 523.25 Hz | triangle |
| 002 | E5 | 659.26 Hz | triangle |
| 003 | G5 | 783.99 Hz | triangle |
| 004 | E5 + G5 | mixed | triangle, normalised |

0.7 s duration, 5 ms attack, 500 ms decay, 250 Hz high-pass, 44.1 kHz mono MP3.

## Appendix D — Working commands

```sh
# Build and flash
arduino-cli compile --fqbn esp32:esp32:nodemcu-32s RFID_BLE
arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:nodemcu-32s RFID_BLE

# Regenerate the tones
sh TONES/make_tones.sh

# Capture serial reliably (see §6.5 for why the obvious methods fail)
screen -dmS ser -L /dev/cu.usbserial-0001 115200   # logs to screenlog.0
screen -S ser -X quit                              # stop; frees the port for uploads
```

The uploader and any serial monitor cannot hold the port simultaneously. Stop
the monitor before flashing.

## Appendix E — Repository contents

| Path | Contents |
|---|---|
| `RFID_BLE/` | **the complete piece** — readers, light, sound |
| `LED_BLE/` | Bluetooth strip in isolation |
| `MP3_TEST/` | sound module in isolation, with UART loopback mode |
| `SS_SCAN/` | finds which GPIO a reader's chip select is really on |
| `IR_LAMP/` | projection lamp over infrared — written, untested |
| `TONES/` | the four tones and the script that generates them |
| `SPHERE_LAMP/` | predecessor of `RFID_BLE`; superseded |
| `IADE-ESP32-RFID-RGB/` | original starting sketch — stock MFRC522 example adapted to two readers; superseded |
| `LED_TEST/`, `LED_MAX/` | debugging for the discrete LED; dead |
| `WIRING.md` | wiring, pin maps, and the electrical traps |
| `README.md` | orientation and build instructions |
| `RAW/` | project brief and reference photographs |
