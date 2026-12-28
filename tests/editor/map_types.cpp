// The numbers that the map editor's types share with map files and tables.
#include <type_traits>

#include "secondaryskill.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Player.h"
#include "Editor/Town.h"
#include "Editor/VictoryCondition.h"
#include "Editor/rmg.h"

// Unowned objects have a distinct sentinel outside the eight playable colours.
static_assert(sizeof(TPlayer) == 4 && ePlayerNone == -1);
static_assert(ePlayerFirst == 0 && ePlayerLast == 7);
static_assert(std::is_same_v<decltype(&TTown::getAlignment), TPlayer (TTown::*)() const>);
static_assert(sizeof(TSkillMastery) == 4 && eMasteryBasic == 1 && eMasteryExpert == 3);

// The seven town tiers and the two dwelling tables use separate indices.
static_assert(sizeof(TTown::TGeneratorType) == 4);
static_assert(TTown::eGeneratorFirst == 0 && TTown::eGeneratorLast == 6);
static_assert(sizeof(TGenerator::TGenerator1Type) == 4 && TGenerator::s_kNumGenerator1Types == 80);
static_assert(sizeof(TGenerator::TGenerator4Type) == 4 && TGenerator::s_kNumGenerator4Types == 2);
static_assert(CREATURE_GENERATOR_1_FIRST == 0 && CREATURE_GENERATOR_1_LAST == 79);
static_assert(CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX == 0 && CREATURE_GENERATOR_4_GOLEM_FACTORY == 1);
static_assert(std::is_same_v<decltype(&TGenerator::getGenerator1Type),
                             ECreatureGenerator1Type (TGenerator::*)() const>);
static_assert(std::is_same_v<decltype(&TGenerator::getGenerator4Type),
                             ECreatureGenerator4Type (TGenerator::*)() const>);

// The editor writes each upgrade choice as its zero-based index.
static_assert(sizeof(TVCUpgradeTown::THallLevel) == 4 && sizeof(TVCUpgradeTown::TCastleLevel) == 4);
static_assert(VICTORY_HALL_TOWN == 0 && VICTORY_HALL_CITY == 1 && VICTORY_HALL_CAPITOL == 2);
static_assert(VICTORY_CASTLE_FORT == 0 && VICTORY_CASTLE_CITADEL == 1 && VICTORY_CASTLE_CASTLE == 2);
static_assert(std::is_same_v<decltype(&TVCUpgradeTown::getHallLevel),
                             EVictoryHallLevel (TVCUpgradeTown::*)() const>);
static_assert(std::is_same_v<decltype(&TVCUpgradeTown::getCastleLevel),
                             EVictoryCastleLevel (TVCUpgradeTown::*)() const>);

// The request can ask for random water and adjust the monster strength.
// Only resolved values reach the generator's tables.
static_assert(sizeof(TRmgWaterContent) == 4 && sizeof(TRmgMonsterStrength) == 4);
static_assert(std::is_same_v<decltype(type_map_generator::m_waterContent), type_map_water>);
static_assert(std::is_same_v<decltype(type_random_map_generator::m_waterContent), const TRmgWaterContent>);
static_assert(std::is_same_v<decltype(type_random_map_generator::m_monsterStrength), const TRmgMonsterStrength>);
static_assert(!std::is_constructible_v<TRmgWaterContent, type_map_water>);
static_assert(!std::is_constructible_v<TRmgMonsterStrength, i32>);
static_assert(!std::is_convertible_v<TRmgWaterContent, i32>);
static_assert(!std::is_convertible_v<TRmgMonsterStrength, i32>);
