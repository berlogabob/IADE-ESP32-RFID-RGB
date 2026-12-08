/*
 * RFID_BLE — two RC522 holders drive the BJ-5VRGB strip over Bluetooth LE and
 * play a note per state through an MP3-TF-16P.
 *
 *   Sphere A (Pink) in Holder A (Pink) -> strip PINK   + E5
 *   Sphere A (Pink) in Holder B (Blue) -> strip PURPLE + E5+G5
 *   Sphere B (Blue) in Holder A (Pink) -> strip PURPLE + E5+G5
 *   Sphere B (Blue) in Holder B (Blue) -> strip BLUE   + G5
 *
 * Wiring: RC522 as in WIRING.md (SCK 18 / MOSI 23 / MISO 19 / RST 0, SS 5 & 21).
 * MP3-TF-16P: module VCC from its own 5V supply (NOT the ESP32 5V pin — see
 * REPORT.md 6.3), grounds common, module RX <- 1k <- GPIO17, module TX ->
 * GPIO16, speaker on SPK_1/SPK_2. SD card FAT32 holding /01/001.mp3 ../01/004.mp3
 * — generate them with TONES/make_tones.sh.
 * The strip is not wired to anything — its controller runs off its own USB 5V
 * and is reached over BLE. The phone app must be disconnected.
 *
 * Build: arduino-cli compile --fqbn esp32:esp32:nodemcu-32s RFID_BLE
 */

#include <SPI.h>
#include <MFRC522.h>
#include <BLEDevice.h>

// ---------------------------------------------------------------- readers ---

#define RST_PIN 0                   // shared reset for all readers

const byte SS_PINS[] = {5, 21};     // holder A, holder B
const byte NUM_HOLDERS = sizeof(SS_PINS);

MFRC522 rfid[NUM_HOLDERS] = {
  // ponytail: UNUSED_PIN = we drive the shared RST ourselves in setup(). Letting
  // the library own a *shared* reset line makes each PCD_Init() re-float it.
  MFRC522(SS_PINS[0], MFRC522::UNUSED_PIN),
  MFRC522(SS_PINS[1], MFRC522::UNUSED_PIN),
};

// ---------------------------------------------------------------- spheres ---

const byte SPHERE_UIDS[][4] = {
  {0x43, 0xD4, 0xC0, 0x09},   // sphere A — pink
  {0xD4, 0x83, 0x77, 0xD1},   // sphere B — blue
};
const byte NUM_SPHERES = sizeof(SPHERE_UIDS) / 4;

const byte EMPTY = 255;       // "no sphere in this holder"

// ------------------------------------------------------------- strip (BLE) ---

const char *TARGET_NAME = "BJ_LED_M";
const char *SVC_UUID = "0000eea0-0000-1000-8000-00805f9b34fb";
const char *CHR_UUID = "0000ee02-0000-1000-8000-00805f9b34fb";   // ee01 accepts writes and ignores them

// White balance: the green die is brighter per unit drive than red and blue, so
// an uncorrected 255/255/255 reads green. Retune by eye if the strip is swapped.
const byte GAIN_R = 255, GAIN_G = 110, GAIN_B = 255;

BLEClient *client = nullptr;
BLERemoteCharacteristic *chr = nullptr;

struct Colour { byte r, g, b; };
const Colour PINK   = {255,  40,  90};
const Colour BLUE   = {  0,   0, 255};
const Colour PURPLE = {110,   0, 200};
const Colour OFF    = {  0,   0,   0};

static void bleWrite(byte *frame, size_t len) {
  if (!chr) return;
  chr->writeValue(frame, len, false);
  delay(80);   // ponytail: this controller drops back-to-back frames.
}

// The "69 96" BJ_LED protocol — https://github.com/8none1/bj_led
static void stripColour(Colour c) {
  byte f[] = {0x69, 0x96, 0x05, 0x02,
              (byte)((uint16_t)c.r * GAIN_R / 255),
              (byte)((uint16_t)c.g * GAIN_G / 255),
              (byte)((uint16_t)c.b * GAIN_B / 255)};
  bleWrite(f, sizeof(f));
}

static void stripPower(bool on) {
  byte on_f[] = {0x69, 0x96, 0x06, 0x01, 0x01};
  byte off_f[] = {0x69, 0x96, 0x02, 0x01, 0x00};
  if (on) bleWrite(on_f, sizeof(on_f));
  else bleWrite(off_f, sizeof(off_f));
}

// Blocks for the scan duration, so it is called from setup() and then only on a
// slow retry timer — never once per polling pass.
static bool bleConnect() {
  BLEScan *scan = BLEDevice::getScan();
  scan->setActiveScan(true);
  Serial.println(F("BLE: scanning 10s..."));
  BLEScanResults *found = scan->start(10, false);

  BLEAddress target((uint8_t *)"\0\0\0\0\0\0");
  bool haveTarget = false;
  for (int i = 0; i < found->getCount(); i++) {
    BLEAdvertisedDevice dev = found->getDevice(i);
    if (dev.getName() == TARGET_NAME) {
      target = dev.getAddress();
      haveTarget = true;
    }
  }
  scan->clearResults();

  if (!haveTarget) {
    Serial.println(F("BLE: strip not found - is the phone app connected?"));
    return false;
  }
  if (!client->connect(target)) {
    Serial.println(F("BLE: connect failed"));
    return false;
  }
  BLERemoteService *svc = client->getService(SVC_UUID);
  chr = svc ? svc->getCharacteristic(CHR_UUID) : nullptr;
  if (!chr) {
    Serial.println(F("BLE: characteristic missing"));
    return false;
  }
  Serial.println(F("BLE: connected"));
  stripPower(true);
  return true;
}

// ------------------------------------------------------------------ audio ---

const byte MP3_RX = 16, MP3_TX = 17;   // ESP32 side: RX2 <- module TX, TX2 -> module RX

// Track numbers on the card, one per lamp state. See TONES/make_tones.sh.
const byte TRACK_STARTUP = 1;   // C5
const byte TRACK_PINK    = 2;   // E5
const byte TRACK_BLUE    = 3;   // G5
const byte TRACK_PURPLE  = 4;   // E5 + G5

// Raw DFPlayer frame. ponytail: no library — this is the whole protocol, and it
// skips the ACK/reset handshake that MP3-TF-16P clones so often fail.
void mp3Cmd(byte cmd, byte paramH, byte paramL) {
  uint16_t sum = 0xFF + 0x06 + cmd + 0x00 + paramH + paramL;
  uint16_t checksum = -sum;           // spec: 0xFFFF - sum + 1
  byte frame[10] = {
    0x7E, 0xFF, 0x06, cmd, 0x00, paramH, paramL,
    (byte)(checksum >> 8), (byte)(checksum & 0xFF), 0xEF
  };
  Serial2.write(frame, sizeof(frame));
  delay(30);                          // clones drop back-to-back frames
}

// Folder addressing (0x0F), not bare "play track N" (0x03) — the latter indexes
// files by the order they were copied to the card, which is not the file name.
void playTrack(byte track) { mp3Cmd(0x0F, 0x01, track); }

// The module answers on its TX line and nothing ever listened. Anything printed
// here proves the serial link works; silence means the module is not talking,
// which is a power or wiring fault, not a missing file. Replies worth knowing:
//   3F = init done, low nibble of param is which media mounted (02 = SD)
//   3A / 3B = media inserted / removed
//   3D = track finished
//   40 = error, param says which (02 = no such file, 01 = card not ready)
//   48 = reply to the "how many files on SD" query
void mp3Drain() {
  static byte buf[10];
  static byte n = 0;
  while (Serial2.available()) {
    byte b = Serial2.read();
    if (n == 0 && b != 0x7E) continue;      // resync on frame start
    buf[n++] = b;
    if (n == 10) {
      Serial.print(F("mp3 <-"));
      for (byte i = 0; i < 10; i++) {
        Serial.print(buf[i] < 0x10 ? F(" 0") : F(" "));
        Serial.print(buf[i], HEX);
      }
      Serial.println();
      n = 0;
    }
  }
}

// ------------------------------------------------------------ combo lookup ---

// Rows = sphere, columns = holder. Matching pair -> own colour; mismatch ->
// purple (pink+blue).
Colour comboColour(byte sphere, byte holder) {
  if (sphere != holder) return PURPLE;
  return sphere == 0 ? PINK : BLUE;
}

// Same table, heard instead of seen. Both mismatch directions share the purple
// chord because they share the purple colour.
byte comboTrack(byte sphere, byte holder) {
  if (sphere != holder) return TRACK_PURPLE;
  return sphere == 0 ? TRACK_PINK : TRACK_BLUE;
}

// ------------------------------------------------------------------ state ---

byte occupant[NUM_HOLDERS];      // sphere index in each holder, or EMPTY
byte misses[NUM_HOLDERS];        // consecutive failed polls, for removal debounce
byte lastChanged = EMPTY;        // holder that most recently gained a sphere

const byte MISS_LIMIT = 3;       // ponytail: ~300ms of silence before "removed".
                                 // Raise it if the strip flickers off under a
                                 // resting sphere; the RF link drops packets.

Colour lastSent = {1, 1, 1};     // deliberately not a real colour, so the first
                                 // refresh always writes
unsigned long lastRetry = 0;
const unsigned long RETRY_MS = 30000;

unsigned long lastStatus = 0;
const unsigned long STATUS_MS = 5000;

// Re-reads the reader registers rather than trusting the boot-time print, so a
// reader that dies mid-run shows up. Also means any serial capture sees the
// state within 5s instead of having to catch the boot.
void printStatus() {
  Serial.print(F("status:"));
  for (byte i = 0; i < NUM_HOLDERS; i++) {
    Serial.print(F("  R"));
    Serial.print(i + 1);
    Serial.print(F(" ver 0x"));
    Serial.print(rfid[i].PCD_ReadRegister(MFRC522::VersionReg), HEX);
    Serial.print(F("/ant 0x"));
    Serial.print(rfid[i].PCD_ReadRegister(MFRC522::TxControlReg), HEX);
  }
  Serial.print(F("  BLE "));
  Serial.print(chr ? F("ok") : F("down"));
  Serial.print(F("  holders"));
  for (byte i = 0; i < NUM_HOLDERS; i++) {
    Serial.print(' ');
    Serial.print((char)('A' + i));
    Serial.print('=');
    Serial.print(occupant[i] == EMPTY ? '-' : (char)('A' + occupant[i]));
  }
  Serial.print(F("  heap "));
  Serial.println(ESP.getFreeHeap());

  // Ask the module how many files it can see. The reply lands in mp3Drain() on a
  // later pass — a heartbeat for the sound module the same way the register
  // reads above are one for the readers. No reply at all = it is not powered or
  // not wired.
  mp3Cmd(0x48, 0x00, 0x00);
}

// ------------------------------------------------------------------- setup ---

#define SELFTEST 1

#if SELFTEST
void selfTest() {
  bool ok = true;
  ok &= comboColour(0, 0).r == PINK.r   && comboTrack(0, 0) == TRACK_PINK;
  ok &= comboColour(1, 1).b == BLUE.b   && comboTrack(1, 1) == TRACK_BLUE;
  ok &= comboColour(0, 1).r == PURPLE.r && comboTrack(0, 1) == TRACK_PURPLE;
  ok &= comboColour(1, 0).r == PURPLE.r && comboTrack(1, 0) == TRACK_PURPLE;
  Serial.println(ok ? F("SELFTEST PASS") : F("SELFTEST FAIL - combo table is wrong"));
}
#endif

void setup() {
  Serial.begin(115200);

  Serial2.begin(9600, SERIAL_8N1, MP3_RX, MP3_TX);
  delay(500);              // module needs time to mount the card before it listens
  mp3Cmd(0x09, 0x00, 0x02);          // select SD
  mp3Cmd(0x06, 0x00, 24);            // volume 0..30
  mp3Cmd(0x48, 0x00, 0x00);          // how many files on SD? the reply is the
  delay(200);                        // proof that the card mounted and the
  mp3Drain();                        // serial link works in both directions

  // Take every NRSTPD out of reset and hold it there BEFORE any init. A rising
  // edge on RST *after* PCD_Init() resets the chips back to defaults, which
  // leaves VersionReg readable but the antenna switched off.
  pinMode(RST_PIN, OUTPUT);
  digitalWrite(RST_PIN, HIGH);
  delay(50);

  SPI.begin();

  // Deselect EVERY reader before initialising any of them. An undriven SS pin
  // floats low, and SS is active-low — so an uninitialised reader sits selected,
  // swallows its neighbour's init traffic, and fights it on MISO.
  for (byte i = 0; i < NUM_HOLDERS; i++) {
    pinMode(SS_PINS[i], OUTPUT);
    digitalWrite(SS_PINS[i], HIGH);
  }

  for (byte i = 0; i < NUM_HOLDERS; i++) {
    rfid[i].PCD_Init();
    delay(50);             // first read straight after init drops a bit

    Serial.print(F("Reader "));
    Serial.print(i + 1);
    Serial.print(F(" version 0x"));
    Serial.print(rfid[i].PCD_ReadRegister(MFRC522::VersionReg), HEX);
    Serial.print(F("  antenna 0x"));
    Serial.println(rfid[i].PCD_ReadRegister(MFRC522::TxControlReg), HEX);

    occupant[i] = EMPTY;
    misses[i] = MISS_LIMIT;
  }

#if SELFTEST
  selfTest();
#endif

  // ponytail: one client, created once. This esp32 core has createClient() and
  // no deleteClient(), so making a fresh one per reconnect leaks it.
  BLEDevice::init("");
  client = BLEDevice::createClient();
  bleConnect();          // failure is survivable — the readers still run

  playTrack(TRACK_STARTUP);
  Serial.println(F("Ready. Place a sphere in a holder."));
}

// -------------------------------------------------------------------- loop ---

// Is a card sitting in the field right now? PICC_IsNewCardPresent() sends REQA,
// which a card that has already been read ignores — so presence needs WUPA. The
// three register writes undo whatever a previous MIFARE session left behind.
bool cardPresent(MFRC522 &reader) {
  byte atqa[2];
  byte size = sizeof(atqa);
  reader.PCD_WriteRegister(MFRC522::TxModeReg, 0x00);
  reader.PCD_WriteRegister(MFRC522::RxModeReg, 0x00);
  reader.PCD_WriteRegister(MFRC522::ModWidthReg, 0x26);
  MFRC522::StatusCode s = reader.PICC_WakeupA(atqa, &size);
  return s == MFRC522::STATUS_OK || s == MFRC522::STATUS_COLLISION;
}

byte sphereFromUid(byte *uid, byte size) {
  if (size != 4) return EMPTY;
  for (byte s = 0; s < NUM_SPHERES; s++) {
    if (memcmp(uid, SPHERE_UIDS[s], 4) == 0) return s;
  }
  return EMPTY;
}

void printHex(byte *buffer, byte bufferSize) {
  for (byte i = 0; i < bufferSize; i++) {
    Serial.print(buffer[i] < 0x10 ? " 0" : " ");
    Serial.print(buffer[i], HEX);
  }
}

// Recompute the strip from current state. Last holder to gain a sphere wins; if
// it has since been emptied, fall back to whatever is still occupied.
void refreshStrip() {
  byte h = lastChanged;
  if (h == EMPTY || occupant[h] == EMPTY) {
    h = EMPTY;
    for (byte i = 0; i < NUM_HOLDERS; i++) if (occupant[i] != EMPTY) h = i;
  }
  Colour c = (h == EMPTY) ? OFF : comboColour(occupant[h], h);

  // A BLE write costs ~80ms of dead loop time. Spend it only on a real change —
  // a tag that flickers out and back must not re-send the same colour.
  if (c.r == lastSent.r && c.g == lastSent.g && c.b == lastSent.b) return;
  lastSent = c;
  stripColour(c);
}

void loop() {
  // Reconnect on a slow timer. Each attempt blocks for the scan duration, so
  // doing it every pass would stall the readers far worse than a dark strip.
  if (client && chr && !client->isConnected()) {
    Serial.println(F("BLE: disconnected"));
    chr = nullptr;
  }
  if (!chr && millis() - lastRetry > RETRY_MS) {
    lastRetry = millis();
    if (bleConnect()) {
      lastSent = {1, 1, 1};   // force the next refresh to re-send
      refreshStrip();
    }
  }

  for (byte i = 0; i < NUM_HOLDERS; i++) {
    byte seen = EMPTY;

    if (cardPresent(rfid[i]) && rfid[i].PICC_ReadCardSerial()) {
      seen = sphereFromUid(rfid[i].uid.uidByte, rfid[i].uid.size);
      if (seen == EMPTY) {
        Serial.print(F("UNKNOWN TAG:"));
        printHex(rfid[i].uid.uidByte, rfid[i].uid.size);
        Serial.println();
      }
      rfid[i].PICC_HaltA();          // halt so the next WUPA is a clean wake
      rfid[i].PCD_StopCrypto1();
      misses[i] = 0;
    } else if (misses[i] < MISS_LIMIT) {
      misses[i]++;
      continue;                      // not enough silence yet to call it removed
    }

    if (seen == occupant[i]) continue;   // nothing changed

    occupant[i] = seen;
    Serial.print(F("Holder "));
    Serial.print((char)('A' + i));
    if (seen == EMPTY) {
      Serial.println(F(": empty"));
    } else {
      lastChanged = i;
      Serial.print(F(": sphere "));
      Serial.println((char)('A' + seen));
      playTrack(comboTrack(seen, i));   // on placement only, not on removal
    }
    refreshStrip();
  }

  mp3Drain();

  if (millis() - lastStatus > STATUS_MS) {
    lastStatus = millis();
    printStatus();
  }

  delay(100);
}
