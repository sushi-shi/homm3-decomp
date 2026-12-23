#include <math.h>

#include "army.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "drawing.h"
#include "drawprobe.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "drawfix.h"
#include "prefs.h"
#include "redrawcheck.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "winmgr.h"

// Try each hex next to the target. For a wide flyer attacking with
// its second half, translate the landing hex back to the main hex.
bool army::find_flyer_attack_cell(i32 start, i32 target) const
{
    for (ECombatDirection dir = COMBAT_DIRECTION_NORTHEAST;
         dir < COMBAT_DIRECTION_COUNT; dir = ECombatDirection(dir + 1)) {
        i32 adjacent = gpCombatManager->gAdjacentIndex[target][dir];
        i32 hex = adjacent + (gridIndex - start);
        if (adjacent < 0 || hex < 0 || hex >= COMBAT_GRID_CELLS)
            continue;
        if (combatManager::get_distance(start, adjacent) <= GetSpeed()
                && CanFit(hex, 0, NULL))
            return true;
    }
    return false;
}

bool army::find_flyer_attack_cell(i32 target) const
{
    if (find_flyer_attack_cell(gridIndex, target))
        return true;
    if (Is(creatureDoubleWide)
            && find_flyer_attack_cell(get_second_grid_index(), target))
        return true;
    return false;
}

bool army::ValidFlight(i32 destIndex, bool bLiteralTest) const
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

i32 army::FlyTo(i32 destIndex, bool restore_facing)
{
    if (!combatManager::ValidHex(destIndex))
        return 0;
    const EFacing oldFacing = facing;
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
i32 army::Fly(i32 destIndex)
{
    bool turn;
    i32 sourceX = combatManager::GridX(gridIndex);
    i32 destX = combatManager::GridX(destIndex);
    i32 iLoop;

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

    i32 endX = gpCombatManager->cell[destIndex].refX;
    i32 endY = gpCombatManager->cell[destIndex].refY;
    i32 startX = gpCombatManager->cell[gridIndex].refX;
    i32 startY = gpCombatManager->cell[gridIndex].refY;
    i32 spanX = endX - startX;
    i32 spanY = endY - startY;
    i32 distance = static_cast<i32>(
        sqrt(static_cast<double>(spanX * spanX + spanY * spanY)));
    i32 iTtlLoops;
    if (sMonFrameInfo.iFlightPixelSpan > 0)
        iTtlLoops = (distance + sMonFrameInfo.iFlightPixelSpan / 2)
                    / sMonFrameInfo.iFlightPixelSpan;
    else
        iTtlLoops = 1;

    float stepX = (static_cast<float>(spanX)) / (static_cast<float>(iTtlLoops));
    float stepY = (static_cast<float>(spanY)) / (static_cast<float>(iTtlLoops));

    if (!gpCombatManager->IsQuickCombat()) {
        IsMoving = true;
        play_sample(PRE_WALK_SAMPLE);
        PlayAnimation(cs_prewalk, PLAY_TO_END, 0);
        play_sample(WALK_SAMPLE);
        gpCombatManager->RemoveArmyFromGrid(*this);

        currFrameType = cs_walk;
        i32 numFlapFrames = stdIcon->GetNumFrames(cs_walk);
        float x = static_cast<float>(startX);
        float y = static_cast<float>(startY);
        const i32 FLY_PERIOD = static_cast<i32>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / numFlapFrames);

#if HOMM3_FIX_DRAWING
        // The battlefield without this stack, under the whole flight.
        Bitmap16Bit backdrop(SCREEN_WIDTH, SCREEN_HEIGHT);
        gpCombatManager->ComposeScene(&backdrop);
        // Another stack of this creature may stand in it.
        HOMM3_PROBE_FORGET();
        // The neighbors' numbers may have moved: the first frame shows all
        // of it.
        gpCombatManager->Extent = combatManager::CombatAreaLimits;
#endif
        for (iLoop = 0; iLoop < iTtlLoops; iLoop++) {
            for (currFrameIndex = 0; currFrameIndex < numFlapFrames;
                    currFrameIndex++) {
                x += stepX / numFlapFrames;
                y += stepY / numFlapFrames;
                SLimitData TtlExtent = gpCombatManager->Extent;
#if HOMM3_FIX_DRAWING
                backdrop.Draw(TtlExtent.iMinX, TtlExtent.iMinY,
                              TtlExtent.Width(), TtlExtent.Height(),
                              gpWindowManager->screenBitmap,
                              TtlExtent.iMinX, TtlExtent.iMinY, false);
#else
                gpCombatManager->SaveScreenPostGrid->Draw(
                           gpCombatManager->Extent.iMinX,
                           gpCombatManager->Extent.iMinY,
                           gpCombatManager->Extent.Width(),
                           gpCombatManager->Extent.Height(),
                           gpWindowManager->screenBitmap,
                           gpCombatManager->Extent.iMinX,
                           gpCombatManager->Extent.iMinY,
                           false);
#endif
                gpCombatManager->Extent = heroWindowManager::NullLimits;
                gpCombatManager->SaveBiggestExtent = true;
                DrawToBuffer(static_cast<i32>(x), static_cast<i32>(y), 0);
                gpCombatManager->SaveBiggestExtent = false;
                TtlExtent.Include(gpCombatManager->Extent);
                GameTime::DelayTil(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]);
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT]
                    = GameTime::NextFrameTime(
                        glTimers[GLOBAL_ANIMATION_TIMER_SLOT], FLY_PERIOD);
                gpWindowManager->UpdateScreen(TtlExtent);
                HOMM3_CHECK_COMBAT_FLIGHT("Fly", this, static_cast<i32>(x),
                                          static_cast<i32>(y));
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

i32 army::TeleportTo(i32 destIndex, bool restore_facing)
{
    if (!combatManager::ValidHex(destIndex))
        return 0;
    const EFacing oldFacing = facing;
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

i32 army::Teleport(i32 destIndex)
{
    bool turn;
    i32 sourceX = combatManager::GridX(gridIndex);
    i32 destX = combatManager::GridX(destIndex);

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
