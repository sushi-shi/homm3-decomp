#ifndef HOMM3_ERA_DEPLOY_H
#define HOMM3_ERA_DEPLOY_H

class combatManager;

namespace Era {
// Where the seven places of either side stand when a battle is set up.
struct OpeningFormation {
    int hex[14];
    OpeningFormation(const combatManager& battle, bool surrounded);
};
}
#endif
