#ifndef ERA_BATTLE_TURNS_H
#define ERA_BATTLE_TURNS_H

#include "era_battle_memory.h"

namespace Era {

// Selecting the next stack can advance the round before the previous order's
// after event. A stack keeps its number, so another one in its place differs.
struct ActionRecord {
    int actor, target, order, hex;
    bool active;
};

struct BattleTurns {
    int round, turn;
    ActionRecord action;
    int castDepth, turnGroup, turnIndex, turnGeneration;
    bool answering;
    int savedQuick, savedAutoSpells;
    bool finishing;
};
}

#endif
