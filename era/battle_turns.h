#ifndef ERA_BATTLE_TURNS_H
#define ERA_BATTLE_TURNS_H

#include "era_events.h"
#include "era_battle_memory.h"

namespace Era {

// Selecting the next stack can advance the round before the previous
// order's after event. Resolve these identities again at each boundary.
struct ActionRecord {
    BattleStack actor, target;
    int requested, order, hex;
    bool active, placement, morale;
};

// Undo the exact increment, even if the hero's Power or spell changes.
struct TimedStat {
    int spell, amount;
};

// Each spell mark belongs to the current occupant of this slot.
struct MasterStack {
    SpellMarks marks;
    int physical, shield, reflectSpell, burn;
    int wallHealth, wallDamage;
    TimedStat attack, defense, speed;
};

struct MasterSide {
    SpellHistory history;
    int alliedMorale, enemyMorale;
};

// A duration or a matching target does not prove that the order landed.
// Actual application and cancellation callbacks supply those facts.
struct MasterOrder {
    int side, order, hex, spell, actor, donor, life, obstacles;
    int removal, previousHex[42], before[42], removed[42];
    bool pending, affected[42];
};

// Index plus one distinguishes the first obstacle or hex from absence.
struct BattleMastery {
    MasterStack stack[42];
    MasterSide team[2];
    MasterOrder order;
    int mines, incinerate, probe, trap;
    int wall[187], walls;
};

struct BattleTurns {
    int round, turn, number;
    int leaper;
    ActionRecord action;
    BattleScrolls hand;
    BattleStack healer;
    BattleTreatment treatment;
    int castDepth, turnGroup, turnIndex, turnGeneration;
    bool answering;
    int savedQuick, savedAutoSpells;
    bool finishing;
    BattleMastery mastery;
};
}

#endif
