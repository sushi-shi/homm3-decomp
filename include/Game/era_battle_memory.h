#ifndef HOMM3_ERA_BATTLE_MEMORY_H
#define HOMM3_ERA_BATTLE_MEMORY_H

#include "era_store.h"

namespace Era {
struct BattleTurns;

// What stackGeneration answers for a stack that is not registered, and the
// number of the first one that is.
enum { NoStack = 0, FirstStack = 1 };
// BattleTurns::round and turn while a battle is set up, and its first round.
enum { BeforeFirstRound = -1, FirstRound = 0 };
// BattleStorage::serial outside of a battle, and the first of the attempts
// that an encounter counts for itself.
enum { NoAttempt = 0, FirstAttempt = 1 };

// One scope per encounter. A nested battle hides the outer rows until it
// returns. Discarding an attempt invalidates any outstanding snapshots.
class BattleStorage {
    static BattleStorage* s_active;
    BattleStorage* m_outer;
    BattleTurns* m_turns;
    Store::BattleValues m_fields;
    unsigned m_id;

    BattleStorage(const BattleStorage&);
    void operator=(const BattleStorage&);
public:
    BattleStorage();
    ~BattleStorage();
    static BattleTurns& turns();
    static unsigned serial();
    bool active() const { return s_active == this; }
    bool hasTurns() const { return m_turns != NULL; }
    // The numbers that rules keep for this battle, NULL outside of one.
    static Store::BattleValues* fields() { return s_active ? &s_active->m_fields : NULL; }
    void retry();
};

}

#endif
