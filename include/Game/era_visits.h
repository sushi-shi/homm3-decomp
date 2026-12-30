#ifndef HOMM3_ERA_VISITS_H
#define HOMM3_ERA_VISITS_H

#include "era_actor.h"
#include "era_choices.h"

class hero;
class NewmapCell;
struct type_point;

namespace Era {
// The band that a visit to this square is about was beaten, has joined or has
// fled. Later on `bandEnd` tells it, BandEndNone if nothing of the kind.
void bandGone(BandEndNames end, const type_point& point);
int bandEnd(const type_point& point);

// One per DispatchEvent or adjacent encounter, including recursion. It tells
// whether the hero and the object of the visit still are what they were.
// Never keep a player, hero or map pointer between phases.
class AdventureVisit {
    MemoryActor m_actor;
    AdventureVisit* m_outer;
    BandEndNames m_band;
    int m_id, m_player, m_x, m_y, m_z, m_kind, m_subtype, m_instance, m_number, m_skill, m_day;
    bool m_active;
    friend void bandGone(BandEndNames, const type_point&);
    friend int bandEnd(const type_point&);
    AdventureVisit(const AdventureVisit&);
    AdventureVisit& operator=(const AdventureVisit&);
    bool same(const NewmapCell& cell) const;
public:
    AdventureVisit(const hero& visitor, const NewmapCell& cell, const type_point& point);
    ~AdventureVisit();
    bool refresh(hero*& visitor, NewmapCell*& cell, bool requireObject = true) const;
    // A replay invalidates prior decisions. Only a combat return or a
    // fresh phase may bind the surviving visitor to the new attempt.
    bool resume(hero*& visitor, NewmapCell*& cell, bool requireObject = true);
    // Whether the game knows the object. A building that a feature adds does
    // not become an ordinary Pyramid when the feature is off.
    bool known() const;
    // "refilled" after rules had the chance to put other goods into the pile.
    bool preparePile(hero*& h, NewmapCell*& cell, bool refilled = false);
};

// The Learning Stone's award before Learning.
int adventureExperience(const hero& visitor, const NewmapCell& cell);
}

#endif
