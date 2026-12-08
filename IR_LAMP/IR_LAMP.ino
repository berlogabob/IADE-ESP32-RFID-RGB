// IR_LAMP — ESP32 impersonates the SG-DL-PMMA lamp's 24-key IR remote.
//
// Two modes, one file. Flip CAPTURE and re-flash.
//   CAPTURE 1 -> point the real remote at the TSOP38238, press every key,
//                copy the printed codes into the table below.
//   CAPTURE 0 -> cycle ON/red/green/blue/white/OFF at the lamp.
//
// Wiring:
//   GPIO 4  --100R-- IR LED anode, cathode -> GND
//   GPIO 14 -------- TSOP38238 OUT   (VS -> 3V3, GND -> GND)
//
// Library: IRremoteESP8266  (arduino-cli lib install IRremoteESP8266)
// Build:   arduino-cli compile --fqbn esp32:esp32:nodemcu-32s IR_LAMP

#include <Arduino.h>

#define CAPTURE 1

const uint16_t PIN_TX = 4;
const uint16_t PIN_RX = 14;

// ponytail: the codes every 24-key RGB remote is *usually* built on. They are a
// first guess so send mode is runnable before the receiver arrives — the whole
// point of CAPTURE mode is to replace them with what this remote actually sends.
const uint32_t IR_ON    = 0xF7C03F;
const uint32_t IR_OFF   = 0xF740BF;
const uint32_t IR_RED   = 0xF720DF;
const uint32_t IR_GREEN = 0xF7A05F;
const uint32_t IR_BLUE  = 0xF7609F;
const uint32_t IR_WHITE = 0xF7E01F;

#if CAPTURE

#include <IRrecv.h>
#include <IRutils.h>

IRrecv irrecv(PIN_RX, 1024, 50, true);
decode_results results;

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nIR_LAMP - CAPTURE mode. Aim the remote at the receiver.");
  Serial.println("Expect: Protocol NEC, 32 bits. Note the Code for every key.\n");
  irrecv.enableIRIn();
}

void loop() {
  if (irrecv.decode(&results)) {
    Serial.println(resultToHumanReadableBasic(&results));
    irrecv.resume();
  }
}

#else

#include <IRsend.h>

IRsend irsend(PIN_TX);

struct Step { const char *name; uint32_t code; };

const Step SEQUENCE[] = {
  {"ON",    IR_ON},
  {"RED",   IR_RED},
  {"GREEN", IR_GREEN},
  {"BLUE",  IR_BLUE},
  {"WHITE", IR_WHITE},
  {"OFF",   IR_OFF},
};

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nIR_LAMP - SEND mode. Aim the IR LED at the lamp's window.");
  irsend.begin();
}

void loop() {
  for (const Step &s : SEQUENCE) {
    Serial.printf("-> %-6s 0x%06X\n", s.name, s.code);
    irsend.sendNEC(s.code);
    delay(2000);  // ponytail: these receivers drop back-to-back frames; 100ms is
                  // the real floor, 2s is just so you can watch it happen.
  }
}

#endif
