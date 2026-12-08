# IADE-ESP32-RFID-RGB

An RFID-driven light and sound piece on a NodeMCU ESP-32S. Two RC522 readers act
as holders; placing a tagged sphere in a holder sets the colour of an RGB strip
over Bluetooth LE and plays a note through an MP3 module.

**`RFID_BLE/RFID_BLE.ino` is the complete sketch** — readers, light and sound.
The others are single-purpose test sketches, listed under
[Sketches](#sketches) below. A full write-up of what was built, what broke and
why, is in [REPORT.md](REPORT.md).

The RFID layer on its own: two readers share one SPI bus, each with its own chip
select, everything else common. Tapping a card prints its UID over serial.

```
Reader 1 version 0x92  antenna 0x83
Reader 2 version 0x92  antenna 0x83
Scanning MIFARE Classic NUID on all readers.
Reader 1:  D7 FA 97 A2
Reader 2:  D7 FA 97 A2
```

## Hardware

| | |
|---|---|
| Board | NodeMCU ESP-32S (CP2102 USB-serial) |
| Readers | 2× RFID-RC522 (MFRC522, **3.3V only**) |
| Power | USB power bank into the micro-USB port |

Wiring, including the daisy-chain junctions and the pin map, is in
[WIRING.md](WIRING.md). Short version: `P18`/`P23`/`P19` = SCK/MOSI/MISO and
`P0` = RST go to **both** readers; `P5` and `P21` are the per-reader chip
selects. Readers run off `3V3`, never the 5V rail.

## Build

```sh
arduino-cli compile --fqbn esp32:esp32:nodemcu-32s IADE-ESP32-RFID-RGB
arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:nodemcu-32s IADE-ESP32-RFID-RGB
arduino-cli monitor -p /dev/cu.usbserial-0001 -c baudrate=115200
```

Needs the `esp32:esp32` core and the `MFRC522` library (miguelbalboa, 1.4.x).
Works equally from the Arduino IDE — just set the Serial Monitor to **115200**.

The IDE's Serial Monitor and the uploader cannot hold the port at the same time.
Close the monitor before uploading.

## Reading the boot output

`setup()` prints a health line per reader before scanning starts. It is the
fastest way to tell a wiring fault from a card fault:

| Field | Good | Bad means |
|---|---|---|
| `version` | `0x92` (or `0x91`/`0x12`/`0x88`) | `0x00`/`0xFF` — reader not answering on the bus at all |
| `antenna` | `0x83` | `0x80` — RF drivers not enabled, so the reader is deaf even though SPI works |

## Adding more readers

Add a free GPIO to `SS_PINS` and a matching constructor:

```c
const byte SS_PINS[] = {5, 21, 22};
MFRC522 rfid[NUM_READERS] = {
  MFRC522(SS_PINS[0], MFRC522::UNUSED_PIN),
  MFRC522(SS_PINS[1], MFRC522::UNUSED_PIN),
  MFRC522(SS_PINS[2], MFRC522::UNUSED_PIN),
};
```

`NUM_READERS` and both loops follow automatically. Wire the new reader's
SCK/MOSI/MISO/RST/3V3/GND in parallel with the others — only SDA is unique.

## Two things that will bite you

Both cost a long debugging session on this build, and both are load-bearing in
`setup()`:

1. **Deselect every SS pin before calling `PCD_Init()` on any reader.** An
   undriven SS pin floats low, and SS is active-low — so an uninitialised reader
   sits *selected*, swallows its neighbour's init traffic, and fights it on
   MISO. The symptom is one reader working while the other returns either
   garbage or, confusingly, its neighbour's exact register values.
2. **Drive the shared RST high *before* any init, and pass `UNUSED_PIN` to the
   library.** `PCD_Init()` sets the reset pin to `INPUT` to sense power-down, so
   with a *shared* RST each reader's init re-floats the line. Worse, a rising
   edge on RST after init hard-resets the chips back to defaults — leaving
   `version` readable but the antenna switched off.

## Sketches

| Sketch | Purpose | State |
|---|---|---|
| **`RFID_BLE/`** | **The piece: readers + BLE strip + sound** | **working** |
| `LED_BLE/` | BLE strip alone — cycles R/G/B/white | working |
| `MP3_TEST/` | Sound module alone, with a UART loopback mode | working |
| `SS_SCAN/` | Finds which GPIO a reader's SDA is really on | diagnostic |
| `IR_LAMP/` | Impersonates the projection lamp's IR remote | blocked on parts |
| `SPHERE_LAMP/` | Predecessor of `RFID_BLE`, drives a discrete RGB LED | superseded |
| `LED_TEST/`, `LED_MAX/` | Debugging that discrete LED | dead, deletable |

```sh
arduino-cli compile --fqbn esp32:esp32:nodemcu-32s RFID_BLE
arduino-cli upload -p /dev/cu.usbserial-0001 --fqbn esp32:esp32:nodemcu-32s RFID_BLE
```

`RFID_BLE` is 84% of the default 1.31 MB app partition. If it ever overflows,
add `:PartitionScheme=huge_app` to the fqbn rather than trimming features.

### Light — RGB strip over Bluetooth LE

The BJ-5VRGB controller is reached as a BLE client; **no wires run between the
ESP32 and the strip**. Service `eea0`, characteristic `ee02`, `69 96` frame
family. Full protocol, the `GAIN_G` white-balance knob and the traps are in
[WIRING.md](WIRING.md#rgb-strip-over-bluetooth-le--working).

Two things that cost time: the phone app holds an exclusive connection, so the
ESP32 cannot find the device while the app is open; and the controller's
manufacturer string begins with `ELK` but it does **not** speak the ELK-BLEDOM
protocol.

### Sound — MP3-TF-16P

Four placeholder tones, one per lamp state, generated by `TONES/make_tones.sh`
and living at `/01/001.mp3` … `/01/004.mp3` on a FAT32 card. Replace the files
with real music later; the sketch only ever refers to track numbers.

| Track | State | Colour | Tone |
|---|---|---|---|
| `001` | startup | — | C5 |
| `002` | sphere A in holder A | pink | E5 |
| `003` | sphere B in holder B | blue | G5 |
| `004` | mismatch, either direction | purple | E5 + G5 |

**The module must have its own 5V supply** with grounds tied to the ESP32 —
powering it from the ESP32's 5V pin breaks BLE, audio and uploads at once. See
[WIRING.md](WIRING.md#do-not-power-this-module-from-the-esp32s-5v-pin).

### `IR_LAMP/` — projection lamp over IR (blocked on parts)

Impersonates the SG-DL-PMMA lamp's 24-key remote. `#define CAPTURE 1` learns the
remote's NEC codes through a TSOP38238; `CAPTURE 0` replays them through an IR
LED. Needs `IRremoteESP8266`. Compiles, untested — waiting on a 940nm IR LED and
a demodulating receiver. Reflective/line-follower IR sensors will **not** work;
they have no 38 kHz demodulator.

## Diagnostics

`SS_SCAN/SS_SCAN.ino` is a standalone one-shot sketch that walks every free GPIO,
uses each as a chip select, and reports which ones answer with a valid MFRC522
version byte. Use it when a reader is silent and you want to know whether its
SDA wire is on the pin you think it is.

Note it parks each pin HIGH after probing, so a reader with a floating SS
answers *every* probe until the scan reaches its real pin — the last responding
GPIO is the answer, not the first.

`MP3_TEST/MP3_TEST.ino` isolates the sound module: it dumps every byte the
module sends back, and `#define LOOPBACK 1` turns it into a UART self-test —
jumper GPIO16 to GPIO17 with the module unplugged, and it tells you whether the
ESP32's serial port is the problem before you go looking at the module.

### Reading the running system

`RFID_BLE` prints a status line every 5 seconds. It is the fastest way to see
the whole machine at once:

```
status:  R1 ver 0x92/ant 0x83  R2 ver 0x92/ant 0x83  BLE ok  holders A=- B=-  heap 143108
```

Reader registers are re-read each time rather than trusted from boot, so a
reader that dies mid-run shows up. `heap` should be flat; a downward trend is a
leak. Sound-module replies appear as `mp3 <- 7E FF 06 ...` — a `48` frame is its
answer to "how many files are on the card", which should read `04`.

## Known simplifications

- UIDs reprint on every polling pass while a card sits on the reader. Add
  per-reader dedup if the serial spam gets annoying.
- `LED_MAX/` and `LED_TEST/` exist only to debug a discrete RGB LED on
  `P25`/`P26`/`P27` that never lit. That path is abandoned — the light is
  wireless now. Delete both once nobody misses them.
- `SPHERE_LAMP/` is the predecessor of `RFID_BLE/` and still drives that dead
  LED. Kept for history; edit `RFID_BLE/` instead.
- The behaviour table has not yet been exercised end to end on hardware — each
  subsystem is verified separately. See [REPORT.md §7.1](REPORT.md).
- One GND pin on the devkit used for this build is dead. If serial to the sound
  module goes intermittent, move the ground wire before suspecting code.
- `RST` is on `P0`, a boot strapping pin. It has worked throughout, but if
  uploads ever start failing with "Wrong boot mode detected", unplug the two RST
  wires or move them to `P22` and update `RST_PIN`.
