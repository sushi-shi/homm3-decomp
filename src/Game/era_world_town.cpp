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

int townBuilt(town& self, Call& c)
{
    if (unsigned(c.args[0]) > DWELLING_6_UPG_ID)
        return fault(c, "unknown building");
    return number(c, self.HasBuilding(c.args[0], false));
}

}
}
