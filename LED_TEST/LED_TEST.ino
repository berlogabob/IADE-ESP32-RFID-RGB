/*
 * LED_TEST — which header pin is the LED actually on?
 *
 * The LED itself is proven good: common leg to GND, +V on a colour leg lights
 * the right colour. So if driving GPIO 25/26/27 does nothing, the wires are not
 * on the pins we think. This walks every safe output GPIO, holds it HIGH, and
 * announces it — watch the LED and note which step lights it.
 *
 * Leave all three colour legs connected. When the sweep reaches the pin a leg
 * is really on, that colour lights.
 *
 * Wiring: LED common -> ESP32 GND (same ground as the board, not a bench supply
 * ground), R/G/B legs -> three GPIOs through ~220R each.
 *
 * Excluded from the sweep: 0/5/18/19/21/23 (RC522 bus and reset — driving them
 * would disturb the readers), 1/3 (UART, kills Serial), 6-11 (flash),
 * 34/35/36/39 (input-only, cannot drive anything).
 *
 * Delete this sketch once the pins are settled.
 */

const byte CANDIDATES[] = {25, 26, 27, 2, 4, 12, 13, 14, 15, 16, 17, 22, 32, 33};
const byte NUM = sizeof(CANDIDATES);

void allLow() {
  for (byte i = 0; i < NUM; i++) digitalWrite(CANDIDATES[i], LOW);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  for (byte i = 0; i < NUM; i++) pinMode(CANDIDATES[i], OUTPUT);
  allLow();
  Serial.println(F("\n--- GPIO sweep: watch for the LED ---"));
}

void loop() {
  for (byte i = 0; i < NUM; i++) {
    allLow();                       // exactly one pin HIGH at a time
    digitalWrite(CANDIDATES[i], HIGH);
    Serial.print(F("GPIO "));
    Serial.print(CANDIDATES[i]);
    Serial.println(F("  HIGH"));
    delay(1500);                    // long enough to look up from the screen
  }

  allLow();
  Serial.println(F("--- sweep done, all LOW (expect DARK) ---\n"));
  delay(2500);
}
