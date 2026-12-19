#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "va.h"

#include "armygrp.h"

// calculate_reserve sorts these stacks by value.
//
// Evidence: Dreamcast records the 12-byte layout and both comparisons
// in ai_creature_value.h.
struct type_creature_value {
public:
    TCreatureType type;
    long value;
    short amount;

    DC_ADDRESS(0x037e28, 0xa)
    MAC_ADDRESS(0x03c048, 0x20)
    DC_LOC(29, 2)
    bool operator<(const type_creature_value& arg) const
    {
        return value < arg.value;
    }

    DC_ADDRESS(0x037e34, 0xa)
    DC_LOC(35, 2)
    bool operator>(const type_creature_value& arg) const
    {
        return value > arg.value;
    }
};

#endif
