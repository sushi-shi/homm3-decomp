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
    signed char armyGroup;         // +0x18
    signed char armyIndex;         // +0x19
    // A double-wide stack uses 0 in its left hex and 1 in its right,
    // regardless of the direction it faces. Other stacks use -1.
    signed char partOfDouble;
    // Each body has a side, slot and, for wide creatures, a half.
    // remove_corpse shifts all three arrays together.
    enum { MAX_BODIES = 14 };
    int iBodiesInHex;             // +0x1c
    signed char deadArmyGroup[MAX_BODIES]; // +0x20
    signed char deadArmyIndex[MAX_BODIES]; // +0x2e
    signed char deadPartOfDouble[MAX_BODIES];  // +0x3c
    // SeedCombatPosition marks reachable anchors and the second hex
    // of each possible double-wide position separately.
    bool bValidMove;                // +0x4a
    bool front_move;                // +0x4b
    unsigned char mouse_shaded;
    // Slot in the saved background, 45 pixels wide. Use -1 for none.
    signed char background_offset;
    SLimitData obstacleLimitData; // +0x50
    SLimitData cloudLimitData;    // +0x60

    hexcell();
    army* get_army() const;
    army* get_dead_army(int i) const;

    bool HasArmy() const;

    DC_ADDRESS(0x087300, 0x44)
    DC_LOC(85, 2)
    SLimitData limits() const
    {
        return SLimitData(hexULX, hexULY, hexBRX, fullHexBRY);
    }
};
SIZE(hexcell, 0x70);

DC_ADDRESS(0x04cc68, 0xa)
DC_LOC(90, 2)
inline bool hexcell::HasArmy() const
{
    return armyGroup >= 0;
}

#endif  /* HOMM3_HEXCELL_H */
