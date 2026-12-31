#ifndef HOMM3_ERA_DEPLOY_H
#define HOMM3_ERA_DEPLOY_H

class combatManager;

namespace Era {
// Where the seven places of either side stand when a battle is set up.
struct OpeningFormation {
    enum { SidePlaces = 7, Places = 2 * SidePlaces };
    int hex[Places];
    OpeningFormation(const combatManager& battle, bool surrounded);
};
}
#endif
