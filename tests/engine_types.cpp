#include "army.h"
#include "castle.h"
#include "findpath.h"
#include "game.h"
#include "netmsg.h"
#include "victorylossconditions.h"
#include "same_type.h"
#include <stddef.h>

namespace {

// The game stores the two town upgrades in separate bytes.
static_assert(sizeof(VictoryConditionStruct::HallLevel) == 1);
static_assert(sizeof(VictoryConditionStruct::CastleLevel) == 1);

// Complete uses one byte for a moving hero and a full ID for a teleport.
static_assert(sizeof(THeroID) == 4 && eHeroNone == -1);
static_assert(sizeof(CMCMoveHero) == 28 && sizeof(CMCTeleportHero) == 28);
static_assert(sameType<decltype(CMCMoveHero::m_heroId), unsigned char>);
static_assert(sameType<decltype(CMCMoveHero::m_dir), signed char>);
static_assert(sameType<decltype(CMCTeleportHero::m_heroId), THeroID>);

// Peers copy the entire condition into a victory or defeat message.
static_assert(sizeof(CPlayerWonMsg) == 100 && sizeof(CPlayerLostMsg) == 60);
static_assert(offsetof(VictoryConditionStruct, HeroID) == 52);
static_assert(offsetof(LossConditionStruct, HeroID) == 28);

static_assert(eCreatureNone == -1 && eTownNeutral == -1);
static_assert(sizeof(armyGroup) == 56);
static_assert(sameType<decltype(armyGroup::armies), TCreatureType[7]>);
static_assert(sameType<decltype(town::townType), signed char>);
static_assert(sameType<decltype(&game::GetHero), hero* (game::*)(THeroID)>);
static_assert(sameType<decltype(&armyGroup::CanJoin),
                       int (armyGroup::*)(TCreatureType) const>);
static_assert(sameType<decltype(GetBuildingName), const char*(TTownType, int)>);

// Adventure and combat paths share storage but use different direction codes.
static_assert(sizeof(pathCell) == 30 && MAP_DIRECTION_COUNT == 8);
static_assert(COMBAT_DIRECTION_COUNT == 6 && COMBAT_DIRECTION_WIDE_COUNT == 8);
static_assert(sameType<decltype(&searchArray::get_map_step),
                       EMapDirection (searchArray::*)(long) const>);
static_assert(sameType<decltype(&searchArray::get_combat_step),
                       ECombatDirection (searchArray::*)(long) const>);
static_assert(sameType<decltype(&army::GetAdjacentCellIndex),
                       int (army::*)(int, ECombatDirection) const>);
static_assert(sameType<decltype(&army::get_controlling_side),
                       ECombatSide (army::*)() const>);
static_assert(sameType<decltype(army::facing), EFacing>);

// A saved cell has a signed object reference and four bytes per drawing
// entry. Placement and erase replay use the full row number.
static_assert(sizeof(CellObjectRef) == 2 && sizeof(DrawObjectIndex) == 2);
static_assert(sizeof(MapObjectTypeIndex) == 2 && sizeof(CachedObjectTypeIndex) == 2);
static_assert(sizeof(PlacedObjectId) == 4 && sizeof(AttackingObjectRef) == 4);
static_assert(sizeof(NewmapCell) == 38 && sizeof(NewmapCell::TObjectCell) == 4);
static_assert(offsetof(NewmapCell::TObjectCell, Height) == 3);
static_assert(sameType<decltype(NewmapCell::placedObject), CellObjectRef>);
static_assert(sameType<decltype(NewmapCell::TObjectCell::ObjectIndex), DrawObjectIndex>);
static_assert(sameType<decltype(CObject::TypeID), MapObjectTypeIndex>);
static_assert(sameType<decltype(&NewfullMap::PlaceObject),
                       int (NewfullMap::*)(PlacedObjectId, bool)>);
static_assert(sameType<decltype(&NewfullMap::objectTypeAt),
                       CObjectType& (NewfullMap::*)(MapObjectTypeIndex)>);
static_assert(!__is_convertible_to(DrawObjectIndex, MapObjectTypeIndex));
static_assert(!__is_convertible_to(MapObjectTypeIndex, PlacedObjectId));
static_assert(!__is_constructible(PlacedObjectId, int));
static_assert(!__is_constructible(DrawObjectIndex, int));
static_assert(!__is_constructible(MapObjectTypeIndex, int));
// The save reader copies drawing entries verbatim. Erase IDs use a Win32 long.
static_assert(__is_trivially_copyable(NewmapCell::TObjectCell));
static_assert(sizeof(long) == 4);

}
