#ifndef ERA_ENCOUNTER_H
#define ERA_ENCOUNTER_H

namespace Era {
struct RescueTroops {
    int type, count, left, enemy, enemies, slot, hex, generation;
};

// A rescue prepares the next battle. Once it starts, even a plain encounter
// nested inside that battle needs its own empty field.
class LandmarkBattle {
    static LandmarkBattle* s_frame;
    LandmarkBattle* previous;
    RescueTroops* m_rescue;
    bool m_claimed;
    LandmarkBattle(const LandmarkBattle&);
    LandmarkBattle& operator=(const LandmarkBattle&);
public:
    static RescueTroops* rescue();
    static LandmarkBattle* enter();
    static void leave(LandmarkBattle* frame);
    static void retry();

    explicit LandmarkBattle(RescueTroops* rescue);
    ~LandmarkBattle();
};
}
#endif
