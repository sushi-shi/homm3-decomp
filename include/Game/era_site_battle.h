#ifndef HOMM3_ERA_SITE_BATTLE_H
#define HOMM3_ERA_SITE_BATTLE_H
class hero;
class army;
class combatManager;
struct type_point;
namespace Era {
struct Visit;
struct VisitResult;
bool siteFight(hero* who,const type_point& point,const Visit& e,const VisitResult& r);
int arenaTerrain(int current);
bool skipTactics();
bool skipMachines();
int siteHex(int side,int slot,int fallback);
int summonPosition(const combatManager& battle,int proposed,int side,int unit,int distance);
int hazard(int index,int& hex);
void siteRound(combatManager& battle);
int arenaObstacle(int index,int& hex);
void deploySite(combatManager& battle);
void siteAction(combatManager& battle,army* actor);
}
#endif
