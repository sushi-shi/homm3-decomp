#ifndef HOMM3_ERA_DEPLOY_H
#define HOMM3_ERA_DEPLOY_H

#include "secondaryskill.h"

class combatManager;
class hero;

namespace Era {
// The effective ranks for one attempt, from SetupCombat through the
// last combat action. Skill slots and the adventure skill list stay intact.
class BattleSkills {
public:
    BattleSkills(hero* left, hero* right);
    ~BattleSkills();

private:
    hero* m_owner[2];
    signed char m_saved[2][kNumSecSkills];
};

// A complete plan before army::Init writes either side's occupied cells.
struct OpeningFormation {
    int hex[14];
    OpeningFormation(const combatManager& battle, bool surrounded);
};

struct BattleDeploy;
void commanderDeployment(BattleDeploy& e, const combatManager& battle, int side, bool bank);
void rescueDeployment(BattleDeploy& e);
void planArena(BattleDeploy& e);
void addSiteTroops(combatManager& battle, bool placed);
void reinforce(combatManager& battle);
// After initial field effects, before the first turn.
void fieldDeployment(combatManager& battle);
// After NextArmy, including quick combat. Simulated battles skip this stage.
void openedDeployment(const combatManager& battle);
}
#endif
