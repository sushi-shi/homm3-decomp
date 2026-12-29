#ifndef ERA_ENCOUNTER_H
#define ERA_ENCOUNTER_H

#include "era_events.h"
#include "era_battle_memory.h"

class hero;
class armyGroup;

namespace Era {
struct RescueTroops {
    int type, count, left, enemy, enemies, slot, hex, generation;
};

// A visit or rescue prepares the next battle. Once it starts, even a
// plain encounter nested inside that battle needs its own empty arena.
class LandmarkBattle {
    static LandmarkBattle* s_frame;
    BattleStorage m_opening;
    friend class BattlePreparation;
    LandmarkBattle* previous;
    RescueTroops* m_rescue;
    bool m_claimed;
    const armyGroup* m_enemy;
    LandmarkBattle(const LandmarkBattle&);
    LandmarkBattle& operator=(const LandmarkBattle&);
public:
    BattleScene scene;
    const char* title;
    BattleTerrain start;
    int championGeneration;
    bool helped; // Allies were called into this battle.
    static LandmarkBattle* site();
    static RescueTroops* rescue();
    static LandmarkBattle* enter();
    static void leave(LandmarkBattle* frame);
    static void retry();
    friend void spreadGuards(armyGroup& guards);

    explicit LandmarkBattle(RescueTroops* rescue);
    LandmarkBattle(hero& who, const Visit& visit, const VisitResult& choice, armyGroup& enemy);
    ~LandmarkBattle();
};
}
#endif
