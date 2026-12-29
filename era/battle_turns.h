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

// What the scripts keep for one stack.
struct MasterStack {
    int rays;           // Disrupting Rays of a Master on it
    int physical, shield; // Last reflected blow and the shield bearer's generation
    int burn;           // more fire from arrows
    int wallHealth, wallDamage; // actual increments from an adjacent Force Field
    int place;          // hex before a Teleport
    int berserk;        // turns of Berserk before the action
    int stone, rage, pace; // first-round bonuses still applied to this stack
    int weakness;       // one on the round of the cast
    bool servant;       // successful Animate Dead, leech still available
    bool blessed, precise;
    bool fireShield;    // a hero has cast it
};

struct MasterSide {
    bool battle[70], round[70];
    bool summoned, water, earth, animated, sacrificed;
    int alliedMorale, enemyMorale;
    int called[4];      // round of the last elementals: fire, earth, water, air
};

// The order whose end the scripts wait for.
struct MasterOrder {
    int side, order, hex, extra, pending;
    int rageStack, donor, life, obstacles;
    bool affected[42], blind[42];
};

// A fresh encounter has no spell history and no pending trap. Store the
// trap hex plus one, and identify a Mirth recipient by spawn generation.
struct BattleMastery {
    MasterStack stack[42];
    MasterSide team[2];
    MasterOrder order;
    int mines, incinerate;
    bool berserk, spread, called[4];
    int wall[187]; // obstacle index plus one, by anchor hex
    int walls, mirth, mirthRound, trap;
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
