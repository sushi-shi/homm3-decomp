#include "army.h"
#include "castle.h"
#include "findpath.h"
#include "event_record.h"
#include "game.h"
#include "monframeinfo.h"
#include "netmsg.h"
#include "townmgr.h"
#include "victorylossconditions.h"
#include "same_type.h"
#include <stddef.h>

namespace {

// WoG hero equipment keeps Complete's 19 slots and 64 backpack entries.
static_assert(kNumArtifactSlots == 19 && HERO_BACKPACK_CAPACITY == 64);
static_assert(sameType<decltype(&game::readMapHeroSetups), bool (game::*)(TAbstractFile*, i32)>);

// A custom panorama still uses the original building records.
static_assert(sizeof(townObject) == 48);

// A cell reference and a template reference keep their original width.
static_assert(sizeof(NewmapCell::object_type_index) == 2);
static_assert(sizeof(CObjectType::m_mapTypeId) == 2);
static_assert(sizeof(NewmapCell::TObjectCell) == 4);
static_assert(sameType<decltype(&NewfullMap::setObjectType),
                       bool (NewfullMap::*)(CObject*, i32, i32, i32)>);

// Extended Object Limits allows 65535 boats. A replay refers to a slot,
// which remains stable even when the vector moves.
static_assert(sameType<decltype(boat::id), u16>);
static_assert(sameType<decltype(type_record_hide_boat::m_boatId), i32>);

// The game stores the two town upgrades in separate bytes.
static_assert(sizeof(VictoryConditionStruct::HallLevel) == 1);
static_assert(sizeof(VictoryConditionStruct::CastleLevel) == 1);

// Complete uses one byte for a moving hero and a full ID for a teleport.
static_assert(sizeof(THeroID) == 4 && eHeroNone == -1);
static_assert(sizeof(CMCMoveHero) == 28 && sizeof(CMCTeleportHero) == 28);
static_assert(sameType<decltype(CMCMoveHero::m_heroId), u8>);
static_assert(sameType<decltype(CMCMoveHero::m_dir), i8>);
static_assert(sameType<decltype(CMCTeleportHero::m_heroId), THeroID>);

// Peers copy the entire condition into a victory or defeat message.
static_assert(sizeof(CPlayerWonMsg) == 100 && sizeof(CPlayerLostMsg) == 60);
static_assert(offsetof(VictoryConditionStruct, HeroID) == 52);
static_assert(offsetof(LossConditionStruct, HeroID) == 28);

static_assert(eCreatureNone == -1 && eTownNeutral == -1);
// Appending rows must not move any Complete or WoG creature.
static_assert(kNumCreatureAndSiegeWeaponTypes == 197 && kMaxCreatureRows == 1024);
static_assert(sameType<decltype(akCreatureTypeTraits), const TCreatureTypeTraits (&)[kMaxCreatureRows]>);
static_assert(sameType<decltype(gMonFrameInfo), const SMonFrameInfo (&)[kMaxCreatureRows]>);
static_assert(sizeof(armyGroup) == 56);
static_assert(sameType<decltype(armyGroup::armies), TCreatureType[7]>);
static_assert(sameType<decltype(town::townType), i8>);
static_assert(sameType<decltype(&game::GetHero), hero* (game::*)(THeroID)>);
static_assert(sameType<decltype(&armyGroup::CanJoin),
                       i32 (armyGroup::*)(TCreatureType) const>);
static_assert(sameType<decltype(GetBuildingName), const char*(TTownType, i32)>);

// Adventure and combat paths share storage but use different direction codes.
static_assert(sizeof(pathCell) == 30 && MAP_DIRECTION_COUNT == 8);
static_assert(COMBAT_DIRECTION_COUNT == 6 && COMBAT_DIRECTION_WIDE_COUNT == 8);
static_assert(sameType<decltype(&searchArray::get_map_step),
                       EMapDirection (searchArray::*)(i32) const>);
static_assert(sameType<decltype(&searchArray::get_combat_step),
                       ECombatDirection (searchArray::*)(i32) const>);
static_assert(sameType<decltype(&army::GetAdjacentCellIndex),
                       i32 (army::*)(i32, ECombatDirection) const>);
static_assert(sameType<decltype(&army::get_controlling_side),
                       ECombatSide (army::*)() const>);
static_assert(sameType<decltype(army::facing), EFacing>);

}
