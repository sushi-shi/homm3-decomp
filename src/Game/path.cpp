#include "va.h"

#include "army.h"
#include "cmbtmgr.h"
#include "findpath.h"
#include "hexcell.h"
#include "terrain.h"

// Dead in retail (never used; SoD 3.1 /Od 0x5e2580, confirmed in Complete):
// maxMoves and bLiteralTarget are ignored. The stack's speed normally
// limits movement and Bind prevents it altogether.
VA(0x005239d0, 0x96)
DC_ADDRESS(0x10c918, 0x8a)
MAC_ADDRESS(0x13cd64, 0xe8)
DC_LOC(30, 13)
int army::FindPath(int fpTargetCellIndex, int maxMoves, bool bMoveUnlimited, bool bLiteralTarget)
{
    if (!combatManager::ValidHex(fpTargetCellIndex))
        return 0;
    int moves = (!gpCombatManager->InPlacementPhase && !bMoveUnlimited)
        ? GetSpeed() : 99;
    if (get_spell_time(eSpellBind))
        moves = 0;
    int found = gpSearchArray->FindCombatPath(this, get_controlling_side(),
        fpTargetCellIndex, gpCombatManager->InPlacementPhase, moves, -1);
    return found;
}

VA(0x00523a70, 0xA8)
DC_ADDRESS(0x10c9a4, 0x48)
MAC_ADDRESS(0x13ce4c, 0x9c)
OD_ADDRESS(0x5e2670, 0x5c)
DC_LOC(51, 9)
bool army::ValidPath(int destIndex, bool bLiteralTest)
{
    if (!combatManager::ValidHex(destIndex))
        return false;
    if (!FindPath(destIndex, GetSpeed(), false, bLiteralTest))
        return false;
    targetCellIndex = destIndex;
    return true;
}

VA(0x00523b20, 0x89)
DC_ADDRESS(0x10c9ec, 0x7e)
MAC_ADDRESS(0x13cee8, 0xa8)
DC_LOC(97, 16)
unsigned army::GetAttackMask(int currIndex, int criteria, int iLiteralTargetIndex) const
{
    unsigned retMask = Is(creatureDoubleWide) ? 0
        : (1 << COMBAT_DIRECTION_WIDE_UPPER) | (1 << COMBAT_DIRECTION_WIDE_LOWER);
    int wDummy;
    int dirs = Is(creatureDoubleWide)
        ? COMBAT_DIRECTION_WIDE_COUNT : COMBAT_DIRECTION_COUNT;
    unsigned bit = 1;
    for (int i = 0; i < dirs; i++) {
        if (!ValidAttack(currIndex, i, criteria, iLiteralTargetIndex, &wDummy))
            retMask |= bit;
        bit <<= 1;
    }
    return retMask;
}

VA(0x00523bb0, 0x1DF)
DC_ADDRESS(0x10ca6c, 0x18a)
MAC_ADDRESS(0x13cf90, 0x240)
DC_LOC(159, 65)
int army::ValidAttack(int currIndex, int direction, int criteria, int iLiteralIndex, int* testCellIndex) const
{
    if (!combatManager::ValidHex(currIndex))
        return 0;
    // Attack directions around a double-wide stack. A is currIndex.
    //
    //       facing left          facing right
    //         5  6  0              5  6  0
    //       4  [<][A] 1          4  [A][>] 1
    //         3  7  2              3  7  2
    int other = currIndex;
    if (sMonInfo.attributes & creatureDoubleWide) {
        if (direction == COMBAT_DIRECTION_WIDE_UPPER) {
            *testCellIndex = GetAdjacentCellIndex(currIndex,
                facing ? COMBAT_DIRECTION_NORTHEAST : COMBAT_DIRECTION_NORTHWEST);
        } else if (direction == COMBAT_DIRECTION_WIDE_LOWER) {
            *testCellIndex = GetAdjacentCellIndex(currIndex,
                facing ? COMBAT_DIRECTION_SOUTHEAST : COMBAT_DIRECTION_SOUTHWEST);
        } else {
            switch (facing) {
                case FACING_LEFT:
                    if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                        other = GetAdjacentCellIndex(currIndex,
                                                     COMBAT_DIRECTION_WEST);
                    break;
                case FACING_RIGHT:
                    if (direction <= COMBAT_DIRECTION_SOUTHEAST)
                        other = GetAdjacentCellIndex(currIndex,
                                                     COMBAT_DIRECTION_EAST);
                    break;
            }
            if (other == combatManager::INVALID_HEX_INDEX)
                return 0;
            *testCellIndex = GetAdjacentCellIndex(other, direction);
        }
    } else {
        *testCellIndex = GetAdjacentCellIndex(currIndex, direction);
    }
    if (!combatManager::ValidHex(*testCellIndex))
        return 0;
    if (iLiteralIndex != combatManager::INVALID_HEX_INDEX
            && *testCellIndex != iLiteralIndex)
        return 0;
    hexcell* hc = &gpCombatManager->cell[*testCellIndex];
    switch (criteria) {
        case ATTACK_CRITERIA_TARGET:
            if (hc->armyGroup == groupToAttack && hc->armyIndex == indexToAttack)
                return 1;
            break;
        case ATTACK_CRITERIA_ENEMY:
            if (hc->HasArmy() && is_enemy(hc->get_army()))
                return 1;
            break;
        case ATTACK_CRITERIA_OCCUPIED:
            if (hc->HasArmy())
                return 1;
            break;
    }
    return 0;
}

VA(0x00523d90, 0x57)
DC_ADDRESS(0x10cbf8, 0x88)
MAC_ADDRESS(0x13d1d0, 0x90)
OD_ADDRESS(0x5e2a40, 0x7f)
DC_LOC(238, 14)
int army::GetAdjacentCellIndex(int currIndex, int direction) const
{
    if (!combatManager::ValidHex(currIndex))
        return combatManager::INVALID_HEX_INDEX;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_NORTHWEST : COMBAT_DIRECTION_NORTHEAST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_SOUTHWEST : COMBAT_DIRECTION_SOUTHEAST;
    return gpCombatManager->gAdjacentIndex[currIndex].adjacent[direction];
}

VA(0x00523df0, 0x86)
DC_ADDRESS(0x10cc80, 0x5a)
MAC_ADDRESS(0x13d260, 0x8c)
OD_ADDRESS(0x5e2ae0, 0x7f)
DC_LOC(259, 16)
long army::get_adjacent_hex(long hex, long direction) const
{
    if (Is(creatureDoubleWide)) {
        if (facing == FACING_LEFT) {
            if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                hex += OffsetToFront();
        } else if ((direction >= COMBAT_DIRECTION_NORTHEAST
                    && direction <= COMBAT_DIRECTION_SOUTHEAST)
                   || direction >= COMBAT_DIRECTION_COUNT) {
            hex += OffsetToFront();
        }
    }
    return GetAdjacentCellIndex(hex, direction);
}

VA(0x00523e80, 0x3B)
DC_ADDRESS(0x10ccdc, 0x4c)
MAC_ADDRESS(0x13d2ec, 0x68)
OD_ADDRESS(0x5e2b80, 0x60)
DC_LOC(278, 14)
int GetAdjacentCellIndexNoArmy(int currIndex, int direction)
{
    if (!combatManager::ValidHex(currIndex))
        return combatManager::INVALID_HEX_INDEX;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = COMBAT_DIRECTION_NORTHWEST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = COMBAT_DIRECTION_SOUTHWEST;
    return gpCombatManager->gAdjacentIndex[currIndex].adjacent[direction];
}

VA(0x00523ec0, 0x1F)
DC_ADDRESS(0x10cd28, 0x28)
MAC_ADDRESS(0x13d354, 0x40)
DC_LOC(469, 7)
int OppositeDirection(int direction)
{
    if (direction < COMBAT_DIRECTION_COUNT)
        return (direction + COMBAT_DIRECTION_COUNT / 2) % COMBAT_DIRECTION_COUNT;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        return COMBAT_DIRECTION_WIDE_LOWER;
    return COMBAT_DIRECTION_WIDE_UPPER;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5e2c50, unconfirmed in Complete):
// Try unblocked directions toward the destination first. The row
// parity breaks vertical ties.
DC_ADDRESS(0x10cd50, 0x4a8)
OD_ADDRESS(0x5e2c50, 0x79F)
DC_LOC(480, 239)
int army::GetBestDirection(int currIndex, int destIndex, int currMask)
{
    if (!combatManager::ValidHex(currIndex)
        || !combatManager::ValidHex(destIndex))
        return COMBAT_DIRECTION_NONE;

    int currX = combatManager::GridX(currIndex);
    int currY = combatManager::GridY(currIndex);
    int destX = combatManager::GridX(destIndex);
    int destY = combatManager::GridY(destIndex);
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
    return COMBAT_DIRECTION_NONE;
}
