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
// Growth, rank policy and revival are chosen once per map.
void configureHenchmen();
void recordHench(const int* values);
bool henchState(int id,Henchman& n);
void resetHench(int id);
struct CampaignHero;
void carryHench(const CampaignHero& event, bool banner);
bool selectHench(hero* who,int slot,bool human,const army* field=0);
bool henchStats(hero* who,HenchStatsResult& r,bool human,int tactics=0,bool offer=false);
bool henchPanel(hero* who,bool right,bool ctrl=false);
bool handBanner(hero* who);
bool raiseHench(hero* who,bool human);
void askHench(hero* who,bool human);
void putHenchmen(combatManager& battle);
void henchAction(combatManager& battle);
void finishHenchmen(combatManager& battle);
void trainHenchmen(hero* attacker,hero* defender);
int henchDamage(const combatManager& battle,int damage);
bool isHench(const army* stack);
int henchGuards(const army* santa);
bool henchHint(const army* stack);
void henchHover(const combatManager& battle,int hex,char* text);
bool keepsSpell(int spell);
}
#endif
