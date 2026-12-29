#ifndef HOMM3_ERA_SITE_BATTLE_H
#define HOMM3_ERA_SITE_BATTLE_H
class hero;
class army;
class armyGroup;
class combatManager;
struct type_point;
namespace Era {
struct Visit;
struct VisitResult;
bool siteFight(hero* who,const type_point& point,Visit& e,const VisitResult& r);
// Starts an ordinary guarded fight when ally is -1. Only a stack deployed
// in the accepted attempt can supply permanent survivors.
int rescueFight(hero& who, const type_point& point, int enemy, int count,
                int ally, int aided, int& survivors);
void spreadGuards(armyGroup& guards);
bool cavernFight();
const char* arenaPicture(const char* standard);
bool siteFog();
const char* casterTitle(const hero* caster);
bool skipTactics(const hero* leader = 0);
bool skipMachines();
struct BattleDeploy;
void siteDeployment(BattleDeploy& e);
int summonPosition(const combatManager& battle,int proposed,int side,int unit,int distance);
int siteRetaliations(const army& stack);
struct BattleAction;
struct ScenePlan;
class BattleMemory;
class MemoryActor;
void snapshotScene(combatManager& battle, BattleAction& e);
bool validScene(combatManager& battle, const BattleAction& e, const ScenePlan& plan);
void applyScene(combatManager& battle, const BattleAction& e, const ScenePlan& plan,
                const BattleMemory& cells, const MemoryActor& map);
int arenaObstacle(int index,int& hex);
void deploySite(combatManager& battle);
struct GuardHex;
bool validReinforcements(const GuardHex* stacks);
struct BattleArrivals;
void placeArrivals(combatManager& battle, const BattleArrivals& plan);
}
#endif
