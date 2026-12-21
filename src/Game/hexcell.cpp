#include "va.h"

#include "hexcell.h"

#include "cmbtmgr.h"
#include "terrain.h"

hexcell::hexcell()
{
    obstacleIndex = -1;
    attributes = 0;
    armyGroup = NO_COMBAT_STACK;
    armyIndex = NO_COMBAT_STACK;
    partOfDouble = -1;
    iBodiesInHex = 0;
    mouse_shaded = 0;
    background_offset = -1;
}

army* hexcell::get_army() const
{
    return HasArmy() ? &gpCombatManager->Armies[armyGroup][armyIndex] : NULL;
}

army* hexcell::get_dead_army(int i) const
{
    return deadArmyGroup[i] < 0
               ? NULL
               : &gpCombatManager->Armies[deadArmyGroup[i]][deadArmyIndex[i]];
}
