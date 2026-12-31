#ifndef HOMM3_ERA_SHOP_H
#define HOMM3_ERA_SHOP_H
#include "armygrp.h"

class hero;

namespace Era {
struct UpgradeVisit {
    const char* title;
    int creatures[4];
    // The price as a percentage, or -1 if this army has no eligible stacks.
    int quote(const hero* who, int (&targets)[armyGroup::ARMY_GROUP_SLOT_COUNT]) const;
    bool offer(hero* who, bool human) const;
};
float hillRate(const hero* who, int level);

// The recruitment window, AI trade calculation and final debit all call
// GetMonsterCost. Use the same price throughout one external visit.
class Recruitment {
    int m_previous;
public:
    explicit Recruitment(const hero* who);
    ~Recruitment();
    static int gold(int fullPrice);
};
}
#endif
