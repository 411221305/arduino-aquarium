#include <Arduino_RouterBridge.h>
#include <atomic>
#include "display.h"

namespace {
constexpr uint32_t FEED_INTERVAL_MS = 10000;
std::atomic<int> palette{0};
std::atomic<int> feedCount{0};
std::atomic<uint32_t> lastFeed{0};
std::atomic<bool> hasFed{false};
std::atomic_flag feedLock = ATOMIC_FLAG_INIT;

const uint16_t paletteColors[] = {0x269F, 0x36E7, 0xA49F, 0xFFE0};
constexpr uint16_t BG = 0x084A;
constexpr uint16_t WHITE = 0xFFFF;

// Five columns, seven rows. Text is limited to the Latin alphabet and digits.
const uint8_t glyphs[][7] = {
  {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
  {14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
  {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
  {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
  {31,4,4,4,4,4,31},{7,2,2,2,18,18,12},
  {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
  {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
  {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
  {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
  {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
  {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
  {17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
  {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
  {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
  {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
  {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
  {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};

void label(int x, int y, const char *s, int scale, uint16_t color) {
  for (; *s; ++s, x += 6 * scale) {
    int index = *s >= 'A' && *s <= 'Z' ? *s - 'A' :
                *s >= '0' && *s <= '9' ? 26 + *s - '0' : -1;
    if (index < 0) continue;
    for (int row = 0; row < 7; ++row) {
      for (int col = 0; col < 5; ++col) {
        if (glyphs[index][row] & (1 << (4 - col)))
          fillRect(x + col * scale, y + row * scale, scale, scale, color);
      }
    }
  }
}

void drawFish(int p) {
  fillRect(0, 51, 176, 83, BG);
  uint16_t c = paletteColors[p];
  // Tail and body, drawn as horizontal spans.
  for (int i = 0; i < 32; ++i) {
    int width = 8 + (i < 16 ? i : 31 - i);
    fillRect(24, 77 + i, width, 1, c);
  }
  const uint8_t halfWidths[20] = {16,24,31,36,40,44,47,49,51,52,52,51,49,47,44,40,36,31,24,16};
  for (int i = 0; i < 20; ++i)
    fillRect(92 - halfWidths[i], 73 + i * 2, halfWidths[i] * 2, 2, c);
  fillRect(126, 83, 5, 5, BG);
  fillRect(127, 83, 2, 2, WHITE);
}

void drawCount(int count) {
  char text[5];
  snprintf(text, sizeof(text), "%04d", count % 10000);
  fillRect(108, 183, 60, 25, BG);
  label(112, 188, text, 2, WHITE);
}

void drawDashboard() {
  fillRect(0, 0, 176, 220, BG);
  fillRect(0, 0, 176, 28, 0x0451);
  label(40, 7, "AQUARIUM", 2, WHITE);
  fillRect(8, 138, 160, 1, 0x3A73);
  label(10, 151, "LIGHT", 2, WHITE);
  fillRect(8, 176, 160, 1, 0x3A73);
  label(10, 189, "COUNT", 2, WHITE);
}

int setPalette(int value) {
  if (value < 0 || value > 3) return -1;
  palette.store(value);
  return value;
}

int waitMs() {
  if (!hasFed.load()) return 0;
  uint32_t elapsed = millis() - lastFeed.load();
  return elapsed >= FEED_INTERVAL_MS ? 0 : static_cast<int>(FEED_INTERVAL_MS - elapsed);
}

int simulateFeed() {
  if (feedLock.test_and_set()) return 0;
  if (waitMs() > 0) { feedLock.clear(); return 0; }
  lastFeed.store(millis());
  hasFed.store(true);
  feedCount.fetch_add(1);
  feedLock.clear();
  return 1;
}

int getPalette() { return palette.load(); }
int getCount() { return feedCount.load(); }
int getWait() { return waitMs(); }
}  // namespace

void setup() {
  initializeDisplay();
  drawDashboard();
  Bridge.begin();
  Bridge.provide("set_palette", setPalette);
  Bridge.provide("simulate_feed", simulateFeed);
  Bridge.provide("get_palette", getPalette);
  Bridge.provide("get_count", getCount);
  Bridge.provide("get_wait", getWait);
}

void loop() {
  static int shownPalette = -1;
  static int shownCount = -1;
  static int shownFrame = -1;
  int p = palette.load();
  int count = feedCount.load();
  if (p != shownPalette) {
    drawFish(p);
    fillRect(112, 149, 48, 18, paletteColors[p]);
    shownPalette = p;
  }
  if (count != shownCount) {
    drawCount(count);
    shownCount = count;
    shownFrame = -1;
  }
  uint32_t elapsed = hasFed.load() ? millis() - lastFeed.load() : 2000;
  int frame = elapsed < 1600 ? static_cast<int>(elapsed / 200) : 8;
  if (frame != shownFrame) {
    fillRect(0, 31, 176, 20, BG);
    if (frame < 8) {
      for (int i = 0; i < 5; ++i)
        fillRect(57 + i * 14, 33 + (frame + i) % 4 * 4, 4, 4, 0xFD20);
    }
    shownFrame = frame;
  }
  delay(25);
}
