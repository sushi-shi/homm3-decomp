#ifndef HOMM3_ERA_BUILDINGS_H
#define HOMM3_ERA_BUILDINGS_H

#include "town.h"

namespace Era {
// A floor of the mage guild. It takes a number below 0 for one as well, which
// Catalog::buildingMageGuild() does not.
inline bool guildFloor(int building) { return building <= MAGE_GUILD5_ID; }
// A dwelling, by the number of the building: the plain ones and then the
// upgraded ones. Catalog::townDwellingUpgraded() asks by the number of a dwelling.
inline bool housesCreatures(int building) { return building >= DWELLING_0_ID && building <= DWELLING_6_UPG_ID; }
inline bool housesUpgraded(int building) { return building >= DWELLING_0_UPG_ID; }
}

#endif
