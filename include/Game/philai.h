#ifndef HOMM3_PHILAI_H
#define HOMM3_PHILAI_H

#include "armygrp.h"
#include "herospec.h"

class hero;
class town;
class garrison;
class generator;
class NewmapCell;
class playerData;
struct TBlackMarket;
struct type_university;
struct type_point;

// The Dreamcast class roster has no data members for this coordinator;
// its three public methods are the complete method roster.  Retail DoAI
// likewise uses `this` only to dispatch GetTurnAIVars.
class philAI {
public:
    enum {
        ONE_ACTIVE_HERO = 1,
        TWO_ACTIVE_HEROES = 2,
        THREE_ACTIVE_HEROES = 3,
        FIRST_HOURGLASS_PHASE = 1,
        THIRD_HOURGLASS_PHASE = 3,
        SIXTH_HOURGLASS_PHASE = 6,
        LAST_HOURGLASS_PHASE = 9
    };

    philAI();
    void DoAI(int whichPlayer);
    void GetTurnAIVars(int whichPlayer);
};

// Complete's computer-owner purchase wrapper, defined at 0x526d20 in
// philai.cpp. town::buy_building calls it before charging the resource row.
// No original name is known.
void AI_trade_resources(int playerId, const int* costs, int number);

long AI_get_spell_value(const hero* our_hero, SpellID spell);

// Dreamcast line 3834 publishes the reference-qualified
// move-cost parameter in the decorated name (`AAJ`) as well as the local and
// statement records. Complete retains the same register/stack ABI at
// 0x528040.
// Dreamcast and the SoD 3.1 jump table return long; Complete keeps int: as
// long, VC6 expands ValueOfPowerSchool into it (root inline cost 1878,
// retail needs 1851..1872) and AI_value_of_event drops to 98.48%.
int AI_value_of_event(const hero* current_hero, type_point point,
                      long& move_cost);
long AI_value_of_event(const hero* current_hero, type_point point);
void AI_join_decision(hero* current_hero, TCreatureType creature,
                      short amount);

void AI_enter_town(hero* current_hero, town* current_town);

void AI_enter_garrison(hero* current_hero, garrison* our_garrison);
void AI_PurchaseCreatures(hero* current_hero, generator* current_generator);
void AI_visit_black_market(hero* current_hero, TBlackMarket* black_market);
void AI_visit_hill_fort(hero* current_hero);
void AI_visit_university(hero* current_hero, type_university* university);
void AI_visit_war_factory(hero* current_hero);

#endif  /* HOMM3_PHILAI_H */
