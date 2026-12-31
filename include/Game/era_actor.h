#ifndef HOMM3_ERA_ACTOR_H
#define HOMM3_ERA_ACTOR_H

namespace Era {
// Keep this identity from the snapshot through the last authority check.
// The caller additionally verifies the event's role, e.g. the visiting hero.
class MemoryActor {
    int m_actor, m_owner;
    unsigned m_mapEpoch, m_epoch;
    MemoryActor(int actor, int owner);
public:
    // A caller resuming after combat may take a fresh snapshot on this
    // map. Only current() validates the original actor and battle attempt.
    bool sameMap() const;
    bool current() const;
    static MemoryActor forMap();
    static MemoryActor forPlayer(int seat);
    static MemoryActor forHero(int id, int owner);
};
}

#endif
