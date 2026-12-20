#ifndef HOMM3_HEXCELL_H
#define HOMM3_HEXCELL_H

#include "va.h"

#include "struct.h"

class army;

// One combat hex. A living stack and several fallen stacks can share it.
class hexcell {
public:
    enum TAttributes {
        IS_OBSTACLE_ORIGIN = 0x01,
        IS_BLOCKED = 0x02,
        IS_QUICKSAND = 0x04,
        IS_LANDMINE = 0x08,
        IS_FIREWALL = 0x10,
        IS_STONEWALL = 0x20,
        IS_OBSTACLIZED = IS_OBSTACLE_ORIGIN | IS_BLOCKED | IS_QUICKSAND
                         | IS_LANDMINE | IS_FIREWALL | IS_STONEWALL,
        IS_MAGIC_OBSTACLE = IS_QUICKSAND | IS_LANDMINE | IS_FIREWALL
                            | IS_STONEWALL
    };

    // Pixel coordinates. The next row starts at hexBRY. The bottom
    // tip of this hex extends to fullHexBRY.
    short refX;
    short refY;
    short hexULX;
    short hexULY;
    short hexBRX;
    short hexBRY;
    short fullHexBRY;
    unsigned int attributes;
    int obstacleIndex;
    // A negative side means the hex is empty.
    signed char armyGroup;
    signed char armyIndex;
    // A double-wide stack uses 0 in its left hex and 1 in its right,
    // regardless of the direction it faces. Other stacks use -1.
    signed char partOfDouble;
    // Each body has a side, slot and, for wide creatures, a half.
    // remove_corpse shifts all three arrays together.
    enum { MAX_BODIES = 14 };
    int iBodiesInHex;
    signed char deadArmyGroup[MAX_BODIES];
    signed char deadArmyIndex[MAX_BODIES];
    signed char deadPartOfDouble[MAX_BODIES];
    // SeedCombatPosition marks reachable anchors and the second hex
    // of each possible double-wide position separately.
    bool bValidMove;
    bool front_move;
    unsigned char mouse_shaded;
    // Slot in the saved background, 45 pixels wide. Use -1 for none.
    signed char background_offset;
    SLimitData obstacleLimitData;
    SLimitData cloudLimitData;

    hexcell();
    army* get_army() const;
    army* get_dead_army(int i) const;

    bool HasArmy() const;

    SLimitData limits() const
    {
        return SLimitData(hexULX, hexULY, hexBRX, fullHexBRY);
    }
};

inline bool hexcell::HasArmy() const
{
    return armyGroup >= 0;
}

#endif
