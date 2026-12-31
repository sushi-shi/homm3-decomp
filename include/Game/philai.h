#ifndef HOMM3_PHILAI_H
#define HOMM3_PHILAI_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "herospec.h"
#include "primaryskill.h"

class hero;
class town;
class garrison;
class generator;
class NewmapCell;
class playerData;
struct TBlackMarket;
struct type_university;
struct type_point;

class philAI {
public:
    enum {
        ONE_ACTIVE_HERO = 1,
        TWO_ACTIVE_HEROES = 2,
        THREE_ACTIVE_HEROES = 3,
        FIRST_HOURGLASS_PHASE = 1,
        THIRD_HOURGLASS_PHASE = 3,
        SIXTH_HOURGLASS_PHASE = 6,
        LAST_HOURGLASS_PHASE = 9,
        TRAVEL_MANA_RESERVE = 20
    };

    philAI();
    void DoAI(i32 whichPlayer);
    void GetTurnAIVars(i32 whichPlayer);
};

// A decisive objective can justify taking an otherwise losing fight.
// Even one predicted defeat outweighs the usual rewards along a path.
const i32 AI_OBJECTIVE_VALUE = 5000000;
const i32 AI_DEFEAT_VALUE = -1000000000;
const i32 AI_DEFEAT_CUTOFF = AI_DEFEAT_VALUE / 2;
// An army the evaluator cannot simulate is never worth attacking.
const i32 AI_INVALID_ARMY_VALUE = -2000000000;

// Each primary skill point adds 1/40 of the army's base value.
const i32 AI_PRIMARY_SKILL_SCALE = 40;

// Trade for missing resources before a computer player pays for a purchase.
void AI_trade_resources(i32 playerId, const i32* costs, i32 number);

i32 AI_resource_cost(i32 player_id, const i32 resources[]);
i32 AI_resource_cost(const playerData* player, const i32 resources[]);
double value_of_experience(const hero* current_hero, const armyGroup& current_army);
void AI_set_hero_bonuses(hero* our_hero);
i32 AI_get_spell_value(const hero* our_hero, SpellID spell);
TSecondarySkill AI_choose_secondary_skill(const hero* our_hero,
                                         TSecondarySkill first,
                                         TSecondarySkill second,
                                         bool complex_choice);

i32 AI_value_of_event(const hero* current_hero, type_point point,
                      i32& move_cost);
i32 AI_value_of_event(const hero* current_hero, type_point point);
void AI_join_decision(hero* current_hero, TCreatureType creature,
                      i16 amount);

void AI_enter_town(hero* current_hero, town* current_town);
void AI_enter_garrison(hero* current_hero, garrison* our_garrison);
void AI_PurchaseCreatures(hero* current_hero, generator* current_generator);
void AI_RecruitRefugees(hero* current_hero, TCreatureType type, i16& number);
void AI_visit_black_market(hero* current_hero, TBlackMarket* black_market);
void AI_visit_hill_fort(hero* current_hero);
void AI_visit_university(hero* current_hero, type_university* university);
void AI_visit_war_factory(hero* current_hero);

#endif
