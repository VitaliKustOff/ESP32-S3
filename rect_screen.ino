// Working screen preview for the rectification controller.
// ESP32-S3 + 2.8" ILI9341 (raw SPI, no display library) - the same wiring and init as the verified raw test.
// Draws the whole 240x320 screen into RAM and sends it to the display in one go.
//
// Wiring (display -> ESP32-S3):
//   VCC -> 5V (jumper J1 open)   GND -> GND   LED -> 3V3
//   CS -> GPIO10   RESET -> GPIO14   DC -> GPIO9   SDI(MOSI) -> GPIO11   SCK -> GPIO12   SDO(MISO) -> GPIO13
#include <Arduino.h>
#include <SPI.h>
#include "esp_heap_caps.h"
#include "gfx.h"
#include "screen.h"

#define PIN_SCK   12
#define PIN_MISO  13
#define PIN_MOSI  11
#define PIN_CS    10
#define PIN_DC     9
#define PIN_RST   14

#define WRITE_HZ  10000000   // proven value; try 20000000 or 40000000 for a faster refresh
#define READ_HZ   4000000
#define FLIP      0          // 1 = rotate the picture by 180 degrees
#define LIVE_DEMO 1          // 1 = numbers and the clock change every second, 0 = draw once

static uint16_t *fb = nullptr;
static gfx::Canvas cv = {240, 320, nullptr};

// ---------------- low level display access (same as the working raw test) ----------------
static void cmd(uint8_t c) {
  SPI.beginTransaction(SPISettings(WRITE_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_DC, LOW);
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(c);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}

static void data(const uint8_t *d, size_t n) {
  SPI.beginTransaction(SPISettings(WRITE_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_DC, HIGH);
  digitalWrite(PIN_CS, LOW);
  SPI.writeBytes(d, n);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}

static void cmdData(uint8_t c, const uint8_t *d, size_t n) {
  cmd(c);
  if (n) data(d, n);
}

static uint32_t readCmd(uint8_t c, uint8_t n) {
  SPI.beginTransaction(SPISettings(READ_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_DC, LOW);
  digitalWrite(PIN_CS, LOW);
  SPI.transfer(c);
  digitalWrite(PIN_DC, HIGH);
  SPI.transfer(0);
  uint32_t v = 0;
  for (uint8_t i = 0; i < n; i++) v = (v << 8) | SPI.transfer(0);
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
  return v;
}

static void initPanel() {
  digitalWrite(PIN_RST, HIGH); delay(10);
  digitalWrite(PIN_RST, LOW);  delay(20);
  digitalWrite(PIN_RST, HIGH); delay(150);
  cmd(0x01); delay(150);
  { const uint8_t d[] = {0x03, 0x80, 0x02};              cmdData(0xEF, d, sizeof(d)); }
  { const uint8_t d[] = {0x00, 0xC1, 0x30};              cmdData(0xCF, d, sizeof(d)); }
  { const uint8_t d[] = {0x64, 0x03, 0x12, 0x81};        cmdData(0xED, d, sizeof(d)); }
  { const uint8_t d[] = {0x85, 0x00, 0x78};              cmdData(0xE8, d, sizeof(d)); }
  { const uint8_t d[] = {0x39, 0x2C, 0x00, 0x34, 0x02};  cmdData(0xCB, d, sizeof(d)); }
  { const uint8_t d[] = {0x20};                          cmdData(0xF7, d, sizeof(d)); }
  { const uint8_t d[] = {0x00, 0x00};                    cmdData(0xEA, d, sizeof(d)); }
  { const uint8_t d[] = {0x23};                          cmdData(0xC0, d, sizeof(d)); }
  { const uint8_t d[] = {0x10};                          cmdData(0xC1, d, sizeof(d)); }
  { const uint8_t d[] = {0x3E, 0x28};                    cmdData(0xC5, d, sizeof(d)); }
  { const uint8_t d[] = {0x86};                          cmdData(0xC7, d, sizeof(d)); }
  { const uint8_t d[] = {(uint8_t)(FLIP ? 0x88 : 0x48)}; cmdData(0x36, d, sizeof(d)); }
  { const uint8_t d[] = {0x55};                          cmdData(0x3A, d, sizeof(d)); }
  { const uint8_t d[] = {0x00, 0x18};                    cmdData(0xB1, d, sizeof(d)); }
  { const uint8_t d[] = {0x08, 0x82, 0x27};              cmdData(0xB6, d, sizeof(d)); }
  { const uint8_t d[] = {0x00};                          cmdData(0xF2, d, sizeof(d)); }
  { const uint8_t d[] = {0x01};                          cmdData(0x26, d, sizeof(d)); }
  { const uint8_t d[] = {0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00};
    cmdData(0xE0, d, sizeof(d)); }
  { const uint8_t d[] = {0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F};
    cmdData(0xE1, d, sizeof(d)); }
  cmd(0x11); delay(150);
  cmd(0x29); delay(30);
}

// Sends the whole framebuffer (RGB565, high byte first) to the display.
static void pushFrame() {
  const uint8_t ca[] = {0x00, 0x00, 0x00, 0xEF};
  const uint8_t pa[] = {0x00, 0x00, 0x01, 0x3F};
  cmdData(0x2A, ca, 4);
  cmdData(0x2B, pa, 4);
  cmd(0x2C);
  static uint8_t buf[240 * 2 * 8];                       // 8 rows per transfer
  SPI.beginTransaction(SPISettings(WRITE_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_DC, HIGH);
  digitalWrite(PIN_CS, LOW);
  for (int y = 0; y < 320; y += 8) {
    const uint16_t *src = fb + y * 240;
    for (int i = 0; i < 240 * 8; i++) { buf[2 * i] = src[i] >> 8; buf[2 * i + 1] = src[i] & 0xFF; }
    SPI.writeBytes(buf, sizeof(buf));
  }
  digitalWrite(PIN_CS, HIGH);
  SPI.endTransaction();
}

// ---------------- demo values ----------------
static void demoValues(ui::Vals &v, uint32_t t) {
  v.runSec = 2 * 3600 + 41 * 60 + 15 + t;
  v.stageSec = 42 * 60 + 10 + t;
  v.col = 78.34f + 0.08f * sinf(t * 0.4f);
  v.defl = 78.20f + 0.05f * sinf(t * 0.3f + 1.0f);
  v.cube = 91.4f + fmodf(t * 0.02f, 3.0f);
  v.ambHpa = 1010.7f + 0.3f * sinf(t * 0.1f);
  v.ambMm = v.ambHpa * 0.750062f;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\nrect_screen start");

  fb = (uint16_t *)heap_caps_malloc(240 * 320 * 2, MALLOC_CAP_8BIT);
  if (!fb) fb = (uint16_t *)heap_caps_malloc(240 * 320 * 2, MALLOC_CAP_SPIRAM);
  if (!fb) { Serial.println("ERROR: no memory for the frame buffer"); while (true) delay(1000); }
  cv.fb = fb;

  pinMode(PIN_CS, OUTPUT);  digitalWrite(PIN_CS, HIGH);
  pinMode(PIN_DC, OUTPUT);
  pinMode(PIN_RST, OUTPUT);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);

  digitalWrite(PIN_RST, HIGH); delay(10);
  digitalWrite(PIN_RST, LOW);  delay(20);
  digitalWrite(PIN_RST, HIGH); delay(150);
  Serial.printf("ID4 (D3h) = 0x%06X   (ILI9341 gives 0x009341)\n", (unsigned)readCmd(0xD3, 3));

  initPanel();
  Serial.println("init done");

  ui::Vals v;
  uint32_t t0 = millis();
  ui::drawScreen(cv, v);
  uint32_t t1 = millis();
  pushFrame();
  uint32_t t2 = millis();
  Serial.printf("render %lu ms, push %lu ms\n", (unsigned long)(t1 - t0), (unsigned long)(t2 - t1));
}

void loop() {
#if LIVE_DEMO
  static uint32_t tLast = 0, sec = 0;
  if (millis() - tLast >= 1000) {
    tLast = millis();
    sec++;
    ui::Vals v;
    demoValues(v, sec);
    ui::drawScreen(cv, v);
    pushFrame();
  }
#endif
}
