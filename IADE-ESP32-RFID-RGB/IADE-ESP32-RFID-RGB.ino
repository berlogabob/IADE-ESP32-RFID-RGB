/*
 * --------------------------------------------------------------------------------------------------------------------
 * Example sketch/program showing how to read new NUID from a PICC to serial.
 * --------------------------------------------------------------------------------------------------------------------
 * This is a MFRC522 library example; for further details and other examples see: https://github.com/miguelbalboa/rfid
 * 
 * Example sketch/program showing how to the read data from a PICC (that is: a RFID Tag or Card) using a MFRC522 based RFID
 * Reader on the Arduino SPI interface.
 * 
 * When the Arduino and the MFRC522 module are connected (see the pin layout below), load this sketch into Arduino IDE
 * then verify/compile and upload it. To see the output: use Tools, Serial Monitor of the IDE (hit Ctrl+Shft+M). When
 * you present a PICC (that is: a RFID Tag or Card) at reading distance of the MFRC522 Reader/PCD, the serial output
 * will show the type, and the NUID if a new card has been detected. Note: you may see "Timeout in communication" messages
 * when removing the PICC from reading distance too early.
 * 
 * @license Released into the public domain.
 * 
 * Typical pin layout used:
 * -----------------------------------------------------------------------------------------
 *             MFRC522      Arduino       Arduino   Arduino    Arduino          Arduino
 *             Reader/PCD   Uno/101       Mega      Nano v3    Leonardo/Micro   Pro Micro
 * Signal      Pin          Pin           Pin       Pin        Pin              Pin
 * -----------------------------------------------------------------------------------------
 * RST/Reset   RST          9             5         D9         RESET/ICSP-5     RST
 * SPI SS      SDA(SS)      10            53        D10        10               10
 * SPI MOSI    MOSI         11 / ICSP-4   51        D11        ICSP-4           16
 * SPI MISO    MISO         12 / ICSP-1   50        D12        ICSP-1           14
 * SPI SCK     SCK          13 / ICSP-3   52        D13        ICSP-3           15
 *
 * More pin layouts for other boards can be found here: https://github.com/miguelbalboa/rfid#pin-layout
 */

#include <SPI.h>

#include <MFRC522.h>

#define RST_PIN 0                   // shared reset for all readers

const byte SS_PINS[] = {5, 21};     // one SS/CS pin per reader; add pins here to scale
const byte NUM_READERS = sizeof(SS_PINS);

MFRC522 rfid[NUM_READERS] = {       // one MFRC522 instance per reader
  // ponytail: UNUSED_PIN = we drive the shared RST ourselves in setup(). Letting
  // the library own a *shared* reset line makes each PCD_Init() re-float it.
  MFRC522(SS_PINS[0], MFRC522::UNUSED_PIN),
  MFRC522(SS_PINS[1], MFRC522::UNUSED_PIN),
};

void setup() {
  Serial.begin(115200);   // ESP32 + Arduino IDE Serial Monitor default
  // Take every NRSTPD out of reset and hold it there BEFORE any init. Order
  // matters: a rising edge on RST *after* PCD_Init() hard-resets the chips back
  // to defaults, which leaves VersionReg readable but the antenna switched off.
  pinMode(RST_PIN, OUTPUT);
  digitalWrite(RST_PIN, HIGH);
  delay(50);

  SPI.begin(); // Init SPI bus (shared by all readers)

  // Deselect EVERY reader before initialising any of them. Until a SS pin is
  // driven, it floats — and a floating (low) SS leaves that reader selected, so
  // it receives the other reader's init traffic and fights it on MISO. This is
  // the standard requirement for any shared SPI bus.
  for (byte i = 0; i < NUM_READERS; i++) {
    pinMode(SS_PINS[i], OUTPUT);
    digitalWrite(SS_PINS[i], HIGH);
  }

  for (byte i = 0; i < NUM_READERS; i++) {
    rfid[i].PCD_Init(); // Init each MFRC522 (soft reset over SPI)
    delay(50);          // ponytail: first read straight after init drops a bit

    // version proves the reader is on the bus, TxControlReg proves the antenna
    // is actually radiating. 0x92 + 0x83 = healthy; 0x80 = antenna off, which
    // on this chip means the RF driver could not power up (check the 3V3 rail).
    Serial.print(F("Reader "));
    Serial.print(i + 1);
    Serial.print(F(" version 0x"));
    Serial.print(rfid[i].PCD_ReadRegister(MFRC522::VersionReg), HEX);
    Serial.print(F("  antenna 0x"));
    Serial.println(rfid[i].PCD_ReadRegister(MFRC522::TxControlReg), HEX);
  }

  Serial.println(F("Scanning MIFARE Classic NUID on all readers."));
}

void loop() {
  // Poll every reader each pass. continue (not return) so one idle reader
  // never blocks the others.
  for (byte i = 0; i < NUM_READERS; i++) {
    if ( ! rfid[i].PICC_IsNewCardPresent())
      continue;
    if ( ! rfid[i].PICC_ReadCardSerial())
      continue;

    Serial.print(F("Reader "));
    Serial.print(i + 1);
    Serial.print(F(": "));
    printHex(rfid[i].uid.uidByte, rfid[i].uid.size);
    Serial.println();

    rfid[i].PICC_HaltA();       // Halt PICC
    rfid[i].PCD_StopCrypto1();  // Stop encryption on PCD
  }
  // ponytail: reprints on every tap; add per-reader UID dedup only if serial spam annoys
}


/**
 * Helper routine to dump a byte array as hex values to Serial. 
 */
void printHex(byte *buffer, byte bufferSize) {
  for (byte i = 0; i < bufferSize; i++) {
    Serial.print(buffer[i] < 0x10 ? " 0" : " ");
    Serial.print(buffer[i], HEX);
  }
}

/**
 * Helper routine to dump a byte array as dec values to Serial.
 */
void printDec(byte *buffer, byte bufferSize) {
  for (byte i = 0; i < bufferSize; i++) {
    Serial.print(' ');
    Serial.print(buffer[i], DEC);
  }
}
