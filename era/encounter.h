#ifndef ERA_ENCOUNTER_H
#define ERA_ENCOUNTER_H

#include "era_events.h"

class hero;
class armyGroup;

namespace Era {
// A site owns the battlefield rules only for the duration of its fight.
// Nested encounters must restore the enclosing arena.
class LandmarkBattle {
    LandmarkBattle* previous;
    LandmarkBattle(const LandmarkBattle&);
    LandmarkBattle& operator=(const LandmarkBattle&);
public:
    SiteBattle scene;
    SiteBattleResult start;
    int round;

    LandmarkBattle(hero& who, const Visit& visit, const VisitResult& choice, armyGroup& enemy);
    ~LandmarkBattle();
};
}
#endif
