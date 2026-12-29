#ifndef HOMM3_ERA_GARRISON_H
#define HOMM3_ERA_GARRISON_H

class hero;
class combatManager;
namespace Era {
void postGuards();
void growGuards();
void enterPass(int index, int terrain, bool human);
void leavePass(int index, hero* victor);
bool defendingPass();
int passObstacle(int index, int& hex);
bool passMine(int index, int& hex);
void defendPass(combatManager& battle);
}
#endif
