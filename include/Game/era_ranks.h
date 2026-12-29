#ifndef HOMM3_ERA_RANKS_H
#define HOMM3_ERA_RANKS_H

class hero;
class heroWindow;
class town;
class army;
class armyGroup;
class combatManager;

namespace Era {
struct TrainingPolicy;
struct ScenarioResult;
void trainingRates(TrainingPolicy& rates, bool* custom = 0);
// Option 900, including a temporary activation for a fight with guards.
bool battleRanks();
void resetRanks();
void grantTraining(armyGroup& group, int value);
void heroTraining(hero* who,int gain);
void creditExperience(hero* who, int award, int credited);
int settleExperience(hero* who);
// A battle between two armies runs from here to the end of the scope. Stacks
// learn with their hero only then.
struct TrainingFrame;
class FieldTraining {
    TrainingFrame* m_frame;
    town* m_city;
    FieldTraining(const FieldTraining&);
    void operator=(const FieldTraining&);
public:
    FieldTraining(hero* left, hero* right, town* city, bool human);
    ~FieldTraining();
    void prepared();
    void retry();
    void finish(bool retain, int winner = -1);
};
// Temporary copies of v43 data. No pointers or generations are serialized.
struct Formation {
    int type, count, xp, standard, banners;
};
struct StackChangeResult;

// An AI exchange can include several swaps and purchases. Only the outer
// owner settles the final armies. Discarding a trial never writes a row.
class RankTrade {
    RankTrade* m_parent;
    armyGroup* m_groups[2];
    Formation m_pool[14];
    RankTrade(const RankTrade&);
    void operator=(const RankTrade&);
public:
    RankTrade(armyGroup& first, armyGroup* second);
    ~RankTrade();
    static bool covers(const armyGroup& group);
    void commit(bool fresh = false);
};
void configureRanks(const ScenarioResult* rules);
bool beginRankRestore();
void restoreRank(int key);
class RankMerge {
    int m_sources[7];
public:
    RankMerge();
    void absorb(int slot, int source);
    void combine(int slot, int other);
    bool commit(const armyGroup& target, const armyGroup& after, const armyGroup* source = 0);
};
bool combineRanks(armyGroup& src, int from, armyGroup& dest, int to);
bool recruitRanks(armyGroup& group, int slot, int type, int count);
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
    bool project(int left, int right, StackChangeResult& result) const;
public:
    SplitHint(const armyGroup& source, int from, const armyGroup& target, int to);
    void preview(int left, int right, int& leftXP, int& rightXP) const;
    void show(heroWindow& window, int label, int left, int right) const;
    bool confirm(armyGroup& source, int from, armyGroup& target, int to, int right) const;
};
bool splitRanks(armyGroup& src, int from, armyGroup& dest, int to, int newSize, int joinedType = -1);
bool swapRanks(armyGroup& src, int from, armyGroup& dest, int to);
bool displaceTroops(armyGroup& src, int slot, int back, hero& dest, int to, int count);
void clearRank(armyGroup& group, int slot, bool departing = false);
void syncRanks(armyGroup& group);
bool reformArmy(armyGroup& group, const armyGroup& after);
int addStack(armyGroup& group, int type, int count, int slot);
void removeStack(armyGroup& group, int slot);
void cleanTownGarrison(town& city);
bool upgradeRank(armyGroup& group, int slot, int type);
void computerUpgradeRank(armyGroup& group, int slot, int type);
void placedRanks(hero& who);
void retrain(armyGroup& group, int slot, int type, int count = 0);
int training(const armyGroup& group, int slot, int& maximum);
// What a stack needs for rank ten. The most that it can hold is more.
int rankTen(armyGroup& group, int slot);
int veteran(armyGroup& group, int slot, int defeated, bool human);
void henchRank(army& stack,int experience,int banner);
bool releaseBanners(hero* who,int slot);
bool releaseBanners(const armyGroup& group, int slot);
void setTraining(armyGroup& group,int slot,int experience);
// HE:C0 of WoG with an experience, by the numbers of its modes.
enum TrainingMode { SetPoints = 2, AddPoints = 3, AddRanks = 4, SetRanks = 12 };
void changeTraining(armyGroup& group,int slot,int value,TrainingMode mode);
// HE:C0 with a creature and a number.
void setStack(armyGroup& group,int slot,int type,int count);
int rankOf(int unit,int experience);
// The number of a stack, with the marks of its experience and of its banners in a
// line above it.
void showCount(class heroWindow& window,int label,const armyGroup& group,int slot,char* text);
void prepareRank(army& stack, armyGroup* group);
void plainRank(army& stack);
void inheritRank(army& actor, const army& former);
// Battle experience: before an action, and before the next turn of a stack or
// after the battle.
void measureAction(army* actor, int action, int hex);
bool measuringRanks();
void recordCombatants(const army* actor, const army* target);
void rankLoss(const army& victim, int killed);
void rewardAction(bool over);
void recordVeterans(const combatManager& battle);
int extraCounters(const army& stack);
int currentRank(const army& stack);
int talentRank(const army& stack);
int slotRank(armyGroup& group, int slot);
int bannerKind(const army& stack);
void bareRank(army& stack);
bool rankControl(hero* who, int slot, bool right);
bool bannerOrders(hero* who, int action);
// Return one equipped copy to its hero when the backpack has room.
bool takeBanner(hero* who, int slot);
// The player drops the artifact in the hand on a stack. True when the stack has taken it.
bool dropOnStack(hero* who, int slot, int artifact);
}
#endif
