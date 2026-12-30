#ifndef HOMM3_ERA_NIGHT_H
#define HOMM3_ERA_NIGHT_H

class hero;
class army;
class armyGroup;
class combatManager;
struct type_point;

namespace Era {
struct Listener;
struct NightSite;
struct Company;
void readCompany(Company& row, hero* owner, int slot);
bool freeLand(const type_point& point);
bool plantNight(const type_point& point, const NightSite& site);
// Offers a hero what hides on a square. True if there was something, also if
// the hero declined it.
bool meetHidden(hero& who, const type_point& point);
void joinConflict(armyGroup& enemy);
bool openField();
void joinBattle(combatManager& battle);
void finishRescue();
class BattleMemory;
struct BattleAction;
struct RaidOrder;
// Combat sounds are eight-character resource stems in the .82M archive.
void launchCombatSample(const char* stem);
// How many assassins follow a hero.
int assassins(int heroId);
// They may strike again.
void rouseAssassins(int heroId);
void snapshotRaid(combatManager& battle, BattleAction& e);
bool validRaid(combatManager& battle, const BattleAction& e, const RaidOrder& raid);
void launchRaid(combatManager& battle, const BattleAction& e, const RaidOrder& raid, BattleMemory& cells);
struct BattleReward;
struct BattleRewardResult;
bool awardFollowers(const Listener& who, const BattleMemory& cells,
                    const BattleReward& e, const BattleRewardResult& r);
}
#endif
