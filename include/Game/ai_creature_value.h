#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "fixed_ints.h"
#include "armygrp.h"

// calculate_reserve sorts these stacks by value.
struct type_creature_value {
public:
    TCreatureType type;
    i32 value;
    i16 amount;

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
