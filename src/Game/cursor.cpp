#include "va.h"
#include "objnames.h"

#include "cursor.h"

#include "advmgr.h"
#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "remote.h"
#include "netmsg.h"
#include "sample.h"
#include "soundmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "textresource.h"
#include "winmgr.h"

enum ECursorMoveTuning {
    CURSOR_IRREGULAR_STEP_PIXELS = 10,
    CURSOR_IRREGULAR_MIDDLE_STEP_PIXELS =
        ADV_TILE_SIZE - 2 * CURSOR_IRREGULAR_STEP_PIXELS,
    CURSOR_WALK_FRAMES = 8
};

// The same speed setting indexes both the pixel step and the frame delay.
static const int giPixelsPerStep[] = {
    2, 8, CURSOR_IRREGULAR_STEP_PIXELS, 16, ADV_TILE_SIZE
};
static const int giStepDelay[] = { 100, 50, 50, 50, 100 };

// Current and queued walking sounds. The next sample starts when the
// eight-frame walk cycle wraps.
HSAMPLE hWalkSample = NULL;
sample* newWalkSample = NULL;

// animate_move clears this byte beside bHeroMoving. No read establishes
// its meaning.
static unsigned char bMoveSoundMade = 0;

void advManager::StartCursor(int direction)
{
    cursorDirection = direction;
    switch (cursorDirection) {
    case MAP_DIRECTION_NORTH:
        cursorSequence = hs_walk_n;
        break;
    case MAP_DIRECTION_NORTHEAST:
    case MAP_DIRECTION_NORTHWEST:
        cursorSequence = hs_walk_ne;
        break;
    case MAP_DIRECTION_EAST:
    case MAP_DIRECTION_WEST:
        cursorSequence = hs_walk_e;
        break;
    case MAP_DIRECTION_SOUTHEAST:
    case MAP_DIRECTION_SOUTHWEST:
        cursorSequence = hs_walk_se;
        break;
    case MAP_DIRECTION_SOUTH:
        cursorSequence = hs_walk_s;
        break;
    }
}

void advManager::StopCursor(bool standEnd)
{
    if (standEnd) {
        hero* curr = gpGame->GetCurrHero();
        if (curr)
            cursorSequence = curr->GetStandSequence();
        else
            cursorSequence = hs_stand_e;

        cursorFrameCount = 0;
        if (hWalkSample)
            gpSoundManager->StopSample(hWalkSample);
        hWalkSample = NULL;
        newWalkSample = NULL;
    }
    cursorTurning = 0;
}

void advManager::DrawCursor(int CellX, int CellY)
{
    if (!bShowIt || bSpecialHideCursor)
        return;

    int refX = (CellX + CURSOR_DEST_X0) * ADV_TILE_SIZE;
    int refY = (CellY + CURSOR_DEST_Y0) * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;

    hero* curr = gpGame->GetCurrHero();
    if (!curr)
        return;
    if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(curr->id, true);

        if (!GetCell(curr->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                cursorSequence, cursorFrameCount,
                CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
                ADV_TILE_SIZE, ADV_TILE_SIZE,
                gpWindowManager->screenBitmap,
                refX, refY, curr->GetHflip());
        }
        boatFlagIcons[currBoat->type][currBoat->playerOwner]
            ->DrawHero(
                cursorSequence,
                (cursorFrameCount + animCtr) % CURSOR_WALK_FRAMES,
                CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
                ADV_TILE_SIZE, ADV_TILE_SIZE,
                gpWindowManager->screenBitmap,
                refX, refY, curr->GetHflip());
        boatIcons[currBoat->type]->DrawHero(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    } else {
        flagIcons[curr->playerOwner]->DrawHero(
            cursorSequence, (cursorFrameCount + animCtr) % CURSOR_WALK_FRAMES,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
        cursorIcons[curr->hero_class]->DrawHero(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    }
}

void advManager::DrawCursorShadow(int CellX, int CellY)
{
    if (!bShowIt || bSpecialHideCursor)
        return;

    int refX = (CellX + CURSOR_DEST_X0) * ADV_TILE_SIZE;
    int refY = (CellY + CURSOR_DEST_Y0) * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;

    hero* curr = gpGame->GetCurrHero();
    if (!curr)
        return;
    if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(curr->id, true);
        boatIcons[currBoat->type]->DrawHeroShadow(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    } else {
        cursorIcons[curr->hero_class]->DrawHeroShadow(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    }
}

// The cursor covers three columns and two rows of the adventure view.
// Clip the source at the map edges and move the destination origin by
// the number of pixels removed at the top or left.
//
//                     view column
//                   8     9    10
//   (256,232) --> +-----+-----+-----+
//        row 7    |     |     |     |
//                 +-----+-----+-----+
//        row 8    |     |hero |     |
//                 +-----+-----+-----+
void advManager::DrawCursorAlpha()
{
    if (!bShowIt || bSpecialHideCursor)
        return;

    int refX = CURSOR_DEST_X0 * ADV_TILE_SIZE;
    int refY = CURSOR_DEST_Y0 * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;
    int clipx = 0;
    int clipy = 0;
    int rightClip = 0;
    int bottomClip = 0;

    if (map_origin.x + CURSOR_DEST_X0 < 0) {
        int shiftX = abs((map_origin.x + CURSOR_DEST_X0) * ADV_TILE_SIZE)
                   + scrollX;
        clipx += shiftX;
        refX += shiftX;
    }
    // Retail bug: the right and bottom edges leave out the scroll offset, so
    // a see-through hero that moves there is cut off in the wrong place.
    if (map_origin.x + CURSOR_DEST_X2 + 1 >= MAP_WIDTH)
        rightClip += abs((MAP_WIDTH - (map_origin.x + CURSOR_DEST_X2 + 1))
                         * ADV_TILE_SIZE);

    if (map_origin.y + CURSOR_DEST_Y0 < 0) {
        int shiftY = abs((map_origin.y + CURSOR_DEST_Y0) * ADV_TILE_SIZE)
                   + scrollY;
        clipy += shiftY;
        refY += shiftY;
    }
    if (map_origin.y + CURSOR_DEST_Y1 + 1 >= MAP_HEIGHT)
        bottomClip += abs((MAP_HEIGHT - (map_origin.y + CURSOR_DEST_Y1 + 1))
                          * ADV_TILE_SIZE);

    // Never read. The cursor sequence copied ahead of the draws.
    int sequence = cursorSequence;
    hero* curr = gpGame->GetCurrHero();

    if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(curr->id, true);
        boatFlagIcons[currBoat->type][curr->playerOwner]->DrawHeroAlpha(
            cursorSequence, (cursorFrameCount + animCtr) % CURSOR_WALK_FRAMES,
            clipx, clipy, HERO_BOAT_WIDTH - clipx - rightClip,
            HERO_BOAT_HEIGHT - clipy - bottomClip,
            gpWindowManager->screenBitmap, refX, refY,
            curr->GetHflip());
        boatIcons[currBoat->type]->DrawHeroAlpha(
            cursorSequence, cursorFrameCount, clipx, clipy,
            HERO_BOAT_WIDTH - clipx - rightClip,
            HERO_BOAT_HEIGHT - clipy - bottomClip,
            gpWindowManager->screenBitmap, refX, refY,
            curr->GetHflip());
    } else {
        flagIcons[curr->playerOwner]->DrawHeroAlpha(
            cursorSequence, (cursorFrameCount + animCtr) % CURSOR_WALK_FRAMES,
            clipx, clipy, HERO_BOAT_WIDTH - clipx - rightClip,
            HERO_BOAT_HEIGHT - clipy - bottomClip,
            gpWindowManager->screenBitmap, refX, refY,
            curr->GetHflip());
        cursorIcons[curr->hero_class]->DrawHeroAlpha(
            cursorSequence, cursorFrameCount, clipx, clipy,
            HERO_BOAT_WIDTH - clipx - rightClip,
            HERO_BOAT_HEIGHT - clipy - bottomClip,
            gpWindowManager->screenBitmap, refX, refY,
            curr->GetHflip());
    }

    if (bHeroMoving) {
        cursorFrameCount++;
        cursorFrameCount %= CURSOR_WALK_FRAMES;
        if (!cursorFrameCount && newWalkSample) {
            gpSoundManager->StopSample(hWalkSample);
            hWalkSample =
                gpSoundManager->MemorySample(newWalkSample);
            newWalkSample = NULL;
        }
    } else {
        cursorFrameCount = 0;
    }
}

void advManager::TurnTo(int newDirection)
{
    cursorDirection = newDirection;
    StopCursor(false);
}

int advManager::GetMoveShowIt(hero* currHero, int direction)
{
    int xInc = normalDirTable[direction].m_x;
    int yInc = normalDirTable[direction].m_y;

    if (gpCurPlayer->IsLocalHuman() || !gConfig.BlackoutComputer) {
        // Show a step if the viewer can see either end of it.
        if (MapExtraPosAndAdjacentsSet(currHero->mapX, currHero->mapY,
                                       currHero->mapZ, giCurWatchPlayerBit)
            || MapExtraPosAndAdjacentsSet(currHero->mapX + xInc,
                                          currHero->mapY + yInc,
                                          currHero->mapZ, giCurWatchPlayerBit))
            return 1;
    }
    return 0;
}

NewmapCell* advManager::end_move_hero(hero* curr, NewmapCell* returnCell,
        bool bIsRemoteMove, long iOrigX, long iOrigY, bool standEnd,
        int* bFoughtBattle)
{
    UpdateRadar(true, true, false, false, false);

    if (!bIsRemoteMove
        && (iOrigX != curr->mapX || iOrigY != curr->mapY)) {
        // Boarding and landing both bypass the adjacent-monster check.
        const bool landing = (curr->flags & hero::HERO_FLAG_IN_BOAT)
            && returnCell && returnCell->type == ANCHOR_POINT;
        if (!landing
            && (GetMapExtra(curr->mapX, curr->mapY, curr->mapZ) & MAP_EXTRA_MONSTER)
            && (!returnCell || returnCell->type != BOAT)) {
            if (!curr->IsFlying(false) || standEnd
                || curr->get_target() == curr->get_location())
                CheckAdjacentMon(bFoughtBattle);

            if (curr->playerOwner != giCurPlayer)
                returnCell = NULL;
        }
    }

    if (gpCurPlayer->IsLocalHuman())
        SetNoDialogMenus(1);
    return returnCell;
}

NewmapCell* advManager::handle_stop_on_trigger(hero* curr, NewmapCell* destCell, bool bIsRemoteMove, bool standEnd, int* bFoughtBattle, long curMoveCost, long nextMoveMinCost)
{
    StopCursor(true);

    if (bShowIt) {
        map_origin.x = curr->mapX - HERO_VIEW_TILE_X;
        map_origin.y = curr->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = curr->mapZ;
    }

    curr->targetX = curr->targetY = NO_HERO_TARGET;
    CompleteDraw(false);
    UpdateScreen();

    curr->currMobility -= curMoveCost;
    if (curr->currMobility < nextMoveMinCost) {
        curr->currMobility = 0;
        standEnd = true;
    }

    return end_move_hero(curr, destCell, bIsRemoteMove,
                       curr->mapX, curr->mapY, standEnd, bFoughtBattle);
}

// The hero moves to the destination first. The view then scrolls one
// tile into place. At ten pixels per frame the middle step absorbs the
// two extra pixels.
//
//   remaining offset   32 --10--> 22 --12--> 10 --10--> 0
void advManager::animate_move(hero* curr, int direction, int xInc, int yInc)
{
    scrollX = scrollY = 0;
    StartCursor(direction);
    bHeroMoving = true;

    curr->mapX += xInc;
    curr->mapY += yInc;

    if (bShowIt) {
        int speedIndex;
        speedIndex = gConfig.walkSpeed[gpCurPlayer->IsLocalHuman()];

        map_origin.x = curr->mapX - HERO_VIEW_TILE_X;
        map_origin.y = curr->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = curr->mapZ;
        gbForceCompleteDraw = 1;

        if (speedIndex == TSystemOptionsWindow::HERO_SPEED_JUMP) {
            CompleteDraw(false);
            gpWindowManager->UpdateScreen(
                ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                ADVENTURE_SCREEN_WIDTH, ADVENTURE_SCREEN_HEIGHT);
        } else {
            int walk_speed;
            int iScrollDelayValue;
            int iterations;
            static const int startVals[3] = { -ADV_TILE_SIZE, 0, ADV_TILE_SIZE };

            walk_speed = giPixelsPerStep[speedIndex];
            iScrollDelayValue = giStepDelay[speedIndex];
            iterations = ADV_TILE_SIZE / walk_speed;

            scrollX = startVals[xInc + 1];
            scrollY = startVals[yInc + 1];

            for (int i = 0; i < iterations; ++i) {
                unsigned long next_frame_time;
                next_frame_time = GameTime::Get() + iScrollDelayValue;

                if (walk_speed == CURSOR_IRREGULAR_STEP_PIXELS && i == 1) {
                    scrollX -= xInc * CURSOR_IRREGULAR_MIDDLE_STEP_PIXELS;
                    scrollY -= yInc * CURSOR_IRREGULAR_MIDDLE_STEP_PIXELS;
                } else {
                    scrollX -= xInc * walk_speed;
                    scrollY -= yInc * walk_speed;
                }

                CompleteDraw(false);
                gpWindowManager->UpdateScreen(
                    ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                    ADVENTURE_SCREEN_WIDTH, ADVENTURE_SCREEN_HEIGHT);
                GameTime::DelayTil(next_frame_time);
            }
        }
    }

    bHeroMoving = false;
    bMoveSoundMade = 0;
}

// A step can stop at an object before entering its cell. Boarding and
// disembarking record separate hide and show operations for the boat and
// hero. A remote step replays the move without sending another message.
NewmapCell* advManager::MoveHero(int direction, bool standEnd, type_point& trigger_point, int* bNoMove, bool bComputerMove, int* bFoughtBattle, bool bIsRemoteMove)
{
    int curMoveCost;
    int nextMoveMinCost;
    bool hasEvent = false;
    bool became_boat = false;
    NewmapCell* returnCell;
    hero* curr;
    int iOrigX;
    int iOrigY;
    int xInc;
    int yInc;

    if (gpCurPlayer->IsLocalHuman())
        SetNoDialogMenus(0);

    gbHitEvent = 0;
    *bFoughtBattle = 0;
    *bNoMove = 0;
    returnCell = NULL;

    curr = gpGame->GetCurrHero();
    iOrigX = curr->mapX;
    iOrigY = curr->mapY;
    xInc = normalDirTable[direction].m_x;
    yInc = normalDirTable[direction].m_y;

    trigger_point.x = curr->mapX + xInc;
    trigger_point.y = curr->mapY + yInc;
    trigger_point.z = curr->mapZ;

    bShowIt = GetMoveShowIt(curr, direction);
    if (pNetMsgHandler && pNetMsgHandler->IsInPopup())
        bShowIt = 0;

    // Never read.
    // The source cell and its terrain.
    NewmapCell* sourceCell = GetCell(curr->get_location());
    TTerrainType sourceGround = static_cast<TTerrainType>(sourceCell->GroundSet);
    NewmapCell* destCell = GetCell(trigger_point);
    boat* oldBoat;

    curMoveCost = GetTerrainCost(curr, curr->get_location(), direction,
                                 curr->currMobility);
    if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
        nextMoveMinCost = MinimumTerrainCost(
            destCell, curr->currMobility - curMoveCost, curr->get_secondary_skill(eSecSkillPathfinding),
            eMasteryInvalid, eMasteryInvalid,
            curr->heroArmy.get_creature_total(eCreatureNomad) > 0);
    } else {
        // Retail bug: only the spells count here, not Angel Wings or Boots of
        // Levitation. The cost comes out too high on cursed ground with slow
        // terrain. It also does over an obstacle or water, if a weaker spell
        // of the same kind is active. The hero then loses the points left
        // and can hang there.
        nextMoveMinCost = MinimumTerrainCost(
            destCell, curr->currMobility - curMoveCost, curr->get_secondary_skill(eSecSkillPathfinding),
            curr->flightLevel, curr->waterWalkLevel,
            curr->heroArmy.get_creature_total(eCreatureNomad) > 0);
    }

    if (!bIsRemoteMove && curr->currMobility < curMoveCost) {
        *bNoMove = 1;
        curr->currMobility = 0;
        StopCursor(true);
        return end_move_hero(curr, returnCell, bIsRemoteMove, iOrigX, iOrigY,
                             standEnd, bFoughtBattle);
    }

    MobilizeCurrHero();
    if (bShowIt)
        cursorVisible = true;
    if (cursorDirection != direction)
        TurnTo(direction);
    curr->facing = direction;

    if ((curr->flags & hero::HERO_FLAG_IN_BOAT)
        && destCell->type == ANCHOR_POINT) {
        oldBoat = gpGame->GetHeroBoat(curr->id, true);
        // Never read. The cell the boat is left on.
        NewmapCell* heroCell = GetCell(curr->get_location());

        if (gbRemoteOn && bIsRemoteMove) {
            curr->restore_cell();
            curr->flags &= ~hero::HERO_FLAG_IN_BOAT;
        }

        gpGame->record_hide_hero(curr, curr->playerOwner, false);
        gpGame->record_show_boat(oldBoat, curr->get_location());
        gpGame->record_show_hero(curr, curr->playerOwner, trigger_point, false);

        oldBoat->mapX = curr->mapX;
        oldBoat->mapY = curr->mapY;
        oldBoat->mapZ = curr->mapZ;
        oldBoat->obscure_cell();
        oldBoat->facing = curr->facing;
        oldBoat->occupied = 0;
        cursorVisible = false;
        became_boat = true;
        StopCursor(true);
        CompleteDraw(false);
        UpdateScreen();
    }

    if (bShowRoute) {
        unsigned short* route =
            GetRouteArrayPtr(curr->mapX + xInc, curr->mapY + yInc, curr->mapZ);
        *route = 0;
    }

    // Redundant. Nothing clears sendMove.
    bool sendMove = true;
    bool enteredBoat = false;
    if ((!curr->IsFlying(false) || curr->get_target() == trigger_point)
        && destCell->is_trigger
        && gpAdvManager->ValidMoveWithEvent(curr, direction)) {
        switch (destCell->type) {
        case BOAT:
            if (curr->flags & hero::HERO_FLAG_IN_BOAT)
                return end_move_hero(curr, returnCell, bIsRemoteMove,
                                   iOrigX, iOrigY, standEnd,
                                   bFoughtBattle);
            else {
                gpGame->record_hide_hero(curr, curr->playerOwner, false);
                gpGame->record_hide_boat(&gpGame->boatPool[destCell->extraInfo],
                                       true, curr->id);
                gpGame->record_show_hero(curr, curr->playerOwner,
                                       trigger_point, true);
                became_boat = true;
                if (gbRemoteOn && bIsRemoteMove) {
                    curr->restore_cell();
                    enteredBoat = true;
                } else {
                    StopCursor(true);
                    cursorVisible = false;
                    FizzleCenter(FIZZLE_SOUND_KILL_FADE);
                }
            }
            break;

        case HERO:
            if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
                if (!(gpGame->GetHero(destCell->extraInfo)->flags
                      & hero::HERO_FLAG_IN_BOAT))
                    return end_move_hero(curr, returnCell, bIsRemoteMove,
                                       iOrigX, iOrigY, standEnd,
                                       bFoughtBattle);
            }
            if (!curr->IsFlying(true))
                return handle_stop_on_trigger(
                    curr, destCell, bIsRemoteMove, standEnd,
                    bFoughtBattle, curMoveCost, nextMoveMinCost);
            break;

        case TOWN:
            if (!gpGame->OnSameTeam(
                    gpGame->GetTown(destCell->extraInfo)->playerOwner,
                    giCurPlayer)
                && gpGame->GetTown(destCell->extraInfo)->HasGarrison())
                return handle_stop_on_trigger(
                    curr, destCell, bIsRemoteMove, standEnd,
                    bFoughtBattle, curMoveCost, nextMoveMinCost);
            break;

        case BORDER_GATE:
            if (!(gpGame->GuardFlags[destCell->objectIndex]
                  & giCurPlayerBit))
                return handle_stop_on_trigger(
                    curr, destCell, bIsRemoteMove, standEnd,
                    bFoughtBattle, curMoveCost, nextMoveMinCost);
            break;

        default:
            if (akAdvObjectTypeTraits[destCell->type].m_stopOnTrigger
                && (!curr->IsFlying(true)))
                return handle_stop_on_trigger(
                    curr, destCell, bIsRemoteMove, standEnd,
                    bFoughtBattle, curMoveCost, nextMoveMinCost);
            break;
        }
    }

    if (!bIsRemoteMove && !ValidMove(curr, direction, 0, false)) {
        if (bComputerMove)
            curr->currMobility = 0;
        return end_move_hero(curr, returnCell, bIsRemoteMove, iOrigX, iOrigY,
                             standEnd, bFoughtBattle);
    }

    if (!bIsRemoteMove && sendMove) {
        CMCMoveHero msg(curr->id, direction, standEnd, curr->get_location());
        SendMapChange(&msg);
    }
    if (bIsRemoteMove && !gbFollowPlayerMode)
        curr->restore_cell();

    // Retail bug: the step is recorded before the tiles it opens. A replay
    // walks the hero of an ally into the fog first and then stops to draw
    // the opened tiles, so the hero moves in jerks. An enemy's hero opens
    // no tiles for the viewer.
    if (!became_boat)
        gpGame->record_move(curr, direction, trigger_point);

    gpGame->SetVisibility(curr->mapX + xInc, curr->mapY + yInc, curr->mapZ,
                          curr->playerOwner, curr->GetVisibility(),
                          bIsRemoteMove);

    if (gbRemoteOn && bIsRemoteMove) {
        unsigned short teamMask = gpGame->GetTeamMask(curr->playerOwner);
        int playerBit = 1 << gpGame->GetLocalPlayerGamePos();
        if (playerBit & teamMask)
            UpdateRadar(true, true, false, false, false);
    }

    gbForceCompleteDraw = 1;
    if (gbRemoteOn && !gbFollowPlayerMode
        && !gpCurPlayer->IsLocalHuman() && bIsRemoteMove) {
        curr->mapX += xInc;
        curr->mapY += yInc;
        if (enteredBoat)
            DoEventBoat(curr, destCell);
        DemobilizeCurrHero();
        return NULL;
    }

    animate_move(curr, direction, xInc, yInc);

    curr->currMobility -= curMoveCost;
    if (curr->currMobility < nextMoveMinCost) {
        curr->currMobility = 0;
        standEnd = true;
    }

    // Retail bug: a hero with Fly or Water Walk also sets off events that it
    // only passes over, and the move ends there.
    hasEvent = !bIsRemoteMove && destCell->HasTriggerableEvent();
    if (!bComputerMove && hasEvent)
        standEnd = true;
    StopCursor(standEnd);
    if (bComputerMove && standEnd && bShowIt) {
        CompleteDraw(false);
        UpdateScreen();
    }

    TTerrainType ground = static_cast<TTerrainType>(GetCell(get_map_center())->GroundSet);
    if (ground != lastTerrain) {
        lastTerrain = ground;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

        sample* walkSample = cursorSamples[
            GetCell(curr->get_location())->GroundSet];
        if (curr->IsFlying(false))
            walkSample = cursorSamples[CURSOR_FLIGHT_SAMPLE];
        walkSample->memSample.memLooping = MILES_LOOP_FOREVER;
        if (cursorFrameCount) {
            newWalkSample = walkSample;
        } else {
            newWalkSample = NULL;
            gpSoundManager->StopSample(hWalkSample);
            hWalkSample = gpSoundManager->MemorySample(walkSample);
        }
    }

    SetEnvironmentOrigin(get_map_center(), 0);
    scrollX = scrollY = 0;

    NewmapCell* eventCell = GetCell(trigger_point);
    if (eventCell->is_trigger
        || ((curr->flags & hero::HERO_FLAG_IN_BOAT)
            && eventCell->type == ANCHOR_POINT)) {
        if ((!curr->IsFlying(false)
             || curr->get_target() == trigger_point)
            && (!akAdvObjectTypeTraits[eventCell->type].m_stopOnTrigger
                || !curr->IsFlying(true)
                || eventCell->type == BOAT))
            returnCell = eventCell;

        switch (eventCell->type) {
        case GARRISON:
            if (curr->get_target() != trigger_point && gpCurPlayer->IsHuman()) {
                garrison* currentGarrison = gpGame->GetGarrison(eventCell->extraInfo);
                if (gpGame->OnSameTeam(giCurPlayer, currentGarrison->playerOwner))
                    returnCell = NULL;
            }
            break;

        case BORDER_GATE:
            if (curr->get_target() != trigger_point
                && gpCurPlayer->IsHuman())
                returnCell = NULL;
            break;

        case TERRAIN_CACTUS:
        case TERRAIN_CRATER:
        case TERRAIN_DEAD_VEGETATION:
        case TERRAIN_FLOWER:
        case TERRAIN_HOLE:
        case TERRAIN_LAKE:
        case TERRAIN_LAVA_LAKE:
        case TERRAIN_MANDRAKE:
        case TERRAIN_MOUND:
        case TERRAIN_MOUNTAIN:
        case TERRAIN_OUTCROPPING:
        case TERRAIN_ROCK:
        case TERRAIN_SAND_DUNE:
        case TERRAIN_SHRUB:
        case TERRAIN_STUMP:
        case TERRAIN_TREE:
        case TERRAIN_VOLCANO:
            returnCell = NULL;
            break;
        }
    }

    returnCell = end_move_hero(curr, returnCell, bIsRemoteMove,
                             iOrigX, iOrigY, standEnd, bFoughtBattle);
    // Retail bug: a monster beside the tile is fought first. If the hero
    // dies there, the event is still given to the dead hero.
    if (hasEvent) {
        gbHitEvent = 1;
        StopCursor(true);
        HandleMapEvent(curr, destCell, trigger_point, !bComputerMove);
    }
    return returnCell;
}

// Stop for a wandering monster in any neighboring square. The invalid
// coordinate means no monster is excluded from the search.
//
// Never read.
// unusedZero and the second lookup stored in heroCell.
void advManager::CheckAdjacentMon(int* bFoughtBattle)
{
    hero* curr = gpGame->GetCurrHero();
    type_point location(curr->mapX, curr->mapY, curr->mapZ);
    type_point monster;
    int unusedZero = 0;
    NewmapCell* monsterCell;
    NewmapCell* heroCell;

    if (FindAdjacentMonster(location, monster, NO_PATH_POINT)) {
        StopCursor(true);
        curr->targetY = NO_HERO_TARGET;
        curr->targetX = NO_HERO_TARGET;
        CompleteDraw(false);
        UpdateScreen();

        monsterCell = GetCell(monster);
        heroCell = GetCell(curr->get_location());
        // Retail bug: the hero panel is not drawn again after this fight. The
        // skills of an artifact won from the monsters are missing there until
        // the next event or selection.
        DoEventWanderingMonster(monsterCell, curr, monster,
                                gpCurPlayer->IsLocalHuman()
                                    && !gbGoSolo);
        *bFoughtBattle = 1;
    }
}

int advManager::ValidMoveWithEvent(hero* thisHero, int direction)
{
    int deltaX = normalDirTable[direction].m_x;
    int deltaY = normalDirTable[direction].m_y;
    int destX = thisHero->mapX + deltaX;
    int destY = thisHero->mapY + deltaY;

    if (destX < 0 || destX > MAP_WIDTH - 1
            || destY < 0 || destY > MAP_HEIGHT - 1)
        return 0;

    NewmapCell* destCell = map->cell(destX, destY, thisHero->mapZ);
    switch (destCell->type) {
    case HERO:
        if (thisHero->flags & hero::HERO_FLAG_IN_BOAT) {
            if (gpGame->GetHero(destCell->extraInfo)->flags
                & hero::HERO_FLAG_IN_BOAT)
                return 1;
            return 0;
        }
        return 1;
    }
    return ValidMove(thisHero, direction, 1, false);
}

int advManager::ValidMove(const hero* currHero, int direction, int bWithEvent,
                          bool normal_move_only)
{
    int deltaX = normalDirTable[direction].m_x;
    int deltaY = normalDirTable[direction].m_y;
    int srcX = currHero->mapX;
    int srcY = currHero->mapY;
    int destX = srcX + deltaX;
    int destY = srcY + deltaY;

    if (destX < 0 || destX >= MAP_WIDTH)
        return 0;
    // Retail bug: destY is tested against the width (harmless: maps are
    // square).
    if (destY < 0 || destY >= MAP_WIDTH)
        return 0;

    if (currHero->IsFlying(false) && !normal_move_only)
        return 1;

    NewmapCell* destCell = map->cell(destX, destY, currHero->mapZ);
    NewmapCell* srcCell = map->cell(srcX, srcY, currHero->mapZ);

    if (destCell->IsBlocked)
        return 0;

    if (destCell->GroundSet == eTerrainWater) {
        if (!(currHero->flags & hero::HERO_FLAG_IN_BOAT)
                && !(currHero->CanWalkOnWater(false) && !normal_move_only)) {
            if (!(destCell->type == BOAT && destCell->is_trigger)
                    && !(destCell->type == SHIPWRECK
                         && destCell->is_trigger))
                return 0;
        }

        // A boat can move diagonally only if both side cells are water.
        //
        //   S ~     S #       S start, D destination
        //   ~ D     ~ D       ~ water, # land
        //   open    blocked
        if (srcCell->GroundSet == eTerrainWater && deltaX && deltaY
                && !(currHero->CanWalkOnWater(false) && !normal_move_only)) {
            if (map->cell(srcX + deltaX, srcY, currHero->mapZ)->GroundSet
                    != eTerrainWater
                || map->cell(srcX, srcY + deltaY, currHero->mapZ)->GroundSet
                    != eTerrainWater)
                return 0;
        }
    } else {
        if ((currHero->flags & hero::HERO_FLAG_IN_BOAT)
            && destCell->type != ANCHOR_POINT)
            return 0;
        if ((currHero->flags & hero::HERO_FLAG_IN_BOAT)
            && destCell->type == ANCHOR_POINT)
            return 1;
    }

    // Objects with restricted approaches cannot be crossed on the north
    // side. Check the source when moving north and the destination when
    // moving south.
    int stepsNorth = (1 << direction) & MAP_STEPS_NORTH;
    int stepsSouth = (1 << direction) & MAP_STEPS_SOUTH;
    if (stepsNorth) {
        if (srcCell->cell_is_trigger()
                && !akAdvObjectTypeTraits[srcCell->get_map_object()].m_approachFromAnyDirection)
            return 0;
    }
    if (stepsSouth) {
        if (destCell->cell_is_trigger()
                && !akAdvObjectTypeTraits[destCell->get_map_object()].m_approachFromAnyDirection)
            return 0;
    }

    if (destCell->type == HERO
            && destCell->get_map_object() == SANCTUARY) {
        hero* occupant = gpGame->GetHero(destCell->extraInfo);
        if (occupant->playerOwner != currHero->playerOwner)
            return 0;
    }

    return 1;
}

void advManager::OnMoveHero(CMapChange* pMapChange)
{
    CMCMoveHero* change = static_cast<CMCMoveHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    NewmapCell* eventCell;
    if (currentHero->get_location() != change->m_point)
        return;

    gpAdvManager->SetHeroContext(THeroID(change->m_heroId));
    type_point trigger_point;
    int dummy1;
    int dummy2;
    eventCell = MoveHero(
        change->m_dir, change->m_standEnd != 0, trigger_point, &dummy1,
        true, &dummy2, true);
    if (eventCell) {
        switch (eventCell->type) {
        case ANCHOR_POINT:
        case BOAT:
            DoAIEvent(eventCell, currentHero, trigger_point);
            break;
        }
    }
}

void advManager::OnTeleportHero(CMapChange* pMapChange)
{
    CMCTeleportHero* change = static_cast<CMCTeleportHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    TeleportTo(currentHero, change->m_point, NULL, true, true, false);
}

void advManager::OnClaimMine(CMapChange* pMapChange)
{
    CMCClaimMine* change = static_cast<CMCClaimMine*>(pMapChange);
    gpGame->ClaimMine(change->m_mineId, change->m_playerPos,
                      const_remote_action);
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::OnClaimTown(CMapChange* pMapChange)
{
    CMCClaimTown* change = static_cast<CMCClaimTown*>(pMapChange);
    gpGame->ClaimTown(change->m_townId, change->m_playerPos, true, true);
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::OnBuildBoat(CMapChange* pMapChange)
{
    // Retail bug: the message carries the position and player only. The
    // other players see a shipyard boat even when a spell created it.
    CMCBuildBoat* change = static_cast<CMCBuildBoat*>(pMapChange);
    gpGame->CreateBoat(change->m_point.x, change->m_point.y, change->m_point.z,
                       change->m_playerPos, true, BOAT_TYPE_SHIPYARD);
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::OnEraseObject(CMapChange* pMapChange)
{
    CMCEraseObject* change = static_cast<CMCEraseObject*>(pMapChange);
    NewmapCell* cell = GetCell(change->m_point);
    EraseObj(cell, change->m_point, false);
    CompleteDraw(false);
    UpdateScreen();
}

// The hero lookup result is stored twice in the same pointer. The second
// store changes nothing.
void advManager::OnDeadHero(CMapChange* pMapChange)
{
    CMCDeadHero* change = static_cast<CMCDeadHero*>(pMapChange);
    hero* currentHero = currentHero = gpGame->GetHero(change->m_heroId);
    if (currentHero->get_location() != change->m_point)
        return;
    currentHero->Deallocate(true, true);
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::OnRecruitHero(CMapChange* pMapChange)
{
    CMCRecruitHero* change = static_cast<CMCRecruitHero*>(pMapChange);
    // Never read.
    // The cell lookup precedes the hero lookup.
    NewmapCell* cell = gpGame->get_cell(change->m_point);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    currentHero->mapX = change->m_point.x;
    currentHero->mapY = change->m_point.y;
    currentHero->mapZ = change->m_point.z;
    currentHero->flags = 0;
    currentHero->facing = MAP_DIRECTION_EAST;
    currentHero->playerOwner = static_cast<signed char>(change->m_playerPos);
    currentHero->obscure_cell();
}

void advManager::OnDeadPlayer(CMapChange* pMapChange)
{
    CMCDeadPlayer* change = static_cast<CMCDeadPlayer*>(pMapChange);
    sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
            gpGame->GetPlayerName(change->m_playerPos));
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                 RES_COLOR, change->m_playerPos, const_no_resource, -1,
                 NORMAL_DIALOG_NO_SPECIAL, PLAYER_DEFEATED_TIMEOUT_MS);
}

void advManager::OnClaimGenerator(CMapChange* pMapChange)
{
    CMCClaimGenerator* change =
        static_cast<CMCClaimGenerator*>(pMapChange);
    gpGame->ClaimGenerator(change->m_generatorId, change->m_playerPos);
}

void advManager::OnClaimGarrison(CMapChange* pMapChange)
{
    CMCClaimGarrison* change =
        static_cast<CMCClaimGarrison*>(pMapChange);
    gpGame->ClaimGarrison(change->m_garrisonId, change->m_playerPos);
}

void advManager::OnClaimShipYard(CMapChange* pMapChange)
{
    CMCClaimShipYard* change =
        static_cast<CMCClaimShipYard*>(pMapChange);
    gpGame->ClaimShipyard(change->m_point, change->m_playerPos);
}

void advManager::OnHideHero(CMapChange* pMapChange)
{
    CMCHideHero* change = static_cast<CMCHideHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    if (!currentHero)
        return;
    currentHero->restore_cell();
}

void advManager::ProcessMapChangeNew(CMapChange* pMapChange)
{
    switch (pMapChange->m_subType) {
    case RS_MOVE_HERO:
        OnMoveHero(pMapChange);
        break;
    case RS_TELEPORT_HERO:
        OnTeleportHero(pMapChange);
        break;
    case RS_CLAIM_MINE:
        OnClaimMine(pMapChange);
        break;
    case RS_CLAIM_TOWN:
        OnClaimTown(pMapChange);
        break;
    case RS_BUILD_BOAT:
        OnBuildBoat(pMapChange);
        break;
    case RS_ERASE_OBJECT:
        OnEraseObject(pMapChange);
        break;
    case RS_DEAD_HERO:
        OnDeadHero(pMapChange);
        break;
    case RS_RECRUIT_HERO:
        OnRecruitHero(pMapChange);
        break;
    case RS_DEAD_PLAYER:
        OnDeadPlayer(pMapChange);
        break;
    case RS_CLAIM_GENERATOR:
        OnClaimGenerator(pMapChange);
        break;
    case RS_CLAIM_GARRISON:
        OnClaimGarrison(pMapChange);
        break;
    case RS_CLAIM_SHIPYARD:
        OnClaimShipYard(pMapChange);
        break;
    case RS_HIDE_HERO:
        OnHideHero(pMapChange);
        break;
    }
}

void SendMapChange(CMapChange* pMapChange)
{
    if (!gbThisNetGotAdventureControl)
        return;
    if (!gbRemoteOn)
        return;
    TransmitRemoteData(pMapChange, NET_MESSAGE_RECIPIENT_ALL, false, true);
}
