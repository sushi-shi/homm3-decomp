#ifndef HOMM3_ERA_ACTOR_H
#define HOMM3_ERA_ACTOR_H

namespace Era {
struct Listener;
struct MemoryEdit;
class PendingMemory;

// Keep this identity from the snapshot through the last authority check.
// The caller additionally verifies the event's role, e.g. the visiting hero.
class MemoryActor {
    int m_actor, m_owner, m_x, m_y, m_z;
    unsigned m_mapEpoch, m_epoch;
    MemoryActor(int actor, int owner);
    const char* problem() const;
    friend bool readMemory(const Listener&, const MemoryActor&, int*);
    friend bool prepareMemory(const Listener&, const MemoryActor&, const int*, const MemoryEdit*, PendingMemory&, int);
public:
    // A caller resuming after combat may take a fresh snapshot on this
    // map. Only current() validates the original actor and battle attempt.
    bool sameMap() const;
    bool current() const { return problem() == 0; }
    static MemoryActor forMap();
    static MemoryActor forPlayer(int seat);
    static MemoryActor forHero(int id, int owner);
    static MemoryActor forTown(int id, int owner, bool neutral = false);
};
}

#endif
