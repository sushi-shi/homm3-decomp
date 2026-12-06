#include <math.h>

#include "army.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "drawing.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "winmgr.h"

// GameTime, glTimers and gCombatAreaLimits all reach this TU through their
// owners' headers; this tree parks the class in kbwin.h.

// WHAT THE FOUR COPIES VARY. The pair (start, target) walks
// (this hex, enemy hex), (this second hex, enemy hex),
// (this hex, enemy second hex), (this second hex, enemy second hex), each
// guarded by the wide-stack bit of the stack it belongs to. The two hexes
// are locals, not re-read members.

// side/slot are read here as the CHOSEN ATTACK TARGET's (side, slot),
// not as this stack's own identity: they index gpCombatManager->armies,
// the cells adjacent to the resulting stack are scanned, and the -1 pair
// is the "no target selected" case that falls through to the literal
// reachability test.

bool army::find_flyer_attack_cell(int start, int target) const
{
    for (long dir = 0; dir < COMBAT_DIRECTION_COUNT; dir++) {
        long adjacent = gpCombatManager->gAdjacentIndex[target].adjacent[dir];
        long hex = adjacent - start + gridIndex;
        if (adjacent >= 0 && combatManager::ValidHex(hex)
                && combatManager::get_distance(start, adjacent) <= GetSpeed()
                && CanFit(hex, 0, NULL))
            return true;
    }
    return false;
}

bool army::find_flyer_attack_cell(int target) const
{
    if (find_flyer_attack_cell(gridIndex, target))
        return true;
    if (Is(creatureDoubleWide)
            && find_flyer_attack_cell(get_second_grid_index(), target))
        return true;
    return false;
}

bool army::ValidFlight(int destIndex, bool bLiteralTest) const
{
    if (!combatManager::ValidHex(destIndex))
        return false;

    if (bLiteralTest || groupToAttack == -1 || indexToAttack == -1) {
        if (combatManager::get_distance(gridIndex, destIndex) > GetSpeed()
                && !gpCombatManager->InPlacementPhase)
            return false;
        if (!CanFit(destIndex, 0, NULL))
            return false;
    } else {
        const army* enemy = &gpCombatManager->Armies[groupToAttack][indexToAttack];
        long enemyHex = enemy->gridIndex;
        if (!find_flyer_attack_cell(enemyHex)) {
            if (!enemy->Is(creatureDoubleWide)
                    || !find_flyer_attack_cell(
                    enemy->get_second_grid_index()))
                return false;
        }
    }
    return true;
}

int army::FlyTo(int destIndex, bool restore_facing)
{
    if (combatManager::ValidHex(destIndex)) {
        int oldFacing = facing;
        remove_aura();
        remove_binding();
        Fly(destIndex);
        add_aura();
        if (facing != oldFacing && restore_facing)
            this->Turn(true);
        PlayAnimation(cs_wait, 1, 0);
        check_obstacle_attacks(false);
        gpCombatManager->TestRaiseDoor();
    }
    return 0;
}

// The animation is a two-level loop: `steps` straight-line hops of
// iFlightPixelSpan pixels each, and inside every hop one pass over the walk
// sequence's frames. The pixel geometry is the combat grid's own -
// cells[hex].refX/refY are the hex's screen x/y, and the flight
// distance is the plain euclidean one through `sqrt`.

// The typed SaveScreenPostGrid bitmap restores the previous draw bounds.
int army::Fly(int destIndex)
{
    bool turn;
    int sourceX = combatManager::GridX(gridIndex);
    int destX = combatManager::GridX(destIndex);

    if (sourceX > destX)
        turn = facing == FACING_RIGHT;
    else if (sourceX < destX)
        turn = facing == FACING_LEFT;
    else
        turn = false;

    if (gpCombatManager->should_lower_door(this, destIndex)) {
        currFrameType = cs_wait;
        currFrameIndex = 0;
        gpCombatManager->DrawFrame(true, false, false, 0, true, false);
        gpCombatManager->LowerDoor();
    }

    if (Is(creatureDoubleWide) && turn)
        destIndex += OffsetToFront(-1);

    SetupAnimation();
    if (turn)
        this->Turn(true);

    int startX = gpCombatManager->cell[gridIndex].refX;
    long startY = gpCombatManager->cell[gridIndex].refY;
    long spanX = gpCombatManager->cell[destIndex].refX - startX;
    long spanY = gpCombatManager->cell[destIndex].refY - startY;
    int iTtlLoops = static_cast<int>(
        sqrt(static_cast<double>(spanX * spanX + spanY * spanY)));
    if (sMonFrameInfo.iFlightPixelSpan > 0)
        iTtlLoops = (iTtlLoops + sMonFrameInfo.iFlightPixelSpan / 2)
                    / sMonFrameInfo.iFlightPixelSpan;
    else
        iTtlLoops = 1;

    float stepX = static_cast<float>(spanX)
                  / static_cast<float>(iTtlLoops);
    float stepY = static_cast<float>(spanY)
                  / static_cast<float>(iTtlLoops);
    int iLoop;

    if (!gpCombatManager->IsQuickCombat()) {
        IsMoving = true;
        play_sample(PRE_WALK_SAMPLE);
        PlayAnimation(cs_prewalk, -1, 0);
        play_sample(WALK_SAMPLE);
        gpCombatManager->RemoveArmyFromGrid(*this);

        currFrameType = cs_walk;
        int numFlapFrames = stdIcon->GetNumFrames(cs_walk);
        float x = static_cast<float>(startX);
        float y = static_cast<float>(startY);
        const int FLY_PERIOD = static_cast<long>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / static_cast<float>(numFlapFrames));

        for (iLoop = 0; iLoop < iTtlLoops; iLoop++) {
            for (currFrameIndex = 0; currFrameIndex < numFlapFrames;
                    currFrameIndex++) {
                SLimitData TtlExtent = gpCombatManager->Extent;
                x += stepX / static_cast<float>(numFlapFrames);
                y += stepY / static_cast<float>(numFlapFrames);
                gpCombatManager->SaveScreenPostGrid->Draw(
                           gpCombatManager->Extent.iMinX,
                           gpCombatManager->Extent.iMinY,
                           gpCombatManager->Extent.Width(),
                           gpCombatManager->Extent.Height(),
                           gpWindowManager->screenBitmap,
                           gpCombatManager->Extent.iMinX,
                           gpCombatManager->Extent.iMinY,
                           false);
                gpCombatManager->Extent = heroWindowManager::NullLimits;
                gpCombatManager->SaveBiggestExtent = true;
                DrawToBuffer(static_cast<int>(x), static_cast<int>(y), 0);
                gpCombatManager->SaveBiggestExtent = false;
                bool scrolled = gpCombatManager->ScrollTo(
                    gpCombatManager->Extent, true, true, true);
                TtlExtent.Include(gpCombatManager->Extent);
                GameTime::DelayTil(glTimers[0]);
                glTimers[0] = GameTime::NextFrameTime(glTimers[0], FLY_PERIOD);
                if (!scrolled)
                    gpCombatManager->UpdateCombatArea(TtlExtent);
            }
        }
    }

    gpCombatManager->PlaceArmyInGrid(*this, destIndex);
    gridIndex = destIndex;

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(POST_WALK_SAMPLE);
        gpSoundManager->StopSample(armySample[WALK_SAMPLE]->memSample.memHSample);
        PlayAnimation(cs_postwalk, -1, 0);
        PlayAnimation(cs_wait, 1, 0);
        IsMoving = false;
    }

    CancelSpellType(0);
    return 1;
}

int army::TeleportTo(int destIndex, bool restore_facing)
{
    if (combatManager::ValidHex(destIndex)) {
        int oldFacing = facing;
        remove_aura();
        remove_binding();
        Teleport(destIndex);
        add_aura();
        if (facing != oldFacing && restore_facing)
            this->Turn(true);
        PlayAnimation(cs_wait, 1, 0);
        check_obstacle_attacks(false);
        gpCombatManager->TestRaiseDoor();
    }
    return 0;
}

int army::Teleport(int destIndex)
{
    bool turn;
    int sourceX = combatManager::GridX(gridIndex);
    int destX = combatManager::GridX(destIndex);

    if (sourceX > destX)
        turn = facing == FACING_RIGHT;
    else if (sourceX < destX)
        turn = facing == FACING_LEFT;
    else
        turn = false;

    if (Is(creatureDoubleWide) && turn)
        destIndex += OffsetToFront(-1);

    SetupAnimation();
    if (turn)
        this->Turn(true);

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(PRE_WALK_SAMPLE);
        PlayAnimation(cs_prewalk, -1, 0);
    }

    gpCombatManager->RemoveArmyFromGrid(*this);
    gpCombatManager->PlaceArmyInGrid(*this, destIndex);
    gridIndex = destIndex;

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(POST_WALK_SAMPLE);
        PlayAnimation(cs_postwalk, -1, 0);
    }

    if (!gpCombatManager->IsQuickCombat())
        PlayAnimation(cs_wait, 1, 0);

    CancelSpellType(0);
    return 1;
}
