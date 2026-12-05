// 3 functions in link order.
#include "va.h"

#include "hexcell.h"

#include "cmbtmgr.h"
#include "terrain.h"

VA(0x004e7150, 0x20)
DC_ADDRESS(0x0d60fc, 0x3a)
MAC_ADDRESS(0x1081cc, 0x2c)
DC_LOC(26, 10)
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

VA(0x004e7170, 0x3C)
DC_ADDRESS(0x0d6138, 0x3e)
MAC_ADDRESS(0x1081f8, 0x40)
DC_LOC(38, 2)
army* hexcell::get_army() const
{
    // Dreamcast hexcell.cpp:39 calls the canonical HexCell.h helper.
    if (HasArmy())
        return &gpCombatManager->Armies[armyGroup][armyIndex];
    return NULL;
}

VA(0x004e71b0, 0x4D)
DC_ADDRESS(0x0d6178, 0x44)
MAC_ADDRESS(0x108238, 0x44)
DC_LOC(43, 3)
army* hexcell::get_dead_army(int i) const
{
    if (deadArmyGroup[i] < 0)
        return NULL;
    return &gpCombatManager->Armies[deadArmyGroup[i]][deadArmyIndex[i]];
}
