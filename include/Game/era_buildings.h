#ifndef HOMM3_ERA_BUILDINGS_H
#define HOMM3_ERA_BUILDINGS_H

#include "town.h"

namespace Era {
// The five floors of a mage guild.
inline bool mageGuild(int building) { return building <= MAGE_GUILD5_ID; }
// Where creatures live, the plain dwellings and then the upgraded ones.
inline bool dwellingBuilding(int building) { return building >= DWELLING_0_ID && building <= DWELLING_6_UPG_ID; }
inline bool upgradedDwelling(int building) { return building >= DWELLING_0_UPG_ID; }
}

#endif
