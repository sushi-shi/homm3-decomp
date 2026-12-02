#include "va.h"

#include "army.h"
#include "cmbtmgr.h"
#include "findpath.h"
#include "hexcell.h"
#include "terrain.h"

VA(0x005239d0, 0x96)
DC_ADDRESS(0x10c918, 0x8a)
MAC_ADDRESS(0x13cd64, 0xe8)
int army::findPath(int fpTargetCellIndex, int maxMoves, unsigned char moveUnlimited, unsigned char literalTarget)
{
    if (!combatManager::validHex(fpTargetCellIndex))
        return 0;
    int moves;
    if (!gpCombatManager->m_creaturePlacement && !moveUnlimited)
        moves = getSpeed();
    else
        moves = 99;
    // Dreamcast path.cpp:36/40 names these two army header helpers.
    if (getSpellTime(SPELL_BIND))
        moves = 0;
    int group = getControllingSide();
    return gpSearchArray->findCombatPath(this, group, fpTargetCellIndex,
        gpCombatManager->m_creaturePlacement, moves, -1);
}

VA(0x00523a70, 0xA8)
DC_ADDRESS(0x10c9a4, 0x48)
MAC_ADDRESS(0x13ce4c, 0x9c)
unsigned char army::validPath(int destIndex, unsigned char literalTest)
{
    if (!combatManager::validHex(destIndex))
        return 0;
    if (!findPath(destIndex, getSpeed(), 0, literalTest))
        return 0;
    targetCellIndex = destIndex;
    return 1;
}

VA(0x00523b20, 0x89)
DC_ADDRESS(0x10c9ec, 0x7e)
MAC_ADDRESS(0x13cee8, 0xa8)
unsigned army::getAttackMask(int currIndex, int criteria, int literalTargetIndex) const
{
    int testCellIndex;
    unsigned char twoHex = static_cast<unsigned char>(is(creatureDoubleWide));
    unsigned bit = 1;
    unsigned mask = twoHex ? 0
        : (1 << COMBAT_DIRECTION_WIDE_UPPER) | (1 << COMBAT_DIRECTION_WIDE_LOWER);
    int dirs = twoHex ? 8 : 6;
    for (int i = 0; i < dirs; i++) {
        if (!validAttack(currIndex, i, criteria, literalTargetIndex, &testCellIndex))
            mask |= bit;
        bit <<= 1;
    }
    return mask;
}

VA(0x00523bb0, 0x1DF)
DC_ADDRESS(0x10ca6c, 0x18a)
MAC_ADDRESS(0x13cf90, 0x240)
int army::validAttack(int currIndex, int direction, int criteria, int literalIndex, int* testCellIndex) const
{
    if (!combatManager::validHex(currIndex))
        return 0;
    int other = currIndex;
    if (is(creatureDoubleWide)) {
        if (direction == COMBAT_DIRECTION_WIDE_UPPER) {
            *testCellIndex = getAdjacentCellIndex(currIndex,
                m_facing ? COMBAT_DIRECTION_NORTHEAST : COMBAT_DIRECTION_NORTHWEST);
        } else if (direction == COMBAT_DIRECTION_WIDE_LOWER) {
            *testCellIndex = getAdjacentCellIndex(currIndex,
                m_facing ? COMBAT_DIRECTION_SOUTHEAST : COMBAT_DIRECTION_SOUTHWEST);
        } else {
            switch (m_facing) {
                case FACING_ATTACKER:
                    if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                        other = getAdjacentCellIndex(currIndex,
                                                     COMBAT_DIRECTION_WEST);
                    break;
                case FACING_DEFENDER:
                    if (direction <= COMBAT_DIRECTION_SOUTHEAST)
                        other = getAdjacentCellIndex(currIndex,
                                                     COMBAT_DIRECTION_EAST);
                    break;
            }
            if (other == -1)
                return 0;
            *testCellIndex = getAdjacentCellIndex(other, direction);
        }
    } else {
        *testCellIndex = getAdjacentCellIndex(currIndex, direction);
    }
    if (!combatManager::validHex(*testCellIndex))
        return 0;
    if (literalIndex != -1 && *testCellIndex != literalIndex)
        return 0;
    hexcell* hc = &gpCombatManager->cell[*testCellIndex];
    switch (criteria) {
        case ATTACK_CRITERIA_SELF:
            if (hc->m_armySide == groupToAttack && hc->m_armySlot == indexToAttack)
                return 1;
            break;
        case ATTACK_CRITERIA_ENEMY:
            if (hc->hasArmy() && isEnemy(hc->getArmy()))
                return 1;
            break;
        case ATTACK_CRITERIA_OCCUPIED:
            if (hc->hasArmy())
                return 1;
            break;
    }
    return 0;
}

VA(0x00523d90, 0x57)
DC_ADDRESS(0x10cbf8, 0x88)
MAC_ADDRESS(0x13d1d0, 0x90)
int army::getAdjacentCellIndex(int currIndex, int direction) const
{
    if (!combatManager::validHex(currIndex))
        return -1;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = (m_facing == FACING_DEFENDER)
            ? COMBAT_DIRECTION_NORTHWEST : COMBAT_DIRECTION_NORTHEAST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = (m_facing == FACING_DEFENDER)
            ? COMBAT_DIRECTION_SOUTHWEST : COMBAT_DIRECTION_SOUTHEAST;
    return gpCombatManager->m_adjacentCells[currIndex][direction];
}

VA(0x00523df0, 0x86)
DC_ADDRESS(0x10cc80, 0x5a)
MAC_ADDRESS(0x13d260, 0x8c)
long army::getAdjacentHex(long hex, long direction) const
{
    // Dreamcast path.cpp:271 calls OffsetToFront(-1) for the double-wide
    // adjustment.
    if (is(creatureDoubleWide)) {
        if (m_facing == FACING_ATTACKER) {
            if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                hex += offsetToFront(-1);
        } else if ((direction >= COMBAT_DIRECTION_NORTHEAST
                    && direction <= COMBAT_DIRECTION_SOUTHEAST)
                   || direction >= COMBAT_DIRECTION_COUNT) {
            hex += offsetToFront(-1);
        }
    }
    return getAdjacentCellIndex(hex, direction);
}

VA(0x00523e80, 0x3B)
DC_ADDRESS(0x10ccdc, 0x4c)
MAC_ADDRESS(0x13d2ec, 0x68)
int getAdjacentCellIndexNoArmy(int currIndex, int direction)
{
    if (!combatManager::validHex(currIndex))
        return -1;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = COMBAT_DIRECTION_NORTHWEST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = COMBAT_DIRECTION_SOUTHWEST;
    return gpCombatManager->m_adjacentCells[currIndex][direction];
}

VA(0x00523ec0, 0x1F)
DC_ADDRESS(0x10cd28, 0x28)
MAC_ADDRESS(0x13d354, 0x40)
int oppositeDirection(int direction)
{
    if (direction < COMBAT_DIRECTION_COUNT)
        return (direction + 3) % COMBAT_DIRECTION_COUNT;
    return direction == COMBAT_DIRECTION_WIDE_UPPER
               ? COMBAT_DIRECTION_WIDE_LOWER : COMBAT_DIRECTION_WIDE_UPPER;
}

// Original: army::GetBestDirection; path.cpp:480
// The blocked-direction mask is searched in a source-proven priority order:
// vertical targets distinguish odd/even staggered rows, then diagonal and
// horizontal targets prefer the nearest heading. No retained Complete RVA or
// fabricated caller is assigned to this ordinary legacy member.
DC_ADDRESS(0x10cd50, 0x4a8)
int army::getBestDirection(int currIndex, int destIndex, int currMask)
{
    if (!combatManager::validHex(currIndex)
        || !combatManager::validHex(destIndex))
        return -1;

    int currX = combatManager::gridX(currIndex);
    int currY = combatManager::gridY(currIndex);
    int destX = combatManager::gridX(destIndex);
    int destY = combatManager::gridY(destIndex);
    int up = 0;
    int down = 0;
    int left = 0;
    int right = 0;
    if (destX > currX)
        right = 1;
    else if (destX != currX)
        left = 1;
    if (destY > currY)
        down = 1;
    else if (destY != currY)
        up = 1;

    if (right == left) {
        if (up == 1) {
            if (currY & 1) {
                if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                    return COMBAT_DIRECTION_NORTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                    return COMBAT_DIRECTION_NORTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                    return COMBAT_DIRECTION_WEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                    return COMBAT_DIRECTION_EAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                    return COMBAT_DIRECTION_SOUTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                    return COMBAT_DIRECTION_SOUTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                    return COMBAT_DIRECTION_WIDE_UPPER;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                    return COMBAT_DIRECTION_WIDE_LOWER;
            } else {
                if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                    return COMBAT_DIRECTION_NORTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                    return COMBAT_DIRECTION_NORTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                    return COMBAT_DIRECTION_EAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                    return COMBAT_DIRECTION_WEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                    return COMBAT_DIRECTION_SOUTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                    return COMBAT_DIRECTION_SOUTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                    return COMBAT_DIRECTION_WIDE_UPPER;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                    return COMBAT_DIRECTION_WIDE_LOWER;
            }
        } else {
            if (currY & 1) {
                if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                    return COMBAT_DIRECTION_SOUTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                    return COMBAT_DIRECTION_SOUTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                    return COMBAT_DIRECTION_WEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                    return COMBAT_DIRECTION_EAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                    return COMBAT_DIRECTION_NORTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                    return COMBAT_DIRECTION_NORTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                    return COMBAT_DIRECTION_WIDE_LOWER;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                    return COMBAT_DIRECTION_WIDE_UPPER;
            } else {
                if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                    return COMBAT_DIRECTION_SOUTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                    return COMBAT_DIRECTION_SOUTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                    return COMBAT_DIRECTION_EAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                    return COMBAT_DIRECTION_WEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                    return COMBAT_DIRECTION_NORTHEAST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                    return COMBAT_DIRECTION_NORTHWEST;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                    return COMBAT_DIRECTION_WIDE_LOWER;
                else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                    return COMBAT_DIRECTION_WIDE_UPPER;
            }
        }
    }

    if (left == 1) {
        if (up == 1) {
            if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
        } else if (down == 1) {
            if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
        } else {
            if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
        }
    } else if (right == 1) {
        if (up == 1) {
            if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
        } else if (down == 1) {
            if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
        } else {
            if (!(currMask & (1 << COMBAT_DIRECTION_EAST)))
                return COMBAT_DIRECTION_EAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHEAST)))
                return COMBAT_DIRECTION_NORTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHEAST)))
                return COMBAT_DIRECTION_SOUTHEAST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_NORTHWEST)))
                return COMBAT_DIRECTION_NORTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_SOUTHWEST)))
                return COMBAT_DIRECTION_SOUTHWEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WEST)))
                return COMBAT_DIRECTION_WEST;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_LOWER)))
                return COMBAT_DIRECTION_WIDE_LOWER;
            else if (!(currMask & (1 << COMBAT_DIRECTION_WIDE_UPPER)))
                return COMBAT_DIRECTION_WIDE_UPPER;
        }
    }
    return -1;
}
