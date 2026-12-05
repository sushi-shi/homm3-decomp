// CodeView ai_creature_value.h owns this value type and its comparisons.
#ifndef HOMM3_AI_CREATURE_VALUE_H
#define HOMM3_AI_CREATURE_VALUE_H

#include "va.h"

#include "armygrp.h"

// Dreamcast records this exact 12-byte sort key; retail calculate_reserve
// copies it three dwords at a time and compares the value at +4.
// The DC decorated comparison publics encode bool (_N), despite their
// unsigned-byte debug storage records (ai_creature_value.h:29/35).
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
