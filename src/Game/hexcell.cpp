#include "hexcell.h"

#include "cmbtmgr.h"
#include "terrain.h"

hexcell::hexcell()
{
    int none = -1;
    obstacleIndex = none;
    attributes = 0;
    armyGroup = none;
    armyIndex = none;
    partOfDouble = none;
    iBodiesInHex = 0;
    mouse_shaded = 0;
    background_offset = none;
}

army* hexcell::get_army() const
{
    if (HasArmy())
        return &gpCombatManager->Armies[armyGroup][armyIndex];
    return NULL;
}

army* hexcell::get_dead_army(int i) const
{
    if (deadArmyGroup[i] < 0)
        return NULL;
    return &gpCombatManager->Armies[deadArmyGroup[i]][deadArmyIndex[i]];
}
