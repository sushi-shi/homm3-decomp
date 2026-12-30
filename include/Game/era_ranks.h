#ifndef HOMM3_ERA_RANKS_H
#define HOMM3_ERA_RANKS_H

#include "era_troops.h"

class hero;
class heroWindow;
class town;
class army;
class armyGroup;
class combatManager;

namespace Era {
// Option 900, including a temporary activation for a fight with guards.
bool battleRanks();
// The troops of a place with their experience, for a calculation.
struct Formation {
    int type, count, xp, standard, banners;
};
void configureRanks(bool playing);
int training(const armyGroup& group, int slot, int& maximum);
// What a stack needs for rank ten. The most that it can hold is more.
int rankTen(armyGroup& group, int slot);
void setTraining(armyGroup& group,int slot,int experience);
int rankOf(int unit,int experience);
int slotRank(armyGroup& group, int slot);
}
#endif
