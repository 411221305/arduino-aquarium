#pragma once
#include "display.h"
#include "scene_assets.h"
#include "qte_selection.h"
#include <math.h>
#include <string.h>
#include <atomic>

namespace aquarium {
// The Arduino SPI wrapper always reads back data. This display only uses MOSI.
#if DT_NODE_HAS_PROP(DT_PATH(zephyr_user), spis)
static const struct device *displayDevice = DEVICE_DT_GET(DT_PHANDLE_BY_IDX(DT_PATH(zephyr_user), spis, 0));
#elif DT_NODE_EXISTS(DT_NODELABEL(arduino_spi))
static const struct device *displayDevice = DEVICE_DT_GET(DT_NODELABEL(arduino_spi));
#endif
class DisplayBus : public arduino::ZephyrSPI {
 public:
  std::atomic<uint32_t> errors{0};
  explicit DisplayBus(const struct device *dev) : arduino::ZephyrSPI(dev) {}
  void write(const uint8_t *data, size_t size) {
    const struct spi_buf buf = {.buf = const_cast<uint8_t *>(data), .len = size};
    const struct spi_buf_set set = {.buffers = &buf, .count = 1};
    spi_write(spi_dev, &config, &set);
  }
  void writeWords(const uint16_t *data, size_t words) {
    const struct spi_buf buf = {.buf = const_cast<uint16_t *>(data), .len = words * 2};
    const struct spi_buf_set set = {.buffers = &buf, .count = 1};
    if (spi_write(spi_dev, &config16, &set) < 0) ++errors;
  }
};
static DisplayBus displayBus(displayDevice);
constexpr int PIXELS = TFT_WIDTH * TFT_HEIGHT;
static uint16_t canvas[PIXELS];
constexpr int SPI_BLOCK_ROWS = 32;
alignas(4) static uint16_t spiBlock[TFT_WIDTH * SPI_BLOCK_ROWS];
constexpr int TILE_W = 16, TILE_H = 8;
constexpr int TILE_COLS = (TFT_WIDTH + TILE_W-1) / TILE_W;
constexpr int TILE_ROWS = (TFT_HEIGHT + TILE_H-1) / TILE_H;
static uint16_t currentTiles[TILE_ROWS], previousTiles[TILE_ROWS];
static bool fullUpdate = true, previousWipe = false;
static int previousScene = -1;

void markRect(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0 || x >= TFT_WIDTH || y >= TFT_HEIGHT || x+w <= 0 || y+h <= 0) return;
  int x0 = max(0, x) / TILE_W, x1 = min(static_cast<int>(TFT_WIDTH)-1, x+w-1) / TILE_W;
  int y0 = max(0, y) / TILE_H, y1 = min(static_cast<int>(TFT_HEIGHT)-1, y+h-1) / TILE_H;
  uint16_t bits = ((1u << (x1+1))-1) & ~((1u << x0)-1);
  for (int row=y0; row<=y1; ++row) currentTiles[row] |= bits;
}

void beginFrame(int scene) {
  memset(currentTiles, 0, sizeof(currentTiles));
  fullUpdate = scene != previousScene || previousWipe;
  previousScene = scene;
  previousWipe = false;
}

struct Fish {
  int w, h;
  const uint8_t *frames[3];
  int colors;
  float speed, start, lane, amplitude, phase;
};

constexpr int FISH_COUNT = 20, FISH_MASK = (1 << FISH_COUNT)-1;
const Fish fish[] = {
  {FISH_0_W, FISH_0_H, {FISH_0_0, FISH_0_1, FISH_0_2}, 0, 18, 1.40f, 50, 4, 0.0f},
  {FISH_1_W, FISH_1_H, {FISH_1_0, FISH_1_1, FISH_1_2}, 1, 25, 1.83f, 50, 4, 0.6f},
  {FISH_2_W, FISH_2_H, {FISH_2_0, FISH_2_1, FISH_2_2}, 2, 19, 2.26f, 50, 4, 1.2f},
  {FISH_3_W, FISH_3_H, {FISH_3_0, FISH_3_1, FISH_3_2}, 3, 26, 2.69f, 50, 4, 1.8f},
  {FISH_4_W, FISH_4_H, {FISH_4_0, FISH_4_1, FISH_4_2}, 4, 20, 3.12f, 50, 4, 2.4f},
  {FISH_5_W, FISH_5_H, {FISH_5_0, FISH_5_1, FISH_5_2}, 5, 27, 3.55f, 50, 4, 3.0f},
  {FISH_6_W, FISH_6_H, {FISH_6_0, FISH_6_1, FISH_6_2}, 6, 21, 3.98f, 50, 4, 3.6f},
  {FISH_7_W, FISH_7_H, {FISH_7_0, FISH_7_1, FISH_7_2}, 7, 28, 4.41f, 50, 4, 4.2f},
  {FISH_8_W, FISH_8_H, {FISH_8_0, FISH_8_1, FISH_8_2}, 8, 22, 4.84f, 50, 4, 4.8f},
  {FISH_9_W, FISH_9_H, {FISH_9_0, FISH_9_1, FISH_9_2}, 9, 29, 5.27f, 50, 4, 5.4f},
  {FISH_10_W, FISH_10_H, {FISH_10_0, FISH_10_1, FISH_10_2}, 10, 23, 5.70f, 50, 4, 6.0f},
  {FISH_11_W, FISH_11_H, {FISH_11_0, FISH_11_1, FISH_11_2}, 11, 30, 6.13f, 50, 4, 6.6f},
  {FISH_12_W, FISH_12_H, {FISH_12_0, FISH_12_1, FISH_12_2}, 12, 24, 6.56f, 50, 4, 7.2f},
  {FISH_13_W, FISH_13_H, {FISH_13_0, FISH_13_1, FISH_13_2}, 13, 18, 6.99f, 50, 4, 7.8f},
  {FISH_14_W, FISH_14_H, {FISH_14_0, FISH_14_1, FISH_14_2}, 14, 25, 7.42f, 50, 4, 8.4f},
  {FISH_15_W, FISH_15_H, {FISH_15_0, FISH_15_1, FISH_15_2}, 15, 19, 7.85f, 50, 4, 9.0f},
  {FISH_16_W, FISH_16_H, {FISH_16_0, FISH_16_1, FISH_16_2}, 16, 26, 8.28f, 50, 4, 9.6f},
  {FISH_17_W, FISH_17_H, {FISH_17_0, FISH_17_1, FISH_17_2}, 17, 20, 8.71f, 50, 4, 10.2f},
  {FISH_18_W, FISH_18_H, {FISH_18_0, FISH_18_1, FISH_18_2}, 18, 27, 9.14f, 50, 4, 10.8f},
  {FISH_19_W, FISH_19_H, {FISH_19_0, FISH_19_1, FISH_19_2}, 19, 21, 9.57f, 50, 4, 11.4f}
};

void pixel(int x, int y, uint16_t c) {
  if (x >= 2 && x < TFT_WIDTH-2 && y >= 20 && y < 202) {
    canvas[y * TFT_WIDTH + x] = c;
    currentTiles[y/TILE_H] |= 1u << (x/TILE_W);
  }
}

// A 256-entry sine table keeps animation calculations in single precision.
uint32_t phaseStep(float radiansPerSecond) {
  return static_cast<uint32_t>(radiansPerSecond * 683565.28f);
}
uint32_t phaseOffset(float radians) {
  return static_cast<uint32_t>(static_cast<int64_t>(radians * 683565275.6f));
}
float phaseSin(uint32_t phase) {
  int i = phase >> 24;
  int a = SINE_TABLE[i], b = SINE_TABLE[(i+1) & 255];
  int fraction = (phase >> 8) & 65535;
  return (a + ((b-a)*fraction >> 16)) * (1.0f/32767.0f);
}
float sinSmall(float radians) { return phaseSin(phaseOffset(radians)); }

void bubbles(uint32_t now) {
  for (int i = 0; i < 12; ++i) {
    uint32_t speed = 11 + i%5*2;
    uint32_t rise = (now/1000)*speed + (now%1000)*speed/1000;
    int y = 174 - static_cast<int>((rise + i*17) % 144);
    float sway = phaseSin(now*phaseStep(1.8f) + phaseOffset(static_cast<float>(i)));
    int x = 15 + (i*37 % 148) + static_cast<int>(2*sway);
    int r = 1 + (i%3 == 0);
    uint16_t rim = 0x5D97;
    pixel(x-r,y,rim); pixel(x+r,y,rim);
    pixel(x,y-r,0xA6F9); pixel(x,y+r,rim);
    if (r == 2) {
      pixel(x-1,y-1,0xA6F9); pixel(x+1,y+1,rim);
    }
  }
  // Short moving glints beneath the surface.
  for (int i=0; i<7; ++i) {
    int x = 8 + (i*29 % 152) + static_cast<int>(3*phaseSin(now*phaseStep(.7f) + phaseOffset(i)));
    int y = 23 + (i*7 % 13);
    pixel(x,y,0x76F1); pixel(x+1,y,0x76F1); pixel(x+2,y,0x4DCF);
  }
}

struct Pose { float cx, cy, attraction; bool right; };

double smooth(double x) {
  if (x <= 0) return 0;
  if (x >= 1) return 1;
  return x*x*(3-2*x);
}

constexpr uint32_t QTE_TIMEOUT_MS = 6500;
constexpr int HOLD_MIN_MS = 900, HOLD_MAX_MS = 1700, HOLD_LIMIT_MS = 2200;
constexpr int TAP_GOAL = 4, TAP_WINDOW_MS = 1800, TAP_GAP_MS = 700;
const int QTE_PERIOD[] = {2400, 2100, 1800};
const int QTE_LOW[] = {340, 180, 560};
const int QTE_HIGH[] = {660, 470, 810};

int timingIndex(int round) { return round == 0 ? 0 : round == 2 ? 1 : 2; }
int qtePosition(int round, uint32_t elapsed) {
  int index = timingIndex(round);
  uint32_t period = QTE_PERIOD[index];
  uint32_t p = elapsed % period;
  return static_cast<int>((p * 2 <= period ? p : period-p) * 2000 / period);
}

// Drawing helpers for the QTE panel, bounded to its screen area.
void qtePixel(int x, int y, uint16_t color) {
  if (x >= 12 && x < 164 && y >= 146 && y < 202) canvas[y*TFT_WIDTH+x] = color;
}
void qteRect(int x, int y, int w, int h, uint16_t color) {
  for (int j=y; j<y+h; ++j) for (int i=x; i<x+w; ++i) qtePixel(i,j,color);
}
void qteCircle(int x, int y, int radius, uint16_t color, bool fill) {
  for (int j=-radius; j<=radius; ++j) for (int i=-radius; i<=radius; ++i) {
    int d = i*i+j*j;
    if (d <= radius*radius && (fill || d >= (radius-1)*(radius-1))) qtePixel(x+i,y+j,color);
  }
}
void qteLine(int x, int y, int endX, int endY, uint16_t color) {
  int dx = abs(endX-x), dy = -abs(endY-y), sx = x < endX ? 1 : -1, sy = y < endY ? 1 : -1;
  int error = dx+dy;
  while (true) {
    qtePixel(x,y,color);
    if (x == endX && y == endY) break;
    int twice = 2*error;
    if (twice >= dy) { error += dy; x += sx; }
    if (twice <= dx) { error += dx; y += sy; }
  }
}
void dialPoint(int value, int &x, int &y) {
  float angle = (-140.0f + 280.0f*value/1000) * 0.0174533f;
  x = 88 + static_cast<int>(19*sinSmall(angle));
  y = 177 - static_cast<int>(19*sinSmall(angle+1.5707963f));
}
void tensionGauge(uint32_t age, int round, int challenge, int misses, bool held, int taps, uint32_t actionAge) {
  markRect(12, 146, 152, 56);
  qteRect(12,146,152,56,0x1089);
  for (int i=0; i<QTE_ROUNDS; ++i) qteRect(20+i*9,149,6,3,i < round ? 0x47E9 : 0x3A8E);
  for (int i=0; i<2; ++i) qteRect(142+i*8,149,5,3,i < misses ? 0xF9A6 : 0x3A8E);
  if (challenge == 1) {
    int p = held ? min(actionAge, static_cast<uint32_t>(HOLD_LIMIT_MS))*1000/HOLD_LIMIT_MS : 0;
    int low = 26+48*HOLD_MIN_MS/HOLD_LIMIT_MS, high = 26+48*HOLD_MAX_MS/HOLD_LIMIT_MS;
    qteRect(low,163,high-low+1,27,0x25A6);
    qteRect(176-high,163,high-low+1,27,0x25A6);
    qteLine(24,177,152,177,0x65B9);
    int jaw = 26+48*p/1000;
    qteRect(jaw-5,167,6,20,0x75DE); qteRect(jaw,171,4,12,0xA6F9);
    qteRect(176-jaw,167,6,20,0x75DE); qteRect(172-jaw,171,4,12,0xA6F9);
  } else if (challenge == 2) {
    int index = timingIndex(challenge), x, y;
    for (int v=0; v<=1000; v+=10) {
      dialPoint(v,x,y);
      qteCircle(x,y,1,v >= QTE_LOW[index] && v <= QTE_HIGH[index] ? 0x47E9 : 0x5D97,true);
    }
    dialPoint(qtePosition(challenge,age),x,y);
    qteLine(88,177,x,y,0xFFE0); qteCircle(88,177,3,0xFFE0,true);
  } else if (challenge == 3) {
    qteLine(34,177,142,177,0x3A8E);
    for (int i=0; i<TAP_GOAL; ++i) {
      int x = 34+i*36;
      qteCircle(x,177,10,i < taps ? 0x36C9 : 0x296B,true);
      qteCircle(x,177,10,0x75DE,false);
      qtePixel(x-4,173,0xD7FF);
    }
  } else if (challenge == 4) {
    int index = timingIndex(challenge), top = 195-36*QTE_HIGH[index]/1000;
    int bottom = 195-36*QTE_LOW[index]/1000;
    qteRect(82,159,12,37,0x296B); qteRect(83,top,10,bottom-top+1,0x36C9);
    for (int y=159; y<=195; y+=9) { qteLine(77,y,80,y,0x75DE); qteLine(96,y,99,y,0x75DE); }
    int y = 195-36*qtePosition(challenge,age)/1000;
    qteRect(79,y-1,18,3,0xFFE0);
  } else {
    int index = timingIndex(challenge), pos = qtePosition(challenge,age);
    int low = 24+128*QTE_LOW[index]/1000, high = 24+128*QTE_HIGH[index]/1000;
    qteRect(low,161,high-low+1,32,0x25A6);
    int markerX = 24+128*pos/1000, markerY = 177;
    int prevY = 177+static_cast<int>(5*sinSmall(24*.13f));
    for (int x=25; x<=152; ++x) {
      int y = 177+static_cast<int>(5*sinSmall(x*.13f));
      qteLine(x-1,prevY,x,y,0x75DE); prevY = y;
      if (x == markerX) markerY = y;
    }
    qteCircle(markerX,markerY,3,0xFFE0,true);
  }
}

float attraction(uint32_t age, bool fed) {
  if (!fed || age >= 4400) return 0;
  if (age < 800) return smooth(age / 800.0);
  if (age < 2800) return 1;
  return 1 - smooth((age-2800) / 1600.0);
}

float foodY(uint32_t age) {
  return 30 + (age < 2800 ? age : 2800) * .024f;
}

Pose fishPose(const Fish &f, int id, uint32_t now, uint32_t age, bool fed) {
  float travel = TFT_WIDTH - f.w - 10;
  // Each occupied tank slot has its own lane and timing, even for similar fish.
  const float lanes[] = {34, 69, 104, 139};
  uint32_t angle = now*phaseStep((f.speed + id*2.1f)*2/travel) + phaseOffset(f.start + id*1.37f);
  float cx = 5 + (phaseSin(angle)+1)*.5f*travel + f.w*.5f;
  float cy = lanes[id] + 3.5f*phaseSin(now*phaseStep(1.65f) + phaseOffset(f.phase+id*1.2f)) + f.h*.5f;
  float a = attraction(age, fed);
  if (a <= 0) return {cx, cy, 0, phaseSin(angle + 0x40000000u) >= 0};
  // Spread the fish around the falling food so their bodies remain visible.
  const float targetX[] = {66, 111, 66, 110};
  const float targetYOffset[] = {0, 28, 21, 1};
  float foodX = 90 + 2*sinSmall(age*.003f);
  float tx = targetX[id] + foodX - 90;
  float ty = foodY(age) + targetYOffset[id];
  return {cx + (tx-cx)*a, cy + (ty-cy)*a, a, phaseSin(angle + 0x40000000u) >= 0};
}

int hookY(uint32_t age) {
  double down = smooth(age / 900.0);
  double up = smooth((static_cast<double>(age) - 2600) / 2200.0);
  return 24 + static_cast<int>(70 * (down - up));
}

Pose fishingPose(Pose pose, const Fish &f, uint32_t age) {
  double a = smooth((static_cast<double>(age) - 500) / 1900.0);
  double tx = 90 - f.w * .45;
  double ty = hookY(age) + 5;
  return {pose.cx + (tx-pose.cx)*a, pose.cy + (ty-pose.cy)*a, a, true};
}

void drawSprite(const Fish &f, float cx, float cy, bool right, int frame) {
  int x = static_cast<int>(cx - f.w*.5);
  int y = static_cast<int>(cy - f.h*.5);
  markRect(x, y, f.w, f.h);
  int color = f.colors;
  const uint8_t *sprite = f.frames[frame];
  for (int row = 0; row < f.h; ++row) {
    for (int col = 0; col < f.w; ++col) {
      uint8_t index = sprite[row*f.w+col];
      int px = x + (right ? col : f.w-1-col), py = y+row;
      if (index && px >= 2 && px < TFT_WIDTH-2 && py >= 20 && py < 202)
        canvas[py*TFT_WIDTH+px] = FISH_PALETTES[color][index];
    }
  }
}

void drawFish(const Fish &f, int slot, uint32_t now, int frame, uint32_t age, bool fed) {
  Pose pose = fishPose(f, slot, now, age, fed);
  Pose previous = fishPose(f, slot, now > 20 ? now-20 : 0, age > 20 ? age-20 : 0, fed);
  bool right = pose.right;
  if (pose.attraction > .85) right = (slot == 0 || slot == 2);
  else if (fabs(pose.cx-previous.cx) > .05) right = pose.cx > previous.cx;
  drawSprite(f, pose.cx, pose.cy, right, frame);
}

const uint8_t digits[10][7] = {
  {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
  {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
  {14,17,17,15,1,1,14}
};

void feedStatus(int status) {
  static int lastStatus = -1;
  if (status != lastStatus) { markRect(40, 205, 72, 15); lastStatus = status; }
  const char *letters = "READYTINGW";
  const uint8_t glyph[][7] = {
    {30,17,17,30,20,18,17},{31,16,16,30,16,16,31},{14,17,17,31,17,17,17},
    {30,17,17,17,17,17,30},{17,17,10,4,4,4,4},{31,4,4,4,4,4,4},
    {14,4,4,4,4,4,14},{17,25,21,19,17,17,17},{14,17,16,23,17,17,14},
    {17,17,17,21,21,21,10}
  };
  const char *word = status == 1 ? "EATING" : status == 2 ? "WAIT" : "READY";
  uint16_t color = status == 1 ? 0xFDE4 : status == 2 ? 0x75DE : 0xB7F2;
  for (int n = 0; word[n]; ++n) {
    const char *letter = strchr(letters, word[n]);
    if (!letter) continue;
    for (int y=0; y<7; ++y) for (int x=0; x<5; ++x) {
      if (glyph[letter-letters][y] & (1 << (4-x))) {
        int px = 40 + n*12 + x*2, py = 206 + y*2;
        for (int dy=0; dy<2; ++dy) for (int dx=0; dx<2; ++dx)
          canvas[(py+dy)*TFT_WIDTH+px+dx] = color;
      }
    }
  }
}

void drawFloat(int phase, uint32_t age, int bx, int by) {
  // The line runs from the foreground across the surface to the float.
  for (int n=0; n<=120; ++n) {
    double u = n / 120.0;
    int x = 12 + static_cast<int>((bx-12)*u);
    int y = 201 + static_cast<int>((by-201)*u + 20*u*(1-u));
    pixel(x,y,0x65B9);
  }
  int bob = by + (phase == 2 ? static_cast<int>(3*sinSmall(age*.018f)) :
    static_cast<int>(sinSmall(age*.005f)));
  for (int dy=-5; dy<=4; ++dy) for (int dx=-3; dx<=3; ++dx) {
    if (dx*dx/9.0 + dy*dy/25.0 <= 1)
      pixel(bx+dx, bob+dy, dy < 0 ? 0xF8C4 : 0xFFE8);
  }
  pixel(bx,bob-6,0xFFE8);
}

void ripple(uint32_t age) {
  for (int ring=0; ring<3; ++ring) {
    float progress = ((age + ring*283) % 850) / 850.0f;
    int rx = 7 + static_cast<int>(36*progress);
    int ry = 2 + static_cast<int>(11*progress);
    uint16_t color = progress < .65 ? 0xD7FF : 0x75DE;
    for (int n=0; n<64; ++n) {
      uint32_t angle = static_cast<uint32_t>(n) << 26;
      float dx = rx*phaseSin(angle + 0x40000000u), dy = ry*phaseSin(angle);
      pixel(90 + static_cast<int>(dx + (dx >= 0 ? .5f : -.5f)),
            131 + static_cast<int>(dy + (dy >= 0 ? .5f : -.5f)), color);
    }
  }
  for (int i=0; i<6; ++i) {
    int x = 82 + (i*13 % 17);
    int y = 128 - static_cast<int>((age*12/1000+i*2) % 6);
    pixel(x,y,0xB7FF);
  }
}

void phaseLabel(int phase, int challenge) {
  markRect(140, 1, 34, 16);
  const char *letters = "WAITBERLMSPUHODVF";
  const uint8_t glyph[][7] = {
    {17,17,17,21,21,21,10},{14,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {31,4,4,4,4,4,4},{30,17,17,30,17,17,30},{31,16,16,30,16,16,31},
    {30,17,17,30,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{15,16,16,14,1,1,30},
    {30,17,17,30,16,16,16},{17,17,17,17,17,17,14},
    {17,17,17,31,17,17,17},{14,17,17,17,17,17,14},{30,17,17,17,17,17,30},
    {17,17,17,17,17,10,4},{31,16,16,30,16,16,16}
  };
  const char *word = phase == 1 ? "WAIT" : phase == 2 ? "BITE" : phase == 3 ?
    (challenge == 0 ? "WAVE" : challenge == 1 ? "HOLD" : challenge == 2 ? "DIAL" :
     challenge == 3 ? "TAPS" : "LIFT") : phase == 5 ? "REEL" : "MISS";
  uint16_t color = phase == 2 ? 0xFFE0 : 0x9F3C;
  for (int y=1; y<17; ++y) for (int x=140; x<174; ++x) canvas[y*TFT_WIDTH+x] = 0x08E6;
  for (int n=0; n<4; ++n) {
    const char *p = strchr(letters, word[n]);
    if (!p) continue;
    for (int y=0; y<7; ++y) for (int x=0; x<5; ++x)
      if (glyph[p-letters][y] & (1 << (4-x))) canvas[(5+y)*TFT_WIDTH+145+n*7+x] = color;
  }
}

void fishNumber(int mask) {
  int count = 0;
  for (int i=0; i<FISH_COUNT; ++i) if (mask & (1 << i)) ++count;
  static int lastCount = -1;
  if (count != lastCount) { markRect(145, 205, 12, 15); lastCount = count; }
  for (int y=0; y<7; ++y) for (int x=0; x<5; ++x) {
    if (digits[count][y] & (1 << (4-x))) {
      for (int dy=0; dy<2; ++dy) for (int dx=0; dx<2; ++dx)
        canvas[(206+y*2+dy)*TFT_WIDTH+146+x*2+dx] = 0xB7F2;
    }
  }
}

void render(uint32_t now, int state, uint32_t fishingAge, bool fed, uint32_t lastFeed, bool cooling,
            int qteRound = 0, int qteMisses = 0, bool held = false, int taps = 0, uint32_t actionAge = 0,
            int challenge = 0) {
  int mask = state & FISH_MASK;
  int target = ((state >> 20) & 31) - 1;
  int phase = (state >> 25) & 7;
  int region = (state >> 28) & 3;
  beginFrame(target >= 0 && target < FISH_COUNT ? 1+region : 0);
  if (target >= 0 && target < FISH_COUNT) {
    const uint16_t *sea = region == 1 ? SEA_BACKGROUND_1 : region == 2 ? SEA_BACKGROUND_2 : SEA_BACKGROUND;
    memcpy(canvas, sea, sizeof(canvas));
    int bx = 90, by = 130;
    if (phase == 5) {
      double lift = smooth(fishingAge/1800.0);
      bx += static_cast<int>(28*lift);
      by -= static_cast<int>(58*lift);
      // Reveal the fish only after a successful reel.
      const int tailFrames[] = {0, 1, 2, 1};
      drawSprite(fish[target], bx-12, by+10, true, tailFrames[(now/85)%4]);
      for (int i=0; i<5; ++i) {
        int dy = static_cast<int>((fishingAge*35/1000+i*7) % 25);
        pixel(bx-20+i*6, by+14+dy, 0xA6F9);
      }
    }
    if (phase == 3) bx += static_cast<int>(7*sinSmall(fishingAge*.009f));
    if (phase == 2) ripple(fishingAge);
    drawFloat(phase, fishingAge, bx, by);
    phaseLabel(phase, challenge);
    fishNumber(mask);
    if (phase == 3) tensionGauge(fishingAge, qteRound, challenge, qteMisses, held, taps, actionAge);
    double reveal = phase == 1 ? smooth(fishingAge/450.0) : 1;
    if (phase == 5) reveal *= 1-smooth((static_cast<double>(fishingAge)-1750)/450.0);
    if (phase == 4) reveal *= 1-smooth((static_cast<double>(fishingAge)-750)/450.0);
    int edge = static_cast<int>(TFT_WIDTH*reveal);
    if (edge < TFT_WIDTH) { fullUpdate = true; previousWipe = true; }
    for (int y=0; y<TFT_HEIGHT; ++y)
      for (int x=edge; x<TFT_WIDTH; ++x) canvas[y*TFT_WIDTH+x] = SCENE_BACKGROUND[y*TFT_WIDTH+x];
    return;
  }
  memcpy(canvas, SCENE_BACKGROUND, sizeof(canvas));
  bubbles(now);
  const int tailFrames[] = {0, 1, 2, 1};
  int frame = tailFrames[(now/85)%4];
  uint32_t age = now - lastFeed;
  int slot = 0;
  for (int i=0; i<FISH_COUNT && slot<4; ++i) {
    if (mask & (1 << i)) drawFish(fish[i], slot++, now, frame, age, fed);
  }
  if (fed && age < 2800) {
    int remaining = 8 - static_cast<int>(age / 400);
    for (int i=0; i<remaining; ++i) {
      int x = 74 + (i*13 % 32) + static_cast<int>(3*sinSmall(age*.004f+i));
      int y = static_cast<int>(foodY(age)) - i*2;
      pixel(x,y,0xFDE4); pixel(x+1,y,0xFDE4); pixel(x,y+1,0xBCA3);
    }
  }
  feedStatus(fed && age < 4400 ? 1 : cooling ? 2 : 0);
  fishNumber(mask);
}

void sendWindow(int x, int y, int w, int h) {
  // Hold CS while sending the window registers and pixel data.
  // Keep the vertical limits at the full display height. Each transfer sends
  // exactly h rows, and the next transfer resets the GRAM address.
  static int lastLeft = 0, lastRight = TFT_WIDTH-1;
  const uint16_t registers[][2] = {{0x36, static_cast<uint16_t>(x+w-1)},
    {0x37, static_cast<uint16_t>(x)}, {0x20, static_cast<uint16_t>(x)},
    {0x21, static_cast<uint16_t>(y)}};
  digitalWrite(TFT_CS, LOW);
  for (int i=0; i<4; ++i) {
    if ((i == 0 && lastRight == x+w-1) || (i == 1 && lastLeft == x)) continue;
    const auto &entry = registers[i];
    digitalWrite(TFT_RS, LOW); displayBus.writeWords(&entry[0], 1);
    digitalWrite(TFT_RS, HIGH); displayBus.writeWords(&entry[1], 1);
  }
  lastLeft = x; lastRight = x+w-1;
  const uint16_t memoryWrite = 0x22;
  digitalWrite(TFT_RS, LOW); displayBus.writeWords(&memoryWrite, 1);
  digitalWrite(TFT_RS, HIGH);
  for (int row=0; row<h; row+=SPI_BLOCK_ROWS) {
    int rows = min(SPI_BLOCK_ROWS, h-row);
    for (int dy=0; dy<rows; ++dy) for (int dx=0; dx<w; ++dx) {
      int i = dy*w+dx;
      spiBlock[i] = canvas[(y+row+dy)*TFT_WIDTH+x+dx];
    }
    displayBus.writeWords(spiBlock, rows*w);
  }
  digitalWrite(TFT_CS, HIGH);
}

struct TileRect { uint8_t x0, x1, y0, y1; };
constexpr int MAX_RECTS = TILE_ROWS * ((TILE_COLS+1)/2);
static TileRect rects[MAX_RECTS];
static int lastWindowCount = 0;

int rectArea(TileRect r) { return (r.x1-r.x0)*(r.y1-r.y0); }

// Merge neighboring tile runs into rectangular display windows.
int present() {
  int count = 0;
  if (!fullUpdate) {
    for (int row=0; row<TILE_ROWS; ++row) {
      uint16_t mask = currentTiles[row] | previousTiles[row];
      for (int col=0; col<TILE_COLS;) {
        if (!(mask & (1u << col))) { ++col; continue; }
        int first = col, end = col+1;
        while (end < TILE_COLS) {
          if (mask & (1u << end)) ++end;
          else if (end+1 < TILE_COLS && (mask & (1u << (end+1)))) end += 2;
          else break;
        }
        TileRect run = {static_cast<uint8_t>(first), static_cast<uint8_t>(end),
                        static_cast<uint8_t>(row), static_cast<uint8_t>(row+1)};
        int best = -1, bestCost = 3;
        TileRect joined = run;
        for (int i=count-1; i>=0; --i) {
          TileRect r = rects[i];
          if (r.y1 != row || r.x1 < run.x0 || run.x1 < r.x0) continue;
          TileRect u = {min(r.x0, run.x0), max(r.x1, run.x1), r.y0, run.y1};
          int cost = rectArea(u) - rectArea(r) - rectArea(run);
          if (cost < bestCost) { best = i; bestCost = cost; joined = u; }
        }
        if (best >= 0) rects[best] = joined;
        else if (count < MAX_RECTS) rects[count++] = run;
        else fullUpdate = true;
        col = end;
      }
    }
  }
  int area = 0;
  for (int i=0; i<count; ++i) {
    TileRect r = rects[i];
    int x = r.x0*TILE_W, y = r.y0*TILE_H;
    area += (min(static_cast<int>(TFT_WIDTH), r.x1*TILE_W)-x) *
            (min(static_cast<int>(TFT_HEIGHT), r.y1*TILE_H)-y);
  }
  if (area > PIXELS*7/10) fullUpdate = true;
  const SPISettings fastSPI(8000000, MSBFIRST, SPI_MODE0);
  displayBus.beginTransaction(fastSPI);
  if (fullUpdate) {
    lastWindowCount = 1;
    sendWindow(0, 0, TFT_WIDTH, TFT_HEIGHT);
    area = PIXELS;
  } else {
    lastWindowCount = count;
    for (int i=0; i<count; ++i) {
      TileRect r = rects[i];
      int x = r.x0*TILE_W, y = r.y0*TILE_H;
      int w = min(static_cast<int>(TFT_WIDTH), r.x1*TILE_W)-x;
      int h = min(static_cast<int>(TFT_HEIGHT), r.y1*TILE_H)-y;
      sendWindow(x, y, w, h);
    }
  }
  displayBus.endTransaction();
  memcpy(previousTiles, currentTiles, sizeof(previousTiles));
  return area*2;
}
}  // namespace aquarium
