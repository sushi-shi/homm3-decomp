#ifndef HOMM3_ERA_BATTLE_MEMORY_H
#define HOMM3_ERA_BATTLE_MEMORY_H

#include "era_store.h"

#include <vector>

namespace Era {
struct Listener;
struct MemoryEdit;
struct BattleRow;
struct BattleStack;
struct BattleTurns;
struct BattleAction;

// An inner battle can reuse every side and slot of the enclosing fight.
// Keep individual marks with their attempt and the matching spawn.
struct RoundMark {
    int side, slot, generation;
    unsigned profile;
    int flags;
    char module[65];
};

// One scope per encounter. A nested battle hides the outer rows until it
// returns. Discarding an attempt invalidates any outstanding snapshots.
class BattleStorage {
    static BattleStorage* s_active;
    BattleStorage* m_outer;
    BattleRow* m_rows;
    BattleTurns* m_turns;
    std::vector<RoundMark> m_marks;
    Store::BattleValues m_fields;
    unsigned m_id;

    void clear();
    BattleRow* find(const Listener& who) const;
    BattleStorage(const BattleStorage&);
    void operator=(const BattleStorage&);
    friend class BattleMemory;
public:
    BattleStorage();
    ~BattleStorage();
    static BattleTurns& turns();
    static unsigned serial();
    bool active() const { return s_active == this; }
    bool hasTurns() const { return m_turns != 0; }
    enum { StrikeMark = 1, OrderMark = 2 };
    static int marked(const Listener& who, const BattleStack& stack);
    static void mark(const Listener& who, const BattleStack& stack, int flags);
    static std::vector<RoundMark>& marks();
    // The numbers that rules keep for this battle, NULL outside of one.
    static Store::BattleValues* fields() { return s_active ? &s_active->m_fields : 0; }
    void retry();
    void takeOpening(BattleStorage& pending);
    bool deferRewards(BattleStorage& pending);
};

// Snapshot, preflight and commit use the same listener and attempt. The
// caller owns the edit arrays through commit. Recheck current() after
// callbacks, then commit with the other edits before any further dispatch.
class BattleMemory {
    const Listener& m_who;
    const unsigned m_generation, m_index;
    const int m_event;
    BattleStorage* m_owner;
    unsigned m_id, m_revision;
    BattleRow* m_pending;
    const BattleAction* m_follow;
    const MemoryEdit* m_edits[2];
    const BattleStack* m_target;
    const MemoryEdit* m_mark;

    BattleMemory(const BattleMemory&);
    void operator=(const BattleMemory&);
public:
    BattleMemory(const Listener& who, int* left, int* right);
    bool sameAttempt() const;
    bool current() const;
    // A listener can defer one order's actor and target to the next stack.
    bool recall(BattleStack& actor, BattleStack& target);
    void defer(const BattleAction& order) { m_follow = &order; }
    int mark(const BattleStack& target) const;
    bool prepare(const MemoryEdit* left, const MemoryEdit* right,
                 const BattleStack* target = 0, const MemoryEdit* mark = 0);
    void commit();
};
}

#endif
