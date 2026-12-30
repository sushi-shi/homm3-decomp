#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "fixed_ints.h"
#include "armygrp.h"

// The computer's exchange of troops counts stacks and their values in these.
#if HOMM3_FIX_BUGS
typedef i32 type_AI_troop_count;
typedef i64 type_AI_troop_value;
#else
// Retail bug: more than 32,767 troops in a stack turn into a negative
// number, and of more than 65,535 only the remainder is left. The computer
// then leaves such a stack behind, or takes the remainder and loses the rest.
typedef i16 type_AI_troop_count;
typedef i32 type_AI_troop_value;
#endif

// calculate_reserve sorts these stacks by value.
struct type_creature_value {
public:
    TCreatureType type;
    i32 value;
    type_AI_troop_count amount;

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
