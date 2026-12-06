#include "army.h"
#include "cmbtmgr.h"
#include "findpath.h"
#include "hexcell.h"
#include "terrain.h"

int army::FindPath(int fpTargetCellIndex, int maxMoves, bool bMoveUnlimited, bool bLiteralTarget)
{
    if (!combatManager::ValidHex(fpTargetCellIndex))
        return 0;
    int moves;
    if (!gpCombatManager->InPlacementPhase && !bMoveUnlimited)
        moves = GetSpeed();
    else
        moves = 99;
    if (get_spell_time(eSpellBind))
        moves = 0;
    int group = get_controlling_side();
    return gpSearchArray->FindCombatPath(this, group, fpTargetCellIndex,
        gpCombatManager->InPlacementPhase, moves, -1);
}

bool army::ValidPath(int destIndex, bool bLiteralTest)
{
    if (!combatManager::ValidHex(destIndex))
        return false;
    if (!FindPath(destIndex, GetSpeed(), false, bLiteralTest))
        return false;
    targetCellIndex = destIndex;
    return true;
}

unsigned army::GetAttackMask(int currIndex, int criteria, int iLiteralTargetIndex) const
{
    int wDummy;
    bool twoHex = Is(creatureDoubleWide);
    unsigned bit = 1;
    unsigned retMask = twoHex ? 0
        : (1 << COMBAT_DIRECTION_WIDE_UPPER) | (1 << COMBAT_DIRECTION_WIDE_LOWER);
    int dirs = twoHex ? 8 : 6;
    for (int i = 0; i < dirs; i++) {
        if (!ValidAttack(currIndex, i, criteria, iLiteralTargetIndex, &wDummy))
            retMask |= bit;
        bit <<= 1;
    }
    return retMask;
}

int army::ValidAttack(int currIndex, int direction, int criteria, int iLiteralIndex, int* testCellIndex) const
{
    if (!combatManager::ValidHex(currIndex))
        return 0;
    int other = currIndex;
    if (Is(creatureDoubleWide)) {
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
            if (other == -1)
                return 0;
            *testCellIndex = GetAdjacentCellIndex(other, direction);
        }
    } else {
        *testCellIndex = GetAdjacentCellIndex(currIndex, direction);
    }
    if (!combatManager::ValidHex(*testCellIndex))
        return 0;
    if (iLiteralIndex != -1 && *testCellIndex != iLiteralIndex)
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

int army::GetAdjacentCellIndex(int currIndex, int direction) const
{
    if (!combatManager::ValidHex(currIndex))
        return -1;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_NORTHWEST : COMBAT_DIRECTION_NORTHEAST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_SOUTHWEST : COMBAT_DIRECTION_SOUTHEAST;
    return gpCombatManager->gAdjacentIndex[currIndex].adjacent[direction];
}

long army::get_adjacent_hex(long hex, long direction) const
{
    if (Is(creatureDoubleWide)) {
        if (facing == FACING_LEFT) {
            if (direction >= COMBAT_DIRECTION_SOUTHWEST)
                hex += OffsetToFront(-1);
        } else if ((direction >= COMBAT_DIRECTION_NORTHEAST
                    && direction <= COMBAT_DIRECTION_SOUTHEAST)
                   || direction >= COMBAT_DIRECTION_COUNT) {
            hex += OffsetToFront(-1);
        }
    }
    return GetAdjacentCellIndex(hex, direction);
}

int GetAdjacentCellIndexNoArmy(int currIndex, int direction)
{
    if (!combatManager::ValidHex(currIndex))
        return -1;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = COMBAT_DIRECTION_NORTHWEST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = COMBAT_DIRECTION_SOUTHWEST;
    return gpCombatManager->gAdjacentIndex[currIndex].adjacent[direction];
}

int OppositeDirection(int direction)
{
    if (direction < COMBAT_DIRECTION_COUNT)
        return (direction + 3) % COMBAT_DIRECTION_COUNT;
    return direction == COMBAT_DIRECTION_WIDE_UPPER
               ? COMBAT_DIRECTION_WIDE_LOWER : COMBAT_DIRECTION_WIDE_UPPER;
}

int army::GetBestDirection(int currIndex, int destIndex, int currMask)
{
    if (!combatManager::ValidHex(currIndex)
        || !combatManager::ValidHex(destIndex))
        return -1;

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
    return -1;
}
