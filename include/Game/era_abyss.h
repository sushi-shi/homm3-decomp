#ifndef HOMM3_ERA_ABYSS_H
#define HOMM3_ERA_ABYSS_H

#include "fixed_ints.h"
#include "adventureobjecttype.h"

class hero;
class NewmapCell;

// Objects_CommonHotaObjectsPack.era, a plugin of WoG: three places of Horn of the Abyss, and
// one of RMG_CustomizeObjectProperties.era (era_spell_market.h).
// They use numbers of the game's scenery, which has no entrances.
namespace Era {
const TAdventureObjectType Warehouse = TERRAIN_RIVER_4, AbyssPlace = TERRAIN_ROAD_1;
enum { Colosseum = 2, Gazebo = 6, SpellMarket = 12 };

// At the start of a map. The number counts the places of one kind from 0.
void prepareAbyss(NewmapCell* cell, int number);
// Each week.
void refillAbyss(NewmapCell* cell);
// What a warehouse holds: from 0 to 6, or 7 for Mithril, and how much.
int warehouseKind(const NewmapCell* cell);
int warehouseStock(const NewmapCell* cell);
// The player takes all of it. Returns the amount.
int emptyWarehouse(NewmapCell* cell, int player);
// Shared by visit, weekly restock and both forms of the map hint.
int abyssVisitKey(const NewmapCell& entrance, int heroId);
const char* abyssMessage(int kind, int index);
void visitWarehouse(hero* who, NewmapCell* cell, bool human);
bool abyssHint(char* buffer, const NewmapCell* cell, const hero* who, int player, bool popup);
// For a computer's hero.
i32 abyssValue(const hero* who, const NewmapCell* cell);
// The name of a place, or NULL.
const char* abyssName(int type, int kind);
}
#endif
