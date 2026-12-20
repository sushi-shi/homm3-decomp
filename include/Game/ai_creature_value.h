#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "va.h"

#include "armygrp.h"

// calculate_reserve sorts these stacks by value.
struct type_creature_value {
public:
    TCreatureType type;
    long value;
    short amount;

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
