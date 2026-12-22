#ifndef HOMM3_ERA_HENCHMEN_H
#define HOMM3_ERA_HENCHMEN_H
class hero;
class army;
class combatManager;
namespace Era {
struct Henchman;
struct HenchSettings;
struct HenchStatsResult;
bool henchSettings(int id,HenchSettings& s);
bool henchState(int id,Henchman& n);
void resetHench(int id);
void carryHench(int id,bool load);
bool selectHench(hero* who,int slot,bool human);
bool henchStats(hero* who,HenchStatsResult& r,bool human);
bool henchPanel(hero* who,bool right,bool shift);
bool raiseHench(hero* who,bool human);
void askHench(hero* who,bool human);
void putHenchmen(combatManager& battle);
void finishHenchmen(combatManager& battle);
int henchDamage(const combatManager& battle,int damage);
bool isHench(const army* stack);
bool henchHint(const army* stack);
}
#endif
