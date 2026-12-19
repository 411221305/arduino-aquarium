#include <Arduino_RouterBridge.h>
#include <atomic>
#include "scene_render.h"

namespace {
constexpr uint32_t FEED_INTERVAL_MS = 10000;
constexpr uint32_t BITE_WINDOW_MS = 3500;
constexpr uint32_t REEL_MS = 2200;
constexpr uint32_t ESCAPE_MS = 1200;
constexpr int WAITING = 1, BITE = 2, PULLING = 3, ESCAPED = 4, LANDING = 5;
// Tank membership and fishing metadata share one word. Ownership is stored separately.
constexpr int FISH_COUNT = 20, FISH_MASK = (1 << FISH_COUNT)-1;
constexpr int TARGET_SHIFT = 20, PHASE_SHIFT = 25, REGION_SHIFT = 28;
constexpr int REGION_MASKS[] = {0xFFF, 0xF000, 0xF0000};
std::atomic<int> fishState{0x0F};
std::atomic<int> ownedFish{0x0F};
std::atomic<uint32_t> phaseStart{0};
std::atomic<uint32_t> biteWait{0};
std::atomic<int> fishingResult{0};
std::atomic<int> qteRound{0}, qteMisses{0}, qteNotice{0};
std::atomic<int> qteSequence{0};
std::atomic<bool> qteHeld{false};
std::atomic<int> qteTaps{0};
std::atomic<uint32_t> qteActionStart{0}, qteLastTap{0};
std::atomic_flag fishingLock = ATOMIC_FLAG_INIT;
uint32_t randomState = 0x45a37u;
int nextFish[3] = {4, 12, 16};
std::atomic<int> frameStats{0};
std::atomic<int> frameTiming{0};
std::atomic<uint32_t> lastFeed{0};
std::atomic<bool> hasFed{false};
std::atomic_flag feedLock = ATOMIC_FLAG_INIT;

struct FishingGuard {
  bool acquired = !fishingLock.test_and_set();
  ~FishingGuard() { if (acquired) fishingLock.clear(); }
};

int startFishing(int region) {
  if (region < 0 || region >= 3) return -1;
  FishingGuard guard;
  if (!guard.acquired) return -1;
  int state = fishState.load(), owned = ownedFish.load();
  if ((state >> TARGET_SHIFT) || (owned & REGION_MASKS[region]) == REGION_MASKS[region]) return -1;
  int first = nextFish[region];
  int start = region == 0 ? 0 : region == 1 ? 12 : 16;
  int size = region == 0 ? 12 : 4;
  for (int n=0; n<size; ++n) {
    int id = start + (first-start+n) % size;
    if (!(owned & (1 << id))) {
      nextFish[region] = start + (id-start+1) % size;
      uint32_t now = millis();
      randomState = randomState * 1664525u + 1013904223u + now;
      biteWait.store(2400 + (randomState % 4101));
      phaseStart.store(now);
      fishingResult.store(0);
      fishState.store(state | ((id+1) << TARGET_SHIFT) | (WAITING << PHASE_SHIFT) |
                      (region << REGION_SHIFT));
      return id;
    }
  }
  return -1;
}

int fishCount(int mask) {
  return __builtin_popcount(static_cast<unsigned>(mask & FISH_MASK));
}

int manageFish(int id, int action) {
  if (id < 0 || id >= FISH_COUNT || (action != 0 && action != 1)) return 0;
  FishingGuard guard;
  if (!guard.acquired) return 0;
  int tank = fishState.load(), owned = ownedFish.load(), bit = 1 << id;
  if ((tank >> TARGET_SHIFT) || !(owned & bit)) return 0;
  if (action == 0) {
    fishState.store(tank & ~bit);
    ownedFish.store(owned & ~bit);
  } else {
    if ((tank & bit) || fishCount(tank) >= 4) return 0;
    fishState.store(tank | bit);
  }
  return 1;
}

int restoreFish(int tank, int owned) {
  if (tank < 0 || owned < 0 || tank > FISH_MASK || owned > FISH_MASK ||
      (tank & ~owned) || fishCount(tank) > 4) return 0;
  FishingGuard guard;
  if (!guard.acquired || (fishState.load() >> TARGET_SHIFT)) return 0;
  ownedFish.store(owned);
  fishState.store(tank);
  return 1;
}

void qteMiss(uint32_t now, int state) {
  qteHeld.store(false);
  qteTaps.store(0);
  qteNotice.store(2);
  int misses = qteMisses.fetch_add(1) + 1;
  phaseStart.store(now);
  if (misses >= 2) {
    fishingResult.store(4);
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (ESCAPED << PHASE_SHIFT));
  }
}

// Result codes are 1 caught, 2 too early, 3 missed, plus four times the fish ID.
// Code 4 indicates a failed pull.
void advanceFishing(uint32_t now) {
  int state = fishState.load();
  int target = ((state >> TARGET_SHIFT) & 31) - 1;
  int phase = (state >> PHASE_SHIFT) & 7;
  if (target < 0 || target >= FISH_COUNT) return;
  uint32_t elapsed = now - phaseStart.load();
  if (phase == WAITING && elapsed >= biteWait.load()) {
    phaseStart.store(now);
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (BITE << PHASE_SHIFT));
  } else if (phase == BITE && elapsed >= BITE_WINDOW_MS) {
    fishingResult.store(3 + target*4);
    phaseStart.store(now);
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (ESCAPED << PHASE_SHIFT));
  } else if (phase == PULLING && (elapsed >= aquarium::QTE_TIMEOUT_MS ||
      (qteHeld.load() && now-qteActionStart.load() > aquarium::HOLD_LIMIT_MS) ||
      (qteTaps.load() > 0 && (now-qteLastTap.load() > aquarium::TAP_GAP_MS ||
                             now-qteActionStart.load() > aquarium::TAP_WINDOW_MS)))) {
    qteMiss(now, state);
  } else if (phase == LANDING && elapsed >= REEL_MS) {
    int bit = 1 << target;
    int tank = state & FISH_MASK;
    ownedFish.store(ownedFish.load() | bit);
    if (fishCount(tank) < 4) tank |= bit;
    fishingResult.store(1 + target*4);
    fishState.store(tank);
  } else if (phase == ESCAPED && elapsed >= ESCAPE_MS) {
    fishState.store(state & FISH_MASK);
  }
}

void updateFishing() {
  FishingGuard guard;
  if (guard.acquired) advanceFishing(millis());
}

int reelFishing() {
  FishingGuard guard;
  if (!guard.acquired) return 0;
  uint32_t now = millis();
  advanceFishing(now);
  int state = fishState.load();
  int phase = (state >> PHASE_SHIFT) & 7;
  int target = ((state >> TARGET_SHIFT) & 31) - 1;
  if (target < 0 || target >= FISH_COUNT) return 0;
  if (phase == WAITING) {
    fishingResult.store(2 + target*4);
    phaseStart.store(now);
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (ESCAPED << PHASE_SHIFT));
    return 1;
  }
  if (phase == BITE) {
    qteSequence.store(aquarium::selectQteSequence(randomState));
    qteRound.store(0);
    qteMisses.store(0);
    qteNotice.store(0);
    qteHeld.store(false);
    qteTaps.store(0);
    phaseStart.store(now);
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (PULLING << PHASE_SHIFT));
    return 1;
  }
  return 0;
}

void qteComplete(uint32_t now, int state) {
  qteHeld.store(false);
  qteTaps.store(0);
  qteNotice.store(1);
  phaseStart.store(now);
  if (qteRound.fetch_add(1) + 1 >= aquarium::QTE_ROUNDS)
    fishState.store((state & ~(7 << PHASE_SHIFT)) | (LANDING << PHASE_SHIFT));
}

// 0 press, 1 hold start, 2 hold release, 3 cancel hold.
int pullFishing(int input, int expectedRound) {
  FishingGuard guard;
  if (!guard.acquired) return 0;
  uint32_t now = millis();
  advanceFishing(now);
  int state = fishState.load();
  if (((state >> PHASE_SHIFT) & 7) != PULLING) return 0;
  uint32_t elapsed = now - phaseStart.load();
  int round = qteRound.load();
  if (round >= aquarium::QTE_ROUNDS || (expectedRound >= 0 && expectedRound != round)) return 0;
  int challenge = aquarium::qteType(qteSequence.load(), round);
  if (challenge == 1) {
    if (input == 1 && !qteHeld.load() && elapsed >= 300) {
      qteHeld.store(true);
      qteActionStart.store(now);
      qteNotice.store(0);
      return 1;
    }
    if (input == 3 && qteHeld.load()) { qteHeld.store(false); return 1; }
    if (input != 2 || !qteHeld.load()) return 0;
    uint32_t held = now-qteActionStart.load();
    if (held >= aquarium::HOLD_MIN_MS && held <= aquarium::HOLD_MAX_MS) qteComplete(now, state);
    else qteMiss(now, state);
  } else if (challenge == 3) {
    if (input != 0 || elapsed < 300) return 0;
    int taps = qteTaps.load();
    if (!taps) { qteActionStart.store(now); qteNotice.store(0); }
    qteLastTap.store(now);
    qteTaps.store(taps + 1);
    if (taps + 1 >= aquarium::TAP_GOAL) qteComplete(now, state);
  } else {
    if (input != 0 || elapsed < 300) return 0;
    int index = aquarium::timingIndex(challenge);
    int position = aquarium::qtePosition(challenge, elapsed);
    if (position >= aquarium::QTE_LOW[index] && position <= aquarium::QTE_HIGH[index])
      qteComplete(now, state);
    else qteMiss(now, state);
  }
  return 1;
}

int getQteProgress() {
  FishingGuard guard;
  if (!guard.acquired || ((fishState.load() >> PHASE_SHIFT) & 7) != PULLING) return -1;
  bool held = qteHeld.load();
  int taps = qteTaps.load();
  int round = qteRound.load();
  if (round >= aquarium::QTE_ROUNDS) return -1;
  uint32_t elapsed = millis() - (held || taps ? qteActionStart.load() : phaseStart.load());
  if (elapsed > aquarium::QTE_TIMEOUT_MS) elapsed = aquarium::QTE_TIMEOUT_MS;
  return static_cast<int>(elapsed) | (round << 13) |
    (qteMisses.load() << 16) | (qteNotice.load() << 18) | (held << 20) | (taps << 21) |
    (aquarium::qteType(qteSequence.load(), round) << 24);
}

int waitMs() {
  if (!hasFed.load()) return 0;
  uint32_t elapsed = millis() - lastFeed.load();
  return elapsed >= FEED_INTERVAL_MS ? 0 : static_cast<int>(FEED_INTERVAL_MS - elapsed);
}

int simulateFeed() {
  if (feedLock.test_and_set()) return 0;
  if (fishState.load() >> TARGET_SHIFT) { feedLock.clear(); return 0; }
  if (waitMs() > 0) { feedLock.clear(); return 0; }
  lastFeed.store(millis());
  hasFed.store(true);
  feedLock.clear();
  return 1;
}

int getFishState() { return fishState.load(); }
int getOwnedFish() { return ownedFish.load(); }
int getFishingResult() { return fishingResult.load(); }
int getProtocolVersion() { return 5; }
uint32_t getUptime() { return millis(); }
int getWait() { return waitMs(); }
int getFrameStats() { return frameStats.load(); }
int getFrameTiming() { return frameTiming.load(); }
int getDisplayErrors() { return aquarium::displayBus.errors.load(); }
}  // namespace

void setup() {
  initializeDisplay();
  aquarium::render(millis(), fishState.load(), 0, false, 0, false);
  aquarium::present();
  Bridge.begin();
  Bridge.provide("start_fishing", startFishing);
  Bridge.provide("reel_fishing", reelFishing);
  Bridge.provide("pull_fishing", pullFishing);
  Bridge.provide("get_qte_progress", getQteProgress);
  Bridge.provide("manage_fish", manageFish);
  Bridge.provide("restore_fish", restoreFish);
  Bridge.provide("simulate_feed", simulateFeed);
  Bridge.provide("get_fish_state", getFishState);
  Bridge.provide("get_owned_fish", getOwnedFish);
  Bridge.provide("get_fishing_result", getFishingResult);
  Bridge.provide("get_protocol_version", getProtocolVersion);
  Bridge.provide("get_uptime", getUptime);
  Bridge.provide("get_wait", getWait);
  Bridge.provide("get_frame_stats", getFrameStats);
  Bridge.provide("get_frame_timing", getFrameTiming);
  Bridge.provide("get_display_errors", getDisplayErrors);
}

void loop() {
  uint32_t start = millis();
  updateFishing();
  int state = fishState.load();
  int32_t elapsedFishing = static_cast<int32_t>(millis() - phaseStart.load());
  uint32_t fishingAge = (state >> TARGET_SHIFT) && elapsedFishing > 0 ? elapsedFishing : 0;
  bool held = qteHeld.load();
  int taps = qteTaps.load();
  uint32_t actionAge = held || taps ? millis()-qteActionStart.load() : 0;
  int round = qteRound.load();
  int challenge = round < aquarium::QTE_ROUNDS ? aquarium::qteType(qteSequence.load(), round) : 0;
  uint32_t renderStart = micros();
  aquarium::render(start, state, fishingAge, hasFed.load(), lastFeed.load(), waitMs() > 0,
                   round, qteMisses.load(), held, taps, actionAge, challenge);
  uint32_t renderEnd = micros();
  int bytesSent = aquarium::present();
  uint32_t presentEnd = micros();
  uint32_t elapsed = millis() - start;
  delay(elapsed < 33 ? 33 - elapsed : 1);
  static uint32_t sampleStart = 0, frames = 0, bytes = 0;
  static uint64_t renderUs = 0, presentUs = 0, windows = 0;
  ++frames;
  bytes += bytesSent;
  renderUs += static_cast<uint32_t>(renderEnd - renderStart);
  presentUs += static_cast<uint32_t>(presentEnd - renderEnd);
  windows += aquarium::lastWindowCount;
  uint32_t duration = millis() - sampleStart;
  if (duration >= 1000) {
    uint32_t fps10 = frames * 10000 / duration;
    frameStats.store(static_cast<int>((fps10 << 17) | (bytes / frames)));
    uint32_t renderMs = min(static_cast<uint32_t>(renderUs / frames / 1000), 255u);
    uint32_t presentMs = min(static_cast<uint32_t>(presentUs / frames / 1000), 1023u);
    frameTiming.store(static_cast<int>(((windows / frames) << 18) | (presentMs << 8) | renderMs));
    sampleStart = millis();
    frames = bytes = 0;
    renderUs = presentUs = windows = 0;
  }
}
