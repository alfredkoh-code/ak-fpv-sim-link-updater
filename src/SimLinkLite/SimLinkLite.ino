/*
 * AK FPV SIMLINK - FULL 16CH FIXED VERSION
 * CH1-4  = AXES (INVERTED)
 * CH5-16 = SWITCHES (TRUE DIGITAL)
 * LQ LED 60–100
 * BIND BUTTON PURPLE HOLD
 * JOY.CPL NAME FIXED
 */

#include <HardwareSerial.h>
#include "USB.h"
#include "USBHIDGamepad.h"
#include <Adafruit_NeoPixel.h>
#include <math.h>

#define FW_VERSION "1.5.1"

// =====================================================
// USB IDENTITY (JOY.CPL FIX)
// =====================================================
USBHIDGamepad Gamepad;
HardwareSerial CrsfSerial(1);

void setupUSBIdentity() {
  USB.VID(0x303A);
  USB.PID(0x4002);
  USB.productName("AK FPV SIMLINK v1.5.1");
  USB.manufacturerName("AK FPV");
}

// =====================================================
// LED
// =====================================================
#define RGB_PIN 48
#define NUMPIXELS 1
Adafruit_NeoPixel pixel(NUMPIXELS, RGB_PIN, NEO_GRB + NEO_KHZ800);

// =====================================================
// PINS
// =====================================================
const int BUTTON_PIN = 6;
const int RX_POWER_PIN = 5;

// =====================================================
// LINK QUALITY
// =====================================================
uint8_t linkQuality = 0;
// =====================================================
// Smoothed LQ for stable LED color
// =====================================================
float filteredLQ = 100.0f;
unsigned long lastPacketTime = 0;
bool receiverConnected = false;
unsigned long linkStartTime = 0;

// =====================================================
// BIND STATE
// =====================================================
unsigned long pressStart = 0;
bool buttonActive = false;
bool buttonOverrideLED = false;

// =====================================================
// CRSF
// =====================================================
#define CRSF_BAUD 420000
#define CRSF_RX_PIN 4
#define CRSF_TX_PIN 3

static const uint8_t CRSF_ADDR_RADIO = 0xC8;
static const uint8_t CRSF_ADDR_FLIGHTCTRL = 0xEA;
static const uint8_t CRSF_ADDR_BROADCAST = 0xEE;

static const uint8_t CRSF_TYPE_RC_CHANNELS_PACKED = 0x16;

// =====================================================
// PARSER
// =====================================================
enum CrsfState {
  WAIT_ADDR,
  WAIT_LEN,
  WAIT_DATA
};

CrsfState state = WAIT_ADDR;

uint8_t addr = 0;
uint8_t len = 0;
uint8_t buf[64];
uint8_t idx = 0;
uint8_t expected = 0;

// =====================================================
// CRC
// =====================================================
uint8_t crsfCrc8(const uint8_t *data, uint8_t len) {
  uint8_t crc = 0;
  while (len--) {
    crc ^= *data++;
    for (int i = 0; i < 8; i++) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0xD5 : (crc << 1);
    }
  }
  return crc;
}

// =====================================================
// RC DECODE
// =====================================================
void crsfDecodeRcChannels(const uint8_t *payload, uint16_t *ch) {

  for (int i = 0; i < 16; i++) {

    uint16_t bitIndex = i * 11;
    uint16_t byteIndex = bitIndex / 8;
    uint8_t shift = bitIndex % 8;

    uint32_t val =
      payload[byteIndex] | (payload[byteIndex + 1] << 8) | (payload[byteIndex + 2] << 16);

    ch[i] = (val >> shift) & 0x7FF;
  }
}

// =====================================================
// AXIS (INVERTED)
// =====================================================
int8_t mapAxis(int16_t v) {
  int16_t centered = v - 1024;
  return (-(centered)) / 8;
}

// =====================================================
// LQ LED (SMOOTH ALARM BREATHING)
// =====================================================
// =====================================================
// LQ LED (SMOOTH COLOR TRANSITION)
// Green (100)
// Yellow (~60)
// Orange -> Red (0)
// =====================================================
void setLQColor(uint8_t lq) {
  if (lq > 100) lq = 100;

  // =====================================================
  // Smooth LQ changes
  // Higher value = slower response
  // =====================================================
  filteredLQ = filteredLQ * 0.90f + lq * 0.10f;

  uint8_t r;
  uint8_t g;

  // =====================================================
  // 0 - 60 : RED -> ORANGE/YELLOW
  // =====================================================
  if (filteredLQ <= 60) {
    r = 255;

    // 0 = red
    // 60 = yellow
    g = map((int)filteredLQ, 0, 60, 0, 255);
  }

  // =====================================================
  // 60 - 100 : YELLOW -> GREEN
  // =====================================================
  else {
    r = map((int)filteredLQ, 60, 100, 255, 0);

    g = 255;
  }

  pixel.setPixelColor(0, pixel.Color(r, g, 0));
  pixel.show();
}


// =====================================================
// FRAME HANDLER
// =====================================================
void handleFrame(uint8_t addr, const uint8_t *frame, uint8_t length) {

  if (linkStartTime == 0) linkStartTime = millis();
  if (millis() - linkStartTime < 2000) return;

  if (length < 2) return;

  uint8_t type = frame[0];
  uint8_t payloadLen = length - 2;

  // ---------------- RC CHANNELS ----------------
  if (type == CRSF_TYPE_RC_CHANNELS_PACKED && payloadLen == 22) {

    lastPacketTime = millis();
    receiverConnected = true;

    uint16_t ch[16];
    crsfDecodeRcChannels(&frame[1], ch);

    // ================= AXES (CH1–CH4) =================
    int8_t x = mapAxis(ch[0]);
    int8_t y = mapAxis(ch[1]);
    int8_t z = mapAxis(ch[2]);
    int8_t rz = mapAxis(ch[3]);

    // ================= SWITCHES (CH5–CH16) =================
    uint32_t buttons = 0;

    for (int i = 4; i < 16; i++) {
      if (ch[i] > 1500) {
        buttons |= (1UL << (i - 4));  // 12 switches
      }
    }

    Gamepad.send(
      x, y, z, rz,
      0, 0,
      8,
      buttons);
  }

  // ---------------- LQ ----------------
  if (type == 0x14 || type == 0x03) {

    lastPacketTime = millis();
    receiverConnected = true;

    if (payloadLen >= 4) {
      uint8_t lq = frame[3];
      if (lq > 100) lq = 100;
      linkQuality = lq;
    }
  }
}

// =====================================================
// PARSER
// =====================================================
void processByte(uint8_t b) {

  switch (state) {

    case WAIT_ADDR:
      if (b == CRSF_ADDR_RADIO || b == CRSF_ADDR_FLIGHTCTRL || b == CRSF_ADDR_BROADCAST) {
        addr = b;
        state = WAIT_LEN;
      }
      break;

    case WAIT_LEN:
      len = b;
      idx = 0;
      expected = len;
      state = WAIT_DATA;
      break;

    case WAIT_DATA:
      if (idx < sizeof(buf)) {
        buf[idx++] = b;
      }

      if (idx >= expected) {

        uint8_t c1 = crsfCrc8(buf, expected - 1);
        uint8_t c2 = buf[expected - 1];

        if (c1 == c2) {
          handleFrame(addr, buf, expected);
        }

        state = WAIT_ADDR;
      }
      break;
  }
}

// =====================================================
// SETUP
// =====================================================
void setup() {

  Serial.begin(115200);
  Serial.println();
  Serial.println("AK FPV SimLink");
  Serial.print("VERSION:");
  Serial.println(FW_VERSION);

  setupUSBIdentity();

  CrsfSerial.begin(CRSF_BAUD, SERIAL_8N1, CRSF_RX_PIN, CRSF_TX_PIN);

  USB.begin();
  Gamepad.begin();

  pixel.begin();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(RX_POWER_PIN, OUTPUT);
  digitalWrite(RX_POWER_PIN, HIGH);
}


// =====================================================
// Vesion Command
// =====================================================
void handleSerialCommands() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd == "VERSION?") {
      Serial.print("VERSION:");
      Serial.println(FW_VERSION);
    }
  }
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  handleSerialCommands();

  while (CrsfSerial.available()) {
    processByte(CrsfSerial.read());
  }

  if (millis() - lastPacketTime > 1000) {
    receiverConnected = false;
  }

  // ---------------- LED ----------------
  if (!buttonOverrideLED) {

    if (!receiverConnected) {
      pixel.setPixelColor(0, pixel.Color(255, 0, 0));
      pixel.show();
    } else {
      setLQColor(linkQuality);
    }
  }

  // ---------------- BIND BUTTON ----------------
  if (digitalRead(BUTTON_PIN) == LOW) {

    if (!buttonActive) {
      pressStart = millis();
      buttonActive = true;
      buttonOverrideLED = true;
    }

    int held = millis() - pressStart;

    if (held < 3000) {
      int brightness = map(held, 0, 3000, 0, 255);
      pixel.setPixelColor(0, pixel.Color(brightness, 0, brightness));
      pixel.show();
    }

    if (held >= 3000) {

      for (int i = 0; i < 3; i++) {
        pixel.setPixelColor(0, pixel.Color(255, 0, 255));
        pixel.show();
        delay(100);

        pixel.setPixelColor(0, pixel.Color(0, 0, 0));
        pixel.show();
        delay(100);
      }

      for (int i = 0; i < 4; i++) {
        digitalWrite(RX_POWER_PIN, LOW);
        delay(200);
        digitalWrite(RX_POWER_PIN, HIGH);
        delay(200);
      }

      buttonActive = false;
      buttonOverrideLED = false;

      while (digitalRead(BUTTON_PIN) == LOW) {
        delay(10);
      }
    }

  } else {
    buttonActive = false;
    buttonOverrideLED = false;
  }

  delay(5);
}