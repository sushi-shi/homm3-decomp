#ifndef HOMM3_HEXCELL_H
#define HOMM3_HEXCELL_H

#include "struct.h"

class army;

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

    // Screen-space bounds initialized by combatManager::GenerateMap.
    // Names remain ordinal until drawing/hit-test readers establish the
    // individual edge roles; the seven geometry fields are shorts.
    short refX;
    short refY;
    short hexULX;
    short hexULY;
    short hexBRX;
    short hexBRY;
    short fullHexBRY;
    unsigned int attributes;
    int obstacleIndex;
    // Signed: get_army movsx-loads the pair and treats a negative side
    // as empty; the dead arrays hold 14 slots each and get_dead_army
    // indexes both by the same i.
    signed char armyGroup;
    signed char armyIndex;
    // Signed like the pair above: the ctor feeds all four -1 byte
    // fields from the SAME register as the int -1 (cl); an unsigned
    // declaration splits (uchar)-1 = 0xff into a separately
    // materialized constant.
    signed char partOfDouble;
    int iBodiesInHex;
    signed char deadArmyGroup[14];
    signed char deadArmyIndex[14];
    signed char deadPartOfDouble[14];
    // "This cell is reachable / interesting for the combat search":
    // ai_tactical's get_hypnotize_value skips any stack whose gridIndex
    // cell has it clear, right after seeding the search.
    bool bValidMove;
    // Set for the TAIL hex of a two-hex stack while its anchor hex gets
    // bValidMove: searchArray::SeedCombatPosition marks the two halves
    // through the two different bytes. Name pending a writer.
    bool front_move;
    unsigned char mouse_shaded;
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
