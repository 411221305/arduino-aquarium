#include "../SmartAquariumIDE/qte_selection.h"
#include <cassert>
#include <set>

int main() {
  std::set<int> sequences;
  int seen = 0;
  for (uint32_t seed = 0; seed < 100000; ++seed) {
    uint32_t state = seed;
    int sequence = aquarium::selectQteSequence(state);
    int used = 0;
    for (int round = 0; round < aquarium::QTE_ROUNDS; ++round) {
      int type = aquarium::qteType(sequence, round);
      assert(type >= 0 && type < aquarium::QTE_POOL_SIZE);
      assert(!(used & (1 << type)));
      used |= 1 << type;
    }
    seen |= used;
    sequences.insert(sequence);
    uint32_t repeat = seed;
    assert(aquarium::selectQteSequence(repeat) == sequence);
  }
  assert(seen == 31);
  assert(sequences.size() == 60);
}
