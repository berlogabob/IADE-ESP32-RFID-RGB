/*
 * MP3_TEST — is the MP3-TF-16P alive, and is UART2 reaching it?
 *
 * Standalone: no RFID, no BLE. Flashes in seconds and the serial output is only
 * about the sound module.
 *
 * Wiring: module VCC to its OWN 5V supply, module GND to that supply AND to
 * ESP32 GND. GPIO17 -> 1k -> module RX. GPIO16 <- module TX.
 *
 * LOOPBACK 1 is the decisive test: pull BOTH wires off the module and jumper
 * GPIO16 straight to GPIO17. If the sketch reports LOOPBACK OK, the ESP32's
 * UART2 and both pins are fine and the fault is the module, its power, or the
 * two wires. If it fails, stop looking at the module.
 *
 * Build: arduino-cli compile --fqbn esp32:esp32:nodemcu-32s MP3_TEST
 */

#include <Arduino.h>

#define LOOPBACK 0

const byte MP3_RX = 16, MP3_TX = 17;   // ESP32 receives on 16, transmits on 17

void mp3Cmd(byte cmd, byte paramH, byte paramL) {
  uint16_t sum = 0xFF + 0x06 + cmd + 0x00 + paramH + paramL;
  uint16_t checksum = -sum;
  byte frame[10] = {
    0x7E, 0xFF, 0x06, cmd, 0x00, paramH, paramL,
    (byte)(checksum >> 8), (byte)(checksum & 0xFF), 0xEF
  };
  Serial2.write(frame, sizeof(frame));
  delay(30);
}

// Raw, not frame-synced — garbage bytes are themselves a clue (wrong baud, a
// floating line picking up noise), and frame syncing would hide them.
void drain(const char *tag) {
  if (!Serial2.available()) return;
  Serial.print(tag);
  while (Serial2.available()) {
    byte b = Serial2.read();
    Serial.print(b < 0x10 ? " 0" : " ");
    Serial.print(b, HEX);
    delay(2);
  }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println(F("\nMP3_TEST"));

  Serial2.begin(9600, SERIAL_8N1, MP3_RX, MP3_TX);
  delay(100);

#if LOOPBACK
  while (Serial2.available()) Serial2.read();
  const char *probe = "LOOPBACK";
  Serial2.print(probe);
  delay(100);
  String got = "";
  while (Serial2.available()) got += (char)Serial2.read();
  Serial.print(F("sent 'LOOPBACK', got '"));
  Serial.print(got);
  Serial.println(got == probe ? F("'  -> LOOPBACK OK, UART2 and pins 16/17 are fine")
                              : F("'  -> LOOPBACK FAIL, the fault is on the ESP32 side"));
  return;
#endif

  delay(2000);              // the module will not listen until the card mounts
  drain("boot   <-");       // an unsolicited 3F frame here means it booted fine

  mp3Cmd(0x09, 0x00, 0x02); // select SD
  delay(200);
  drain("selSD  <-");

  mp3Cmd(0x06, 0x00, 24);   // volume 0..30
  delay(200);
  drain("vol    <-");

  mp3Cmd(0x48, 0x00, 0x00); // how many files on SD
  delay(300);
  drain("query  <-");
}

void loop() {
#if LOOPBACK
  return;
#endif
  // Try both addressing modes. If the folder version is silent but the flat one
  // plays, the card layout is wrong rather than the module.
  for (byte t = 1; t <= 4; t++) {
    Serial.print(F("play /01/00"));
    Serial.print(t);
    Serial.println(F(".mp3  (folder mode 0x0F)"));
    mp3Cmd(0x0F, 0x01, t);
    delay(2500);
    drain("       <-");
  }

  Serial.println(F("play track 1 (flat mode 0x03, ignores folders)"));
  mp3Cmd(0x03, 0x00, 1);
  delay(2500);
  drain("       <-");
  Serial.println();
}
