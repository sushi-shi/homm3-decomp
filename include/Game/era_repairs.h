#ifndef ERA_REPAIRS_H
#define ERA_REPAIRS_H
#include <string>
class hero;
class army;
class armyGroup;
class combatManager;
class generator;
class town;
namespace Era {
void classicRules(bool clear,const char* campaign=0,int number=0);
bool longDescription();
bool classicNotice();
bool rejectOutside(int x,int y,int left,int top,int width,int height);
int combatPrice(int unit);
int combatClamp(int damage);
int soloSpeed(int normal);
void checkSpeed();
bool waterBattle();
bool blockVisit(const hero& h);
int restoredGuildLimit(const town& city);
void repairMonsters();
void keymasterHint(char* text,int size,int color,int bit,bool popup);
bool limitGenerators(const generator& site,bool& personal);
std::string artifactDetails(int id,const char* text);
void regainTurn(army& stack);
bool meleeCommander(army& stack);
int tacticalChoice(combatManager& b,int spell,int hex);
enum Influence { MoraleAura, MoralePenalty, LuckAura, LuckPenalty };
int influence(const armyGroup* group,Influence kind,int* creature=0);
bool describeInfluence(const armyGroup* group,Influence kind,std::string& line);
bool expandedEquipment();
bool checkOwner();
int levelCap();
void limitExperience(hero& h);
bool levelNotice(int id);
bool workArtifact(hero& h,int slot,bool backpack,bool ask);
}
#endif
