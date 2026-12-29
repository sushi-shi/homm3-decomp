#include "era_world_impl.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ------------------------------------------------------------------ Town

int townId(town& self, Call& c) { return number(c, self.id); }
int townName(town& self, Call& c) { return words(c, self.cName.c_str()); }
int townFaction(town& self, Call& c) { return number(c, self.townType); }
int townOwner(town& self, Call& c) { return number(c, owner(self.playerOwner)); }
int townVisitor(town& self, Call& c) { return number(c, findHero(self.occupyingHero) ? self.occupyingHero : -1); }
int townGarrison(town& self, Call& c) { return number(c, findHero(self.garrisonHero) ? self.garrisonHero : -1); }

int townHall(town& self, Call& c)
{
    return number(c, self.HasBuilding(HALL_CAPITOL_ID, false) ? 4 : self.HasBuilding(HALL_CITY_ID, false) ? 3
                     : self.HasBuilding(HALL_TOWN_ID, false) ? 2 : 1);
}

int townFort(town& self, Call& c)
{
    return number(c, self.HasBuilding(CASTLE_CASTLE_ID, false) ? 3 : self.HasBuilding(CASTLE_CITADEL_ID, false) ? 2
                     : self.HasBuilding(CASTLE_FORT_ID, false) ? 1 : 0);
}

int townX(town& self, Call& c) { return number(c, self.mapX); }
int townY(town& self, Call& c) { return number(c, self.mapY); }
int townZ(town& self, Call& c) { return number(c, self.mapZ); }
int townArmy(town& self, Call& c) { return number(c, armyOf(HeldByTown, self.id)); }

// The conditions that name a town leave its place empty to mean any town.
int townGoal(town& self, Call& c)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    switch (win.Type) {
    case eVCAccumulateCreature:
        return number(c, 1);
    case eVCUpgradeTown:
    case eVCBuildHolyGrailStruct:
    case eVCCaptureTown:
    case eVCTransportArtifact:
        return number(c, win.TownX < 0 ||
            (win.TownX == self.mapX && win.TownY == self.mapY && win.TownZ == self.mapZ));
    default:
        return number(c, 0);
    }
}

int townAllowed(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    return number(c, self.is_legal_building(type_building_id(c.args[0])));
}

int townForbid(town& self, Call& c)
{
    const int building = c.args[0];
    if (unsigned(building) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    if (!self.is_legal_building(type_building_id(building)) || self.HasBuilding(building, true))
        return refuse(c, "the building stands or was forbidden before");
    __int64 disabled = 0;
    for (int i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (i == building || !self.is_legal_building(type_building_id(i)))
            disabled |= bitNumber[i];
    self.set_legal_buildings(disabled);
    return Done;
}

int townBuilt(town& self, Call& c)
{
    if (unsigned(c.args[0]) > DWELLING_6_UPG_ID)
        return fault(c, "unknown building");
    return number(c, self.HasBuilding(c.args[0], false));
}

}
}
