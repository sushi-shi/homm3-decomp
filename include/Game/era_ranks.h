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
// The army and the specific occupant that a dialog offered. A nested
// rank window may legitimately edit a banner before its parent closes.
class StackSelection {
    const armyGroup* m_group;
    int m_slot, m_key, m_owner, m_generation;
    Formation m_before;
    friend class SplitHint;
public:
    StackSelection(const armyGroup* group, int slot);
    bool current(const armyGroup* group, int slot, bool sameTraining = true) const;
};

// The split window previews both ranks before the player commits the transfer.
class SplitHint {
    StackSelection m_left, m_right;
    Troops::Load m_from, m_to;
    bool project(int left, int right, Formation after[2]) const;
public:
    SplitHint(const armyGroup& source, int from, const armyGroup& target, int to);
    void preview(int left, int right, int& leftXP, int& rightXP) const;
    void show(heroWindow& window, int label, int left, int right) const;
    bool confirm(armyGroup& source, int from, armyGroup& target, int to, int right) const;
};
int training(const armyGroup& group, int slot, int& maximum);
// What a stack needs for rank ten. The most that it can hold is more.
int rankTen(armyGroup& group, int slot);
bool releaseBanners(hero* who,int slot);
bool releaseBanners(const armyGroup& group, int slot);
void setTraining(armyGroup& group,int slot,int experience);
int rankOf(int unit,int experience);
// The number of a stack, with the marks of its experience and of its banners in a
// line above it.
void showCount(class heroWindow& window,int label,const armyGroup& group,int slot,char* text);
int slotRank(armyGroup& group, int slot);
// Return one equipped copy to its hero when the backpack has room.
bool takeBanner(hero* who, int slot);
}
#endif
