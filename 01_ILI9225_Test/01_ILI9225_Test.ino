#include <SPI.h>

// MAR2201: hardware SPI on UNO Q (D11 MOSI, D13 SCK).
constexpr uint8_t TFT_CS = 10;
constexpr uint8_t TFT_RS = 7;
constexpr uint8_t TFT_RST = 8;
constexpr int16_t TFT_WIDTH = 176;
constexpr int16_t TFT_HEIGHT = 220;

// The backlight is wired to 3.3 V, so the sketch does not drive it.
const SPISettings displaySPI(4000000, MSBFIRST, SPI_MODE0);

void sendWord(uint16_t value) {
  SPI.transfer(static_cast<uint8_t>(value >> 8));
  SPI.transfer(static_cast<uint8_t>(value));
}

void sendPart(bool data, uint16_t value) {
  digitalWrite(TFT_RS, data ? HIGH : LOW);
  digitalWrite(TFT_CS, LOW);
  sendWord(value);
  digitalWrite(TFT_CS, HIGH);
}

void writeRegister(uint16_t reg, uint16_t value) {
  sendPart(false, reg);
  sendPart(true, value);
}

void writeTable(const uint16_t table[][2], size_t count) {
  for (size_t i = 0; i < count; ++i) {
    writeRegister(table[i][0], table[i][1]);
  }
}

void initializeDisplay() {
  pinMode(TFT_CS, OUTPUT);
  digitalWrite(TFT_CS, HIGH);
  pinMode(TFT_RS, OUTPUT);
  pinMode(TFT_RST, OUTPUT);
  digitalWrite(TFT_RST, HIGH);
  delay(5);
  digitalWrite(TFT_RST, LOW);
  delay(20);
  digitalWrite(TFT_RST, HIGH);
  delay(120);
  SPI.begin();

  SPI.beginTransaction(displaySPI);
  // Register settings adapted from LCDWIKI_SPI (MIT; see LICENSE-LCDWIKI).
  const uint16_t settings[][2] = {
    {0x01, 0x011C}, {0x02, 0x0100}, {0x03, 0x1030},
    {0x08, 0x0808}, {0x0B, 0x1100}, {0x0C, 0x0000},
    {0x0F, 0x1401}, {0x15, 0x0000}, {0x20, 0x0000}, {0x21, 0x0000}
  };
  writeRegister(0x07, 0x0000);
  writeTable(settings, sizeof(settings) / sizeof(settings[0]));
  delay(50);
  writeRegister(0x10, 0x0800);
  writeRegister(0x11, 0x1F3F);
  delay(50);
  writeRegister(0x12, 0x0121);
  writeRegister(0x13, 0x006F);
  writeRegister(0x14, 0x4349);

  const uint16_t windowAndGamma[][2] = {
    {0x30, 0x0000},
    {0x31, 0x00DB}, {0x32, 0x0000}, {0x33, 0x0000},
    {0x34, 0x00DB}, {0x35, 0x0000}, {0x36, 0x00AF},
    {0x37, 0x0000}, {0x38, 0x00DB}, {0x39, 0x0000},
    {0x50, 0x0001}, {0x51, 0x200B}, {0x52, 0x0000},
    {0x53, 0x0404}, {0x54, 0x0C0C}, {0x55, 0x000C},
    {0x56, 0x0101}, {0x57, 0x0400}, {0x58, 0x1108},
    {0x59, 0x050C}
  };
  writeTable(windowAndGamma, sizeof(windowAndGamma) / sizeof(windowAndGamma[0]));
  delay(50);
  writeRegister(0x07, 0x1017);
  SPI.endTransaction();
  delay(50);
}

void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
  if (w <= 0 || h <= 0 || x >= TFT_WIDTH || y >= TFT_HEIGHT) return;
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > TFT_WIDTH) w = TFT_WIDTH - x;
  if (y + h > TFT_HEIGHT) h = TFT_HEIGHT - y;
  if (w <= 0 || h <= 0) return;

  SPI.beginTransaction(displaySPI);
  writeRegister(0x36, x + w - 1);
  writeRegister(0x37, x);
  writeRegister(0x38, y + h - 1);
  writeRegister(0x39, y);
  writeRegister(0x20, x);
  writeRegister(0x21, y);
  sendPart(false, 0x22);
  digitalWrite(TFT_RS, HIGH);
  digitalWrite(TFT_CS, LOW);
  for (uint32_t i = 0; i < static_cast<uint32_t>(w) * h; ++i) sendWord(color);
  digitalWrite(TFT_CS, HIGH);
  SPI.endTransaction();
}

void setup() {
  initializeDisplay();
  // Color bars and a blinking square verify both drawing and repeated updates.
  fillRect(0, 0, 176, 220, 0x000F);
  fillRect(0, 0, 176, 24, 0x07FF);
  const uint16_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFE0};
  for (int i = 0; i < 4; ++i) fillRect(8 + i * 40, 40, 36, 120, colors[i]);
  fillRect(8, 176, 160, 2, 0xFFFF);
}

void loop() {
  static bool on = false;
  fillRect(72, 188, 32, 24, on ? 0x07E0 : 0x000F);
  on = !on;
  delay(700);
}
