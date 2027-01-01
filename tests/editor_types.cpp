#include "Editor/Player.h"
#include "Editor/Town.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/VictoryCondition.h"
#include "Editor/rmg.h"
#include "secondaryskill.h"
#include "same_type.h"

// Unowned objects have a distinct sentinel outside the eight playable colours.
static_assert(sizeof(TPlayer) == 4 && ePlayerNone == -1);
static_assert(ePlayerFirst == 0 && ePlayerLast == 7);
static_assert(sameType<decltype(&TTown::getAlignment), TPlayer (TTown::*)() const>);
static_assert(sizeof(TSkillMastery) == 4 && eMasteryBasic == 1 && eMasteryExpert == 3);

// The seven town tiers and the two dwelling tables use separate indices.
static_assert(sizeof(TTown::TGeneratorType) == 4);
static_assert(TTown::eGeneratorFirst == 0 && TTown::eGeneratorLast == 6);
static_assert(sizeof(TGenerator::TGenerator1Type) == 4 && TGenerator::s_kNumGenerator1Types == 80);
static_assert(sizeof(TGenerator::TGenerator4Type) == 4 && TGenerator::s_kNumGenerator4Types == 2);
static_assert(CREATURE_GENERATOR_1_FIRST == 0 && CREATURE_GENERATOR_1_LAST == 79);
static_assert(CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX == 0 && CREATURE_GENERATOR_4_GOLEM_FACTORY == 1);
static_assert(sameType<decltype(&TGenerator::getGenerator1Type),
                       ECreatureGenerator1Type (TGenerator::*)() const>);
static_assert(sameType<decltype(&TGenerator::getGenerator4Type),
                       ECreatureGenerator4Type (TGenerator::*)() const>);

// The editor writes each upgrade choice as its zero-based index.
static_assert(sizeof(TVCUpgradeTown::THallLevel) == 4);
static_assert(sizeof(TVCUpgradeTown::TCastleLevel) == 4);
static_assert(VICTORY_HALL_TOWN == 0 && VICTORY_HALL_CITY == 1 && VICTORY_HALL_CAPITOL == 2);
static_assert(VICTORY_CASTLE_FORT == 0 && VICTORY_CASTLE_CITADEL == 1 && VICTORY_CASTLE_CASTLE == 2);
static_assert(sameType<decltype(&TVCUpgradeTown::getHallLevel),
                       EVictoryHallLevel (TVCUpgradeTown::*)() const>);
static_assert(sameType<decltype(&TVCUpgradeTown::getCastleLevel),
                       EVictoryCastleLevel (TVCUpgradeTown::*)() const>);

// The request can ask for random water and adjust the monster strength.
// Only resolved values reach the generator's tables.
static_assert(sizeof(type_map_generator) == 80);
#ifndef _CPPLIB_VER
// It holds a std::string and vectors, whose sizes differ in newer libraries.
// ERA counts objects of each kind on the map and in each zone. Only
// the generator owns these containers. The map request is unchanged.
static_assert(sameType<decltype(TRmgCreature::id), TCreatureType>);
static_assert(sameType<decltype(TRmgCreature::town), TTownType>);
static_assert(sameType<decltype(&type_zone_def::choose_town), TTownType (type_zone_def::*)(u32)>);
static_assert(sameType<decltype(g_rmgCatalog), const TRmgCatalog*>);

using RmgKindCounts = std::map<TRmgKind, i32>;
static_assert(sizeof(type_random_map_generator) == 5344 + sizeof(RmgKindCounts) + sizeof(std::vector<RmgKindCounts>));
#endif
static_assert(sizeof(TRmgWaterContent) == 4 && sizeof(TRmgMonsterStrength) == 4);
static_assert(sameType<decltype(type_map_generator::m_waterContent), type_map_water>);
static_assert(sameType<decltype(type_random_map_generator::m_waterContent),
                       const TRmgWaterContent>);
static_assert(sameType<decltype(type_random_map_generator::m_monsterStrength),
                       const TRmgMonsterStrength>);
static_assert(!__is_constructible(TRmgWaterContent, type_map_water));
static_assert(!__is_constructible(TRmgMonsterStrength, i32));
static_assert(!__is_convertible_to(TRmgWaterContent, i32));
static_assert(!__is_convertible_to(TRmgMonsterStrength, i32));
