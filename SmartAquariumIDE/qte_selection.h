#pragma once
#include <stdint.h>

namespace aquarium {
constexpr int QTE_ROUNDS = 3, QTE_POOL_SIZE = 5;

inline int qteType(int sequence, int round) {
  return (sequence >> (round * 3)) & 7;
}

// Shuffle the pool and pack the first three distinct challenges.
inline int selectQteSequence(uint32_t &state) {
  int pool[QTE_POOL_SIZE] = {0, 1, 2, 3, 4};
  for (int i = QTE_POOL_SIZE - 1; i > 0; --i) {
    state = state * 1664525u + 1013904223u;
    int j = (state >> 8) % (i + 1);
    int temp = pool[i]; pool[i] = pool[j]; pool[j] = temp;
  }
  int sequence = 0;
  for (int i = 0; i < QTE_ROUNDS; ++i) sequence |= pool[i] << (i * 3);
  return sequence;
}
}
