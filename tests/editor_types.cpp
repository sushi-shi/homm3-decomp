#include "Editor/Player.h"
#include "Editor/Town.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/VictoryCondition.h"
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
