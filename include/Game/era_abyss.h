#ifndef HOMM3_ERA_ABYSS_H
#define HOMM3_ERA_ABYSS_H

#include "adventureobjecttype.h"

class NewmapCell;

// Objects_CommonHotaObjectsPack.era, a plugin of WoG: three places of Horn of the Abyss, and
// one of RMG_CustomizeObjectProperties.era, a market for spells.
// They use numbers of the game's scenery, which has no entrances. What they
// do stands in era/rules/scenario/abyss.luau.
namespace Era {
const TAdventureObjectType Warehouse = TERRAIN_RIVER_4, AbyssPlace = TERRAIN_ROAD_1;
enum { Colosseum = 2, Gazebo = 6, SpellMarket = 12 };

// What a warehouse holds: from 0 to 6, or 7 for Mithril, and how much.
bool isWarehouse(const NewmapCell* cell);
int warehouseKind(const NewmapCell* cell);
int warehouseStock(const NewmapCell* cell);
// New goods. Every player may come again. False for more than it can hold.
bool fillWarehouse(NewmapCell* cell, int kind, int amount);
// The player takes all of it. Returns the amount.
int emptyWarehouse(NewmapCell* cell, int player);
}
#endif
