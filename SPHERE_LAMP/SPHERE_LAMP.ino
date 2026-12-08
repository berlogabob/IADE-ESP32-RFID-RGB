/*
 * SPHERE_LAMP — 2-sphere cut of "Produto e funcionamento".
 *
 * Two RC522 readers are the holders. Each sphere carries an RFID tag. Placing a
 * sphere in a holder sets the central RGB lamp colour and plays a sound; the
 * matching sphere/holder pair plays the neutral sound.
 *
 *   Sphere A (Pink) in Holder A (Pink) -> lamp PINK   + NEUTRAL
 *   Sphere A (Pink) in Holder B (Blue) -> lamp PURPLE + SOUND A
 *   Sphere B (Blue) in Holder A (Pink) -> lamp PURPLE + SOUND B
 *   Sphere B (Blue) in Holder B (Blue) -> lamp BLUE   + NEUTRAL
 *
 * Wiring: RC522 as in WIRING.md (SCK 18 / MOSI 23 / MISO 19 / RST 0, SS 5 & 21).
 * New: common-cathode RGB LED — common leg to GND, R/G/B to 25/26/27 through
 * ~220R each; MP3-TF-16P on Serial2 —
 * module RX <- 1k <- GPIO17, module TX -> GPIO16, module VCC to the 5V pin.
 * SD card holds /01/001.mp3 .. /01/007.mp3.
 */

#include <SPI.h>
#include <MFRC522.h>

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

// Which physical tag is sphere A vs B is an assumption from the serial log
// order. If the pink sphere lights the lamp blue, swap these two rows — that is
// the entire fix.
const byte SPHERE_UIDS[][4] = {
  {0x43, 0xD4, 0xC0, 0x09},   // sphere A — pink
  {0xD4, 0x83, 0x77, 0xD1},   // sphere B — blue
};
const byte NUM_SPHERES = sizeof(SPHERE_UIDS) / 4;

const byte EMPTY = 255;       // "no sphere in this holder"

// ------------------------------------------------------------------- lamp ---

// Common-cathode LED: common leg on GND, higher duty = brighter.
const byte PIN_R = 25, PIN_G = 26, PIN_B = 27;

// ponytail: eyeballed, not measured. Cheap RGB LEDs are never balanced — green
// and blue usually swamp red, so trim PINK/PURPLE here until they look right.
struct Colour { byte r, g, b; };
const Colour PINK   = {255,  40,  90};
const Colour BLUE   = {  0,   0, 255};
const Colour PURPLE = {110,   0, 200};
const Colour OFF    = {  0,   0,   0};

void lamp(Colour c) {
  ledcWrite(PIN_R, c.r);
  ledcWrite(PIN_G, c.g);
  ledcWrite(PIN_B, c.b);
}

// ------------------------------------------------------------------ audio ---

const byte MP3_RX = 16, MP3_TX = 17;   // ESP32 side: RX2 <- module TX, TX2 -> module RX

const byte TRACK_NEUTRAL = 1;          // /01/001.mp3; sphere N mismatch = track N+1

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

// ------------------------------------------------------------ combo lookup ---

// The 2x2 slice of the spec table. Rows = sphere, columns = holder.
// Matching pair -> own colour; mismatch -> purple (pink+blue).
Colour comboColour(byte sphere, byte holder) {
  if (sphere != holder) return PURPLE;
  return sphere == 0 ? PINK : BLUE;
}

// Neutral when the sphere is home, otherwise that sphere's own sound.
byte comboTrack(byte sphere, byte holder) {
  return sphere == holder ? TRACK_NEUTRAL : (byte)(sphere + 2);
}

// ------------------------------------------------------------------ state ---

byte occupant[NUM_HOLDERS];      // sphere index in each holder, or EMPTY
byte misses[NUM_HOLDERS];        // consecutive failed polls, for removal debounce
byte lastChanged = EMPTY;        // holder that most recently gained a sphere

const byte MISS_LIMIT = 3;       // ponytail: ~300ms of silence before "removed".
                                 // Raise it if the lamp flickers off under a
                                 // resting sphere; the RF link drops packets.

// ------------------------------------------------------------------- setup ---

#define SELFTEST 1

#if SELFTEST
void selfTest() {
  bool ok = true;
  // The four rows of the behaviour table, asserted against the lookup.
  ok &= comboColour(0, 0).r == PINK.r   && comboTrack(0, 0) == TRACK_NEUTRAL;
  ok &= comboColour(1, 1).b == BLUE.b   && comboTrack(1, 1) == TRACK_NEUTRAL;
  ok &= comboColour(0, 1).r == PURPLE.r && comboTrack(0, 1) == 2;   // sound A
  ok &= comboColour(1, 0).r == PURPLE.r && comboTrack(1, 0) == 3;   // sound B
  Serial.println(ok ? F("SELFTEST PASS") : F("SELFTEST FAIL — combo table is wrong"));
}
#endif

void setup() {
  Serial.begin(115200);

  ledcAttach(PIN_R, 5000, 8);
  ledcAttach(PIN_G, 5000, 8);
  ledcAttach(PIN_B, 5000, 8);
  lamp(OFF);

  Serial2.begin(9600, SERIAL_8N1, MP3_RX, MP3_TX);
  delay(500);              // module needs time to mount the card before it listens
  mp3Cmd(0x09, 0x00, 0x02);          // select SD
  mp3Cmd(0x06, 0x00, 24);            // volume 0..30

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

  playTrack(TRACK_NEUTRAL);          // "som de quando começa a experiência"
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

// Recompute the lamp from current state. Last holder to gain a sphere wins; if
// it has since been emptied, fall back to whatever is still occupied.
void refreshLamp() {
  byte h = lastChanged;
  if (h == EMPTY || occupant[h] == EMPTY) {
    h = EMPTY;
    for (byte i = 0; i < NUM_HOLDERS; i++) if (occupant[i] != EMPTY) h = i;
  }
  lamp(h == EMPTY ? OFF : comboColour(occupant[h], h));
}

void loop() {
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
      playTrack(comboTrack(seen, i));
    }
    refreshLamp();
  }

  delay(100);
}
