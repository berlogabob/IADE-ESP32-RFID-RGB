// LED_BLE — ESP32 drives the BJ-5VRGB LED strip controller over Bluetooth LE.
//
// Verified on hardware 2026-07-31:
//   Name BJ_LED_M, be:30:fb:00:38:36, mfr data "ELKBJH30V008"
//   SVC 0000eea0 -> CHR 0000ee01 [write-nr][notify]
//                   CHR 0000ee02 [write][write-nr]  <- the one that works
//   Protocol: the "69 96" BJ_LED family, https://github.com/8none1/bj_led
//   ELK-BLEDOM / Triones / Mohuan formats were probed first and all ignored.
//
// The phone app must be DISCONNECTED — one connection at a time.
//
// Build: arduino-cli compile --fqbn esp32:esp32:nodemcu-32s LED_BLE

#include <Arduino.h>
#include <BLEDevice.h>

const char *TARGET_NAME = "BJ_LED_M";
const char *SVC_UUID = "0000eea0-0000-1000-8000-00805f9b34fb";
const char *CHR_UUID = "0000ee02-0000-1000-8000-00805f9b34fb";

BLEClient *client = nullptr;
BLERemoteCharacteristic *chr = nullptr;

static void write(uint8_t *frame, size_t len) {
  if (!chr) return;
  chr->writeValue(frame, len, false);
  delay(80);  // ponytail: this controller drops back-to-back frames.
}

// White balance. The green die in this strip is brighter per unit drive than red
// and blue, so 255/255/255 reads green. Tune GAIN_G by eye until white is
// neutral: lower = less green. Colours are specified as ideal RGB everywhere
// else; this is the only place the physical strip is compensated for.
const uint8_t GAIN_R = 255, GAIN_G = 110, GAIN_B = 255;

static void colour(uint8_t r, uint8_t g, uint8_t b) {
  r = (uint16_t(r) * GAIN_R) / 255;
  g = (uint16_t(g) * GAIN_G) / 255;
  b = (uint16_t(b) * GAIN_B) / 255;
  uint8_t f[] = {0x69, 0x96, 0x05, 0x02, r, g, b};
  write(f, sizeof(f));
}

static void power(bool on) {
  uint8_t on_f[] = {0x69, 0x96, 0x06, 0x01, 0x01};
  uint8_t off_f[] = {0x69, 0x96, 0x02, 0x01, 0x00};
  if (on) write(on_f, sizeof(on_f));
  else write(off_f, sizeof(off_f));
}

// Scans, connects, resolves the write characteristic. Called from loop() rather
// than setup() so it retries forever and so you can open the serial monitor at
// any time instead of racing the boot.
static void discover() {
  BLEScan *scan = BLEDevice::getScan();
  scan->setActiveScan(true);
  Serial.println("scanning 10s...");
  BLEScanResults *found = scan->start(10, false);

  BLEAddress target((uint8_t *)"\0\0\0\0\0\0");
  bool haveTarget = false;
  for (int i = 0; i < found->getCount(); i++) {
    BLEAdvertisedDevice dev = found->getDevice(i);
    if (dev.getName() == TARGET_NAME) {
      Serial.printf("  found %s\n", dev.toString().c_str());
      target = dev.getAddress();
      haveTarget = true;
    }
  }
  scan->clearResults();

  if (!haveTarget) {
    Serial.println("target not found - is the phone app still connected?");
    return;
  }

  client = BLEDevice::createClient();
  if (!client->connect(target)) {
    Serial.println("connect failed");
    return;
  }
  BLERemoteService *svc = client->getService(SVC_UUID);
  if (!svc) {
    Serial.printf("service %s missing\n", SVC_UUID);
    return;
  }
  chr = svc->getCharacteristic(CHR_UUID);
  if (!chr) {
    Serial.printf("characteristic %s missing\n", CHR_UUID);
    return;
  }
  Serial.println("connected");
  power(true);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nLED_BLE");
  BLEDevice::init("");
}

void loop() {
  // A dropped link leaves chr looking valid while every write goes nowhere.
  if (client && chr && !client->isConnected()) {
    Serial.println("disconnected");
    chr = nullptr;
  }
  if (!chr) {
    discover();
    delay(3000);
    return;
  }

  struct { const char *name; uint8_t r, g, b; } steps[] = {
    {"RED", 255, 0, 0}, {"GREEN", 0, 255, 0}, {"BLUE", 0, 0, 255}, {"WHITE", 255, 255, 255},
  };
  for (auto &s : steps) {
    Serial.printf("-> %s\n", s.name);
    colour(s.r, s.g, s.b);
    delay(2000);
  }
  // ponytail: black, not power(false) — cycling the power makes the controller
  // restore its previous colour on the way back up, which flashes white for a
  // frame. power() is still there for when the lamp should really be off.
  Serial.println("-> OFF");
  colour(0, 0, 0);
  delay(2000);
}
