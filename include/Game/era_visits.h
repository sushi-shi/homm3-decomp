#ifndef HOMM3_ERA_VISITS_H
#define HOMM3_ERA_VISITS_H

#include "era_actor.h"

class hero;
class NewmapCell;
struct type_point;

namespace Era {
enum MonsterOutcome { MonsterPending, MonsterDefeated, MonsterRecruited, MonsterFled };
void resolveMonsters(MonsterOutcome outcome, const type_point& point);

// One per DispatchEvent or adjacent encounter, including recursion. It tells
// whether the hero and the object of the visit still are what they were.
// Never keep a player, hero or map pointer between phases.
class AdventureVisit {
    MemoryActor m_actor;
    AdventureVisit* m_outer;
    MonsterOutcome m_resolution;
    int m_unit, m_count;
    int m_id, m_player, m_x, m_y, m_z, m_kind, m_subtype, m_instance, m_number, m_skill, m_day;
    bool m_standardMonster, m_active, m_human, m_finished;
    friend void resolveMonsters(MonsterOutcome, const type_point&);
    AdventureVisit(const AdventureVisit&);
    AdventureVisit& operator=(const AdventureVisit&);
    bool same(const NewmapCell& cell) const;
public:
    AdventureVisit(const hero& visitor, const NewmapCell& cell, const type_point& point, bool human);
    ~AdventureVisit();
    bool refresh(hero*& visitor, NewmapCell*& cell, bool requireObject = true) const;
    // A replay invalidates prior decisions. Only a combat return or a
    // fresh phase may bind the surviving visitor to the new attempt.
    bool resume(hero*& visitor, NewmapCell*& cell, bool requireObject = true);
    // The bindings of a building answer in place of the game. True lets
    // Complete handle the visit.
    bool use();
    // The well teaches after its ordinary effect.
    void well();
    // "refilled" after rules had the chance to put other goods into the pile.
    bool preparePile(hero*& h, NewmapCell*& cell, bool refilled = false);
    void finish();
};

// The Learning Stone's award before Learning.
int adventureExperience(const hero& visitor, const NewmapCell& cell);
}

#endif
