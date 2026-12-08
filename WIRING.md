# Wiring — ESP32 + 2× RC522 + IR lamp

Power: **USB power bank → ESP32 micro-USB port.** Nothing to wire, nothing to
trim. The board's onboard 3.3V regulator (AMS1117) feeds both readers from the
`3V3` pin. **RC522 is 3.3V only — never wire it to the 5V rail.**

Signals: both readers share the VSPI bus and RST; only SS/CS is per-reader.

## Pin map

| Signal | ESP32 pin | Reader 1 | Reader 2 |
|--------|-----------|----------|----------|
| SCK    | P18       | SCK      | SCK      |
| MOSI   | P23       | MOSI     | MOSI     |
| MISO   | P19       | MISO     | MISO     |
| RST    | P0        | RST      | RST      |
| SS/CS  | P5 / P21  | SDA (P5) | SDA (P21)|
| VCC    | 3V3       | 3.3V     | 3.3V     |
| GND    | GND       | GND      | GND      |

## How to physically join the shared lines

Six signals go to **both** readers — SCK, MOSI, MISO, RST, 3V3, GND. Only the two
SS lines are point-to-point. That means six 3-way junctions.

Don't solder Y-splices floating in mid-air. Daisy-chain through the reader pad —
two wires in one hole is far easier and more robust:

```
ESP32 pin ──wire 1──> Reader 1 pad ──wire 2──> Reader 2 pad
                      (both wires soldered into the same hole)
```

**This is parallel, not series.** The daisy chain is routing convenience only:
all three points are one electrical node. Both readers see the full 3.3V — a
real series connection would give each ~1.65V and neither would work. Current
into Reader 2 does pass through Reader 1's pad, which is fine at ~100mA.

**14 wires total:** 6 (ESP32→R1) + 6 (R1→R2) + 2 SS.

On a breadboard, skip soldering entirely — two jumpers into the same rail row
form the identical node.

## Notes

- Shared: SCK, MOSI, MISO, RST, 3V3, GND tie to both readers. Unique: SS1→P5, SS2→P21.
- The daisy-chain SPI stub is irrelevant at the RC522's ~1MHz over short leads.
- Reader VCC = **3V3**, never the 5V rail.
- **Never connect a 5V supply to the 5V/VIN pin while the USB data cable is
  plugged in.** On this devkit VIN ties to USB 5V, so it back-feeds the host
  port. Irrelevant if you power *through* the USB port — which is the point.
- **Power-bank auto-shutoff.** Many banks cut out below ~50–100mA draw. This
  build pulls ~150–280mA (ESP32 ~80mA with no WiFi, plus up to ~100mA per RC522
  during RF transmit), so it should stay alive. If the board dies after ~30s of
  idle, that's the bank, not the wiring.
- **AMS1117 heat.** ~280mA across (5V − 3.3V) ≈ 0.5W dissipated. The regulator
  runs hot to the touch. Normal, but don't enclose it without airflow.
- **RST on P0 is a strapping pin.** GPIO0 selects boot mode; if the RC522 holds
  it low at reset the board won't boot or auto-upload. It works today, so leave
  it. If uploads start failing, unplug the two RST wires or move RST to the free
  P22 and change `RST_PIN` in the sketch to match.
- Add a ~470µF cap across 3V3/GND near the readers **only** if taps become
  unreliable — RC522 RF bursts are the load spikes worth smoothing.

## Light output — wireless either way

Two light sources, and **neither one is wired to the ESP32**. Both are driven
over the air, so the ESP32 side stays a bare board and the light keeps working
with its original controller or remote.

| Light | Link | Sketch | State |
|---|---|---|---|
| BJ-5VRGB RGB strip | Bluetooth LE | `LED_BLE/LED_BLE.ino` | **working** |
| SG-DL-PMMA projection lamp | IR | `IR_LAMP/IR_LAMP.ino` | waiting on IR parts |

### RGB strip over Bluetooth LE — working

No wiring at all. The controller and strip run from a wall-socket USB 5V supply;
the ESP32 just connects to it as a BLE client.

Verified on hardware 2026-07-31:

| | |
|---|---|
| Advertised name | `BJ_LED_M` |
| Address | `be:30:fb:00:38:36` |
| Manufacturer data | `ELKBJH30V008` |
| Service | `0000eea0-0000-1000-8000-00805f9b34fb` |
| Characteristics | `0000ee01` (write-nr, notify) · **`0000ee02`** (write, write-nr) |

`ee02` is the one that responds; `ee01` accepts writes and does nothing.

Frames — the "69 96" BJ_LED family, documented at
<https://github.com/8none1/bj_led>:

```
colour     69 96 05 02 RR GG BB
power on   69 96 06 01 01
power off  69 96 02 01 00
```

Notes:

- **One connection at a time.** The phone app must be disconnected or the ESP32
  cannot connect at all. Symptom is `target not found` in the scan.
- The `ELK` in the manufacturer string is a red herring. The ELK-BLEDOM
  (`7E … EF`), Triones (`56 … AA`) and Mohuan formats were all probed against
  both characteristics and ignored. Don't retry them.
- **~80ms between frames.** Back-to-back writes get dropped.
- **`GAIN_G = 110` in the sketch is a calibration, not a magic number.** The
  green die is brighter per unit drive than red and blue, so an uncorrected
  255/255/255 reads green. Retune it by eye if the strip or controller is ever
  swapped — it's the only place the physical strip is compensated for.
- "Off" in the colour cycle is black, not `power off`. Power-cycling makes the
  controller restore its previous colour on the way back up, which flashes white
  for a frame.

### Projection lamp over IR — waiting on parts

The lamp is an **SG-DL-PMMA** projection desk lamp (USB 5V/1A) driven by a
24-key IR remote. **Nothing connects the ESP32 to the lamp.** The ESP32 blinks
its own IR LED with the same codes the remote sends, so the lamp is controlled
without opening it, and its own remote still works.

Sketch: `IR_LAMP/IR_LAMP.ino` (`#define CAPTURE` picks learn vs. send mode).
Blocked until the IR LED and receiver below are on hand.

| ESP32 pin | Component | Pin |
|-----------|-----------|-----|
| P4        | 100Ω resistor → IR LED | anode (long leg) |
| GND       | IR LED | cathode (short leg, flat side) |
| P14       | TSOP38238 | OUT |
| 3V3       | TSOP38238 | VS |
| GND       | TSOP38238 | GND |

Both pins are free — they don't touch the RC522 map above.

### Notes

- **Two parts, two jobs.** The TSOP38238 receiver only *learns*: you point the
  real remote at it once and record what each button sends. The IR LED does the
  actual work forever after. Once the codes are in the sketch the receiver can
  come off the board.
- **IR LED must be 940nm.** 850nm parts are sold alongside them and work badly
  with a 38kHz receiver.
- **Polarity matters** and an IR LED gives no visual clue when it's backwards —
  it emits nothing you can see either way. Long leg to the resistor. To check
  it's alive, point it at a phone camera while the sketch sends: the camera sees
  IR as a white/purple flicker, your eye doesn't.
- **Line of sight.** Aim the LED at the same window on the lamp you'd point the
  remote at. Straight off the GPIO it's ~15mA, good for roughly a metre. If that
  isn't enough, drive it through a 2N2222 with a 22Ω resistor off the 5V rail —
  only bother if range is actually short.
- **TSOP38238 pinout is not guessable** — the order differs by manufacturer.
  With the domed side facing you the usual order is OUT, GND, VS, but check the
  datasheet for the exact part. VS goes to **3V3**, not 5V.
- **Fire-and-forget.** IR is one-way: the ESP32 cannot read the lamp's state.
  The sketch has to track the intended colour itself and send an explicit OFF at
  boot so software and lamp start in sync.
- **~100ms between commands minimum.** These receivers drop back-to-back frames.
- Only the remote's 16 preset colours are reachable. Arbitrary RGB would mean
  opening the lamp and driving its LEDs directly — a different project.

## Sound — MP3-TF-16P (DFPlayer Mini clone)

Sketch: `RFID_BLE/RFID_BLE.ino`. Tones on the card are generated by
`TONES/make_tones.sh` and live at `/01/001.mp3` … `/01/004.mp3` on a FAT32 card.

| ESP32 | Module | Notes |
|-------|--------|-------|
| — | VCC | **separate 5V supply, not the ESP32** — see below |
| GND | GND | **and** the separate supply's GND — one common ground |
| P17 | RX | through a 1kΩ series resistor |
| P16 | TX | direct |
| — | SPK_1 / SPK_2 | speaker across both, neither side to GND |

### Do not power this module from the ESP32's 5V pin

Measured on this build: with the module's VCC and GND on the ESP32, **the whole
board misbehaves** — BLE stops driving the strip, the module buzzes instead of
playing, and `arduino-cli upload` fails with *"Serial data stream stopped:
possible serial noise or corruption"*. Unplug the module's power and everything
works again. This cost a debugging session; it is not a subtle effect.

The cause is the 5V budget, not the wiring. A laptop USB port gives 500mA, and
this build wants more than that at once:

| Load | Peak |
|---|---|
| ESP32 with the BLE radio transmitting | ~250mA |
| 2× RC522 during RF bursts | ~200mA |
| MP3-TF-16P amp driving a speaker | 500mA+ |

The amp's draw is also *bursty and audio-rate*, so it modulates the rail in step
with the sound — which is what the pulsing buzz was.

**The fix:** give the module its own 5V (a wall USB charger, or a second port on
the same supply feeding the strip controller) and tie the grounds together. The
common ground is not optional — the serial link has no reference without it.
Add a **470–1000µF** electrolytic across the module's VCC/GND, close to the
module, to absorb what is left.

### A dead GND pin will look exactly like a protocol bug

Also measured on this build: one of the devkit's two GND pins made no
connection. The symptom was the sound module answering once and then going
silent for good — commands ignored, no replies, while the module's own IO1/IO2
buttons still played tones perfectly. Nothing in software explains that.

If serial to the module is intermittent, **move the ESP32's ground wire to the
other GND pin** before suspecting anything else. Two boards' UARTs cannot talk
without a shared reference, and a ground that is present-but-flaky produces
symptoms that read as firmware faults.

The SPK output is a **bridged (BTL)** amplifier. Neither speaker terminal may
touch ground; shorting one side distorts the output and can kill the chip. If
you would rather use a powered speaker, take DAC_R/DAC_L instead and leave SPK
unconnected.

### Reading the module's replies

The module answers on its TX line, and `mp3Drain()` in the sketch prints every
10-byte frame it sends as `mp3 <- 7E FF 06 ...`. Silence there means the module
is not talking at all — a power or wiring fault, not a missing file. The codes
worth recognising:

| Byte 3 | Meaning |
|---|---|
| `3F` | init finished; the parameter says which media mounted (`02` = SD) |
| `3A` / `3B` | media inserted / removed |
| `3D` | track finished playing |
| `40` | error — `01` card not ready, `02` no such file |
| `48` | reply to the "how many files on SD" query sent at boot |

A `40 … 02` is the one to expect if the card layout is wrong: the module is fine,
it just cannot find `/01/00N.mp3`.

## Alternative: bare Li-ion cell (no power bank)

Only if you swap the power bank for a raw 3.0–4.2V cell. MT3608 is a **boost
(step-up) converter**, not a voltage divider — it cannot step anything down, so
the source must sit *below* 5V. Turn the trim pot until OUT reads 5.0V **before**
connecting the ESP32.

```mermaid
flowchart LR
    BAT["Battery / DC source<br/>(e.g. 3.7V Li-ion)"]

    subgraph BOOST["MT3608 boost converter<br/>(trim pot = set OUT to 5.0V)"]
        MINp["IN+"]
        MINn["IN-"]
        MOUTp["OUT+"]
        MOUTn["OUT-"]
    end

    subgraph ESP["ESP32 — NodeMCU ESP-32S"]
        VIN["5V / VIN"]
        EG["GND"]
        V33["3V3 out"]
        P18["P18 · SCK"]
        P23["P23 · MOSI"]
        P19["P19 · MISO"]
        P0["P0 · RST"]
        P5["P5 · SS1"]
        P21["P21 · SS2"]
    end

    subgraph R1["RC522 Reader 1"]
        R1V["3.3V"]:::pwr
        R1G["GND"]
        R1SCK["SCK"]
        R1MOSI["MOSI"]
        R1MISO["MISO"]
        R1RST["RST"]
        R1SS["SDA/SS"]
    end

    subgraph R2["RC522 Reader 2"]
        R2V["3.3V"]:::pwr
        R2G["GND"]
        R2SCK["SCK"]
        R2MOSI["MOSI"]
        R2MISO["MISO"]
        R2RST["RST"]
        R2SS["SDA/SS"]
    end

    %% ---- Power path ----
    BAT -->|"+"| MINp
    BAT -->|"−"| MINn
    MOUTp -->|"5V"| VIN
    MOUTn -->|"GND"| EG
    MINn --- MOUTn

    %% ---- Reader power (3.3V from ESP32 regulator) ----
    V33 -->|"3.3V"| R1V
    V33 -->|"3.3V"| R2V
    EG --> R1G
    EG --> R2G

    %% ---- Shared SPI bus + RST ----
    P18 --> R1SCK
    P18 --> R2SCK
    P23 --> R1MOSI
    P23 --> R2MOSI
    P19 --> R1MISO
    P19 --> R2MISO
    P0 --> R1RST
    P0 --> R2RST

    %% ---- Per-reader chip selects ----
    P5 -->|"SS1"| R1SS
    P21 -->|"SS2"| R2SS

    classDef pwr fill:#ffe08a,stroke:#c48f00,color:#000;
```

## Pin map v2 — split by junction type

### Joined pins (6 nodes, daisy-chained)

Each row is **one electrical node**. Wire ESP32→R1, then R1's same pad→R2.

| Node | ESP32 pin | → Reader 1 pad | → Reader 2 pad |
|------|-----------|----------------|----------------|
| SCK  | P18       | SCK            | SCK            |
| MOSI | P23       | MOSI           | MOSI           |
| MISO | P19       | MISO           | MISO           |
| RST  | P0        | RST            | RST            |
| 3V3  | 3V3       | 3.3V           | 3.3V           |
| GND  | GND       | GND            | GND            |

12 wires (2 per row).

### Individual pins (point-to-point)

One wire each, no junction. This is the *only* thing that distinguishes the two
readers — it's how the sketch addresses them.

| Node | ESP32 pin | Goes to        | Sketch |
|------|-----------|----------------|--------|
| SS1  | P5        | Reader 1 · SDA | `SS_PINS[0]` |
| SS2  | P21       | Reader 2 · SDA | `SS_PINS[1]` |

2 wires. **Total: 14.**
