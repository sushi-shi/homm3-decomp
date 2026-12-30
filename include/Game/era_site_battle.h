#ifndef HOMM3_ERA_SITE_BATTLE_H
#define HOMM3_ERA_SITE_BATTLE_H
class hero;
class combatManager;
struct type_point;
namespace Era {
// Starts an ordinary guarded fight when ally is -1. Only a stack deployed
// in the accepted attempt can supply permanent survivors.
int rescueFight(hero& who, const type_point& point, int enemy, int count,
                int ally, int aided, int& survivors);
int summonPosition(const combatManager& battle,int proposed,int side,int unit,int distance);
struct GuardHex;
bool validReinforcements(const GuardHex* stacks);
void placeArrivals(combatManager& battle, const GuardHex* stacks);
}
#endif
