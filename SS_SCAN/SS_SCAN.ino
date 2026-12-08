/*
 * One-shot diagnostic: find which GPIO an RC522's SDA/SS line is actually on.
 *
 * Walks every free header pin, uses it as a chip select, and reports any that
 * answer with a valid MFRC522 version byte. Delete this sketch once the wiring
 * question is settled — it is not part of the build.
 */

#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN 0   // shared reset, held HIGH the whole time

// Free header pins only. Deliberately excluded: 0 (RST), 18/19/23 (SPI bus),
// 1/3 (UART — driving these kills Serial), 6-11 (flash), 34/35/36/39
// (input-only, cannot be chip selects). 5 is the positive control: it MUST
// answer, or the scan itself is broken and its silence proves nothing.
const byte CANDIDATES[] = {5, 2, 4, 12, 13, 14, 15, 16, 17, 21, 22, 25, 26, 27, 32, 33};

bool validVersion(byte v) {
  return v == 0x91 || v == 0x92 || v == 0x12 || v == 0x88;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  // Hold every NRSTPD out of reset before any init (proven fix — a rising edge
  // on RST after PCD_Init() resets the chips back to defaults).
  pinMode(RST_PIN, OUTPUT);
  digitalWrite(RST_PIN, HIGH);
  delay(50);

  SPI.begin();

  Serial.println(F("--- SS pin scan ---"));
  byte found = 0;

  for (byte i = 0; i < sizeof(CANDIDATES); i++) {
    byte pin = CANDIDATES[i];
    MFRC522 probe(pin, MFRC522::UNUSED_PIN);
    probe.PCD_Init();
    delay(50);   // first read straight after init drops a bit
    byte version = probe.PCD_ReadRegister(MFRC522::VersionReg);

    Serial.print(F("GPIO "));
    Serial.print(pin);
    Serial.print(F(" -> 0x"));
    Serial.print(version, HEX);
    if (validVersion(version)) {
      Serial.println(F("   <== READER FOUND"));
      found++;
    } else {
      Serial.println();
    }
    // Park the pin high so a found reader stops driving MISO for the next probe.
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
  }

  Serial.print(F("--- readers found: "));
  Serial.print(found);
  Serial.println(F(" (expect 2; GPIO 5 is the control) ---"));
}

void loop() {}
