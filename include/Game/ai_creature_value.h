#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "fixed_ints.h"
#include "armygrp.h"

// The computer's exchange of troops counts stacks and their values in these.
// The two names are this branch's own: the original code declares the counts
// as short and the values as long.
#if HOMM3_FIX_BUGS
typedef i32 ai_troop_count_t;
typedef i64 ai_troop_value_t;
#else
// Retail bug: more than 32,767 troops in a stack turn into a negative
// number, and of more than 65,535 only the remainder is left. The computer
// then leaves such a stack behind, or takes the remainder and loses the rest.
typedef i16 ai_troop_count_t;
typedef i32 ai_troop_value_t;
#endif

// calculate_reserve sorts these stacks by value.
struct type_creature_value {
public:
    TCreatureType type;
    i32 value;
    ai_troop_count_t amount;
    i32 troops;   // the whole number, for AI_arrange_army

    bool operator<(const type_creature_value& arg) const
    {
        return value < arg.value;
    }

    bool operator>(const type_creature_value& arg) const
    {
        return value > arg.value;
    }
};

#endif
