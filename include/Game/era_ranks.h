#ifndef HOMM3_ERA_RANKS_H
#define HOMM3_ERA_RANKS_H

class hero;
class army;
class armyGroup;

namespace Era {
void resetRanks();
void grantTraining(armyGroup& group,int value,bool human=false);
void heroTraining(hero* who,int gain);
void configureRanks(bool halfSeventh, bool basic);
class RankMerge {
    int m_sources[7];
public:
    RankMerge();
    void absorb(int slot, int source);
    void combine(int slot, int other);
    void commit(armyGroup& target, armyGroup& source);
};
void addRanks(armyGroup& target, armyGroup& source, int index);
void splitRanks(armyGroup& src, int from, armyGroup& dest, int to, int newSize);
void swapRanks(armyGroup& src, int from, armyGroup& dest, int to);
void clearRank(armyGroup& group, int slot);
void syncRanks(armyGroup& group);
int training(armyGroup& group, int slot, bool train, int& maximum);
int veteran(armyGroup& group, int slot, int defeated, bool human);
void henchRank(army& stack,int experience,int banner);
bool releaseBanners(hero* who,int slot);
void returnTraining(armyGroup& group,int slot,int experience);
void prepareRank(army& stack, armyGroup* group);
int fightValue(int side);
void rewardAction(army* attacker, int before, army* defender, int returned);
int extraCounters(const army& stack);
int currentRank(const army& stack);
void rankSpell(army& attacker,bool after);
void adaptRank(army& stack);
int bannerDamage(const army& stack, int damage, bool preview);
bool rankControl(hero* who, int slot, bool right);
bool bannerOrders(hero* who, int action);
bool bannerSlot(hero* who, int slot, bool remove);
}
#endif
