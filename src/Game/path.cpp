#include "army.h"
#include "cmbtmgr.h"
#include "findpath.h"
#include "hexcell.h"
#include "terrain.h"

// Unused.
// maxMoves and bLiteralTarget are ignored. The stack's speed normally
// limits movement and Bind prevents it altogether.
int army::FindPath(int fpTargetCellIndex, int maxMoves, bool bMoveUnlimited, bool bLiteralTarget)
{
    if (!combatManager::ValidHex(fpTargetCellIndex))
        return 0;
    int moves = (!gpCombatManager->InPlacementPhase && !bMoveUnlimited)
        ? GetSpeed() : 99;
    if (get_spell_time(eSpellBind))
        moves = 0;
    int found = gpSearchArray->FindCombatPath(this, get_controlling_side(),
        fpTargetCellIndex, gpCombatManager->InPlacementPhase, moves);
    return found;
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

unsigned army::GetAttackMask(int currIndex, EAttackCriteria criteria, int iLiteralTargetIndex) const
{
    unsigned retMask = Is(creatureDoubleWide) ? 0
        : (1 << COMBAT_DIRECTION_WIDE_UPPER) | (1 << COMBAT_DIRECTION_WIDE_LOWER);
    int wDummy;
    const int dirs = attack_direction_count();
    unsigned bit = 1;
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST; direction < dirs;
         direction = ECombatDirection(direction + 1)) {
        if (!ValidAttack(currIndex, direction, criteria, iLiteralTargetIndex, &wDummy))
            retMask |= bit;
        bit <<= 1;
    }
    return retMask;
}

int army::ValidAttack(int currIndex, ECombatDirection direction, EAttackCriteria criteria,
                      int iLiteralIndex, int* testCellIndex) const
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

int army::GetAdjacentCellIndex(int currIndex, ECombatDirection direction) const
{
    if (!combatManager::ValidHex(currIndex))
        return combatManager::INVALID_HEX_INDEX;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_NORTHWEST : COMBAT_DIRECTION_NORTHEAST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = (facing == FACING_RIGHT)
            ? COMBAT_DIRECTION_SOUTHWEST : COMBAT_DIRECTION_SOUTHEAST;
    return gpCombatManager->gAdjacentIndex[currIndex][direction];
}

long army::get_adjacent_hex(long hex, ECombatDirection direction) const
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

int GetAdjacentCellIndexNoArmy(int currIndex, ECombatDirection direction)
{
    if (!combatManager::ValidHex(currIndex))
        return combatManager::INVALID_HEX_INDEX;
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        direction = COMBAT_DIRECTION_NORTHWEST;
    else if (direction == COMBAT_DIRECTION_WIDE_LOWER)
        direction = COMBAT_DIRECTION_SOUTHWEST;
    return gpCombatManager->gAdjacentIndex[currIndex][direction];
}

ECombatDirection OppositeDirection(ECombatDirection direction)
{
    if (direction < COMBAT_DIRECTION_COUNT)
        return ECombatDirection((direction + COMBAT_DIRECTION_COUNT / 2) % COMBAT_DIRECTION_COUNT);
    if (direction == COMBAT_DIRECTION_WIDE_UPPER)
        return COMBAT_DIRECTION_WIDE_LOWER;
    return COMBAT_DIRECTION_WIDE_UPPER;
}

// Never called.
// Try unblocked directions toward the destination first. The row
// parity breaks vertical ties.
ECombatDirection army::GetBestDirection(int currIndex, int destIndex, int currMask)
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
