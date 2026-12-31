#ifndef HOMM3_ERA_BATTLE_MEMORY_H
#define HOMM3_ERA_BATTLE_MEMORY_H

#include "era_store.h"

namespace Era {
struct BattleTurns;

// BattleTurns::round and turn while a battle is set up.
enum { BeforeFirstRound = -1 };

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
