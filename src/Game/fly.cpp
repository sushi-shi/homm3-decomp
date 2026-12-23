#include "va.h"

#include <math.h>

#include "army.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "drawing.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "winmgr.h"

// Try each hex next to the target. For a wide flyer attacking with
// its second half, translate the landing hex back to the main hex.
DC_ADDRESS(0x0a1360, 0x88)
MAC_ADDRESS(0x0c7f1c, 0xcc)
DC_LOC(35, 17)
bool army::find_flyer_attack_cell(int start, int target) const
{
    for (long dir = 0; dir < COMBAT_DIRECTION_COUNT; dir++) {
        long adjacent = gpCombatManager->gAdjacentIndex[target].adjacent[dir];
        long hex = adjacent + (gridIndex - start);
        if (adjacent < 0 || hex < 0 || hex >= COMBAT_GRID_CELLS)
            continue;
        if (combatManager::get_distance(start, adjacent) <= GetSpeed()
                && CanFit(hex, 0, NULL))
            return true;
    }
    return false;
}

DC_ADDRESS(0x0a13e8, 0x46)
MAC_ADDRESS(0x0c7fe8, 0x88)
DC_LOC(58, 6)
bool army::find_flyer_attack_cell(int target) const
{
    if (find_flyer_attack_cell(gridIndex, target))
        return true;
    if (Is(creatureDoubleWide)
            && find_flyer_attack_cell(get_second_grid_index(), target))
        return true;
    return false;
}

VA(0x004b46c0, 0x2F9)
DC_ADDRESS(0x0a1430, 0xe4)
MAC_ADDRESS(0x0c8070, 0x14c)
OD_ADDRESS(0x531140, 0x118)
DC_LOC(76, 29)
bool army::ValidFlight(int destIndex, bool bLiteralTest) const
{
    if (!combatManager::ValidHex(destIndex))
        return false;

    if (bLiteralTest || groupToAttack == NO_COMBAT_STACK
            || indexToAttack == NO_COMBAT_STACK) {
        if (combatManager::get_distance(gridIndex, destIndex) > GetSpeed()
                && !gpCombatManager->InPlacementPhase)
            return false;
        if (!CanFit(destIndex, 0, NULL))
            return false;
    } else {
        const army* enemy = &gpCombatManager->Armies[groupToAttack][indexToAttack];
        if (!find_flyer_attack_cell(enemy->gridIndex)) {
            if (!enemy->Is(creatureDoubleWide)
                    || !find_flyer_attack_cell(
                    enemy->get_second_grid_index()))
                return false;
        }
    }
    return true;
}

VA(0x004b49c0, 0x76)
DC_ADDRESS(0x0a1514, 0x7c)
MAC_ADDRESS(0x0c81bc, 0xe4)
OD_ADDRESS(0x5312a0, 0xa1)
DC_LOC(114, 30)
int army::FlyTo(int destIndex, bool restore_facing)
{
    if (!combatManager::ValidHex(destIndex))
        return 0;
    int oldFacing = facing;
    remove_aura();
    remove_binding();
    Fly(destIndex);
    add_aura();
    if (facing != oldFacing && restore_facing)
        Turn(true);
    PlayAnimation(cs_wait, 1, 0);
    check_obstacle_attacks(false);
    gpCombatManager->TestRaiseDoor();
    return 0;
}

// Each flap cycle covers one step along the flight path. Erase the
// previous frame and present the union of the old and new bounds.
//
// Evidence: SoD 3.1 /Od 0x53154e converts both operands for each step.
// At 0x5317e9 Windows calls UpdateScreen directly.
VA(0x004b4a40, 0x44E)
DC_ADDRESS(0x0a1590, 0x40e)
MAC_ADDRESS(0x0c82a0, 0x5dc)
DC_LOC(147, 148)
int army::Fly(int destIndex)
{
    bool turn;
    int sourceX = combatManager::GridX(gridIndex);
    int destX = combatManager::GridX(destIndex);
    int iLoop;

    if (sourceX > destX)
        turn = facing == FACING_RIGHT;
    else if (sourceX < destX)
        turn = facing == FACING_LEFT;
    else
        turn = false;

    if (gpCombatManager->should_lower_door(this, destIndex)) {
        currFrameType = cs_wait;
        currFrameIndex = 0;
        gpCombatManager->DrawFrame();
        gpCombatManager->LowerDoor();
    }

    if (Is(creatureDoubleWide) && turn)
        destIndex += OffsetToFront();

    SetupAnimation();
    if (turn)
        Turn(true);

    int endX = gpCombatManager->cell[destIndex].refX;
    int endY = gpCombatManager->cell[destIndex].refY;
    int startX = gpCombatManager->cell[gridIndex].refX;
    long startY = gpCombatManager->cell[gridIndex].refY;
    long spanX = endX - startX;
    long spanY = endY - startY;
    int distance = static_cast<int>(
        sqrt(static_cast<double>(spanX * spanX + spanY * spanY)));
    int iTtlLoops;
    if (sMonFrameInfo.iFlightPixelSpan > 0)
        iTtlLoops = (distance + sMonFrameInfo.iFlightPixelSpan / 2)
                    / sMonFrameInfo.iFlightPixelSpan;
    else
        iTtlLoops = 1;

    // Evidence: the parentheses around the divisor are the original's. They
    // give SoD 3.1 /Od's fild and fdivp (0x531370) instead of fidiv.
    float stepX = (static_cast<float>(spanX)) / (static_cast<float>(iTtlLoops));
    float stepY = (static_cast<float>(spanY)) / (static_cast<float>(iTtlLoops));

    if (!gpCombatManager->IsQuickCombat()) {
        IsMoving = true;
        play_sample(PRE_WALK_SAMPLE);
        PlayAnimation(cs_prewalk, PLAY_TO_END, 0);
        play_sample(WALK_SAMPLE);
        gpCombatManager->RemoveArmyFromGrid(*this);

        currFrameType = cs_walk;
        int numFlapFrames = stdIcon->GetNumFrames(cs_walk);
        float x = static_cast<float>(startX);
        float y = static_cast<float>(startY);
        const int FLY_PERIOD = static_cast<long>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / numFlapFrames);

        for (iLoop = 0; iLoop < iTtlLoops; iLoop++) {
            for (currFrameIndex = 0; currFrameIndex < numFlapFrames;
                    currFrameIndex++) {
                x += stepX / numFlapFrames;
                y += stepY / numFlapFrames;
                SLimitData TtlExtent = gpCombatManager->Extent;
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
                TtlExtent.Include(gpCombatManager->Extent);
                GameTime::DelayTil(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]);
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT]
                    = GameTime::NextFrameTime(
                        glTimers[GLOBAL_ANIMATION_TIMER_SLOT], FLY_PERIOD);
                gpWindowManager->UpdateScreen(TtlExtent);
            }
        }
    }

    gpCombatManager->PlaceArmyInGrid(*this, destIndex);
    gridIndex = destIndex;

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(POST_WALK_SAMPLE);
        gpSoundManager->StopSample(armySample[WALK_SAMPLE]->memSample.memHSample);
        PlayAnimation(cs_postwalk, PLAY_TO_END, 0);
        PlayAnimation(cs_wait, 1, 0);
        IsMoving = false;
    }

    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_MOVE);
    return 1;
}

VA(0x004b4e90, 0x76)
DC_ADDRESS(0x0a19a0, 0xdc)
MAC_ADDRESS(0x0c887c, 0xe4)
OD_ADDRESS(0x531980, 0xa1)
DC_LOC(300, 25)
int army::TeleportTo(int destIndex, bool restore_facing)
{
    if (!combatManager::ValidHex(destIndex))
        return 0;
    int oldFacing = facing;
    remove_aura();
    remove_binding();
    Teleport(destIndex);
    add_aura();
    if (facing != oldFacing && restore_facing)
        Turn(true);
    PlayAnimation(cs_wait, 1, 0);
    check_obstacle_attacks(false);
    gpCombatManager->TestRaiseDoor();
    return 0;
}

VA(0x004b4f10, 0x102)
DC_ADDRESS(0x0a1a7c, 0x12c)
MAC_ADDRESS(0x0c8960, 0x1bc)
OD_ADDRESS(0x531a50, 0x170)
DC_LOC(328, 57)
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
        destIndex += OffsetToFront();

    SetupAnimation();
    if (turn)
        Turn(true);

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(PRE_WALK_SAMPLE);
        PlayAnimation(cs_prewalk, PLAY_TO_END, 0);
    }

    gpCombatManager->RemoveArmyFromGrid(*this);
    gpCombatManager->PlaceArmyInGrid(*this, destIndex);
    gridIndex = destIndex;

    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(POST_WALK_SAMPLE);
        PlayAnimation(cs_postwalk, PLAY_TO_END, 0);
    }

    if (!gpCombatManager->IsQuickCombat())
        PlayAnimation(cs_wait, 1, 0);

    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_MOVE);
    return 1;
}
