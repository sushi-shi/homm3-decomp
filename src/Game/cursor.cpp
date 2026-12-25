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
DATA(0x0063d6c8) static const int giPixelsPerStep[] = {
    2, 8, CURSOR_IRREGULAR_STEP_PIXELS, 16, ADV_TILE_SIZE
};
DATA(0x0063d6dc) static const int giStepDelay[] = { 100, 50, 50, 50, 100 };

// Current and queued walking sounds. The next sample starts when the
// eight-frame walk cycle wraps.
DATA(0x006968e0) HSAMPLE hWalkSample = NULL;
DATA(0x006968e4) sample* newWalkSample = NULL;

// animate_move clears this byte beside bHeroMoving. No read establishes
// its meaning.
//
// Evidence: Complete 0x4805af addresses the byte after newWalkSample.
// Android HD 0xffe3e clears bHeroMoving, then 0xffe42..0xffe44 clears
// the private byte at 0x2a2f84, between the two exported walk handles.
DATA(0x006968e8) static unsigned char bMoveSoundMade = 0;

DC_ADDRESS(0x079a48, 0x3c)
MAC_ADDRESS(0x08e514, 0x60)
DC_LOC(52, 29)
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

VA(0x0047f7d0, 0x82)
DC_ADDRESS(0x079a84, 0x86)
MAC_ADDRESS(0x08e574, 0xc4)
OD_ADDRESS(0x4e61f0, 0x9e)
DC_LOC(85, 22)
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

VA(0x0047f860, 0x2D9)
DC_ADDRESS(0x079b0c, 0x39c)
MAC_ADDRESS(0x08e638, 0x37c)
OD_ADDRESS(0x4e62c0, 0x2a8)
DC_LOC(110, 85)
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

VA(0x0047fb40, 0x140)
DC_ADDRESS(0x079ea8, 0x17c)
MAC_ADDRESS(0x08e9b4, 0x198)
OD_ADDRESS(0x4e6620, 0x137)
DC_LOC(199, 46)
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
VA(0x0047fc80, 0x35A)
DC_ADDRESS(0x07a024, 0x402)
MAC_ADDRESS(0x08eb4c, 0x404)
OD_ADDRESS(0x4e67b0, 0x466)
DC_LOC(247, 131)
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

    // Dead in retail (never read; SoD 3.1 /Od 0x4e67b0, unconfirmed in
    // Complete): the cursor sequence copied ahead of the draws.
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

VA(0x0047ffe0, 0x1A)
DC_ADDRESS(0x07a428, 0x34)
MAC_ADDRESS(0x08ef50, 0x28)
OD_ADDRESS(0x4e6dc0, 0x2b)
DC_LOC(386, 4)
void advManager::TurnTo(int newDirection)
{
    cursorDirection = newDirection;
    StopCursor(false);
}

VA(0x00480000, 0x84)
DC_ADDRESS(0x07a45c, 0x74)
MAC_ADDRESS(0x08ef78, 0xd0)
OD_ADDRESS(0x4e6e00, 0xb1)
DC_LOC(393, 17)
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

// Original DC end_move_hero public encodes _NJJ2: both flags are bool.
VA(0x00480090, 0x1A4)
DC_ADDRESS(0x07a4d0, 0x1f4)
MAC_ADDRESS(0x08f048, 0x268)
OD_ADDRESS(0x4e6ee0, 0x13e)
DC_LOC(420, 29)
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

// Original DC handle_stop_on_trigger public encodes _N2: both flags are bool.
VA(0x00480240, 0x131)
DC_ADDRESS(0x07a6c4, 0x130)
MAC_ADDRESS(0x08f2b0, 0x108)
OD_ADDRESS(0x4e7070, 0x121)
DC_LOC(458, 25)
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
VA(0x00480380, 0x25C)
DC_ADDRESS(0x07a7f4, 0x25e)
MAC_ADDRESS(0x08f3b8, 0x1e8)  // exhaustive order + timeGetTime call
OD_ADDRESS(0x4e71e0, 0x278)
DC_LOC(490, 69)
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
            DATA(0x0063d6f0)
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
//
// Evidence: DC expands IsFlying(true) with the private can_land check.
// Mac 0x90374 and 0x904fc construct the view center before the terrain
// and sound updates. SoD 3.1 at 0x4e7500 takes the boat's address through
// the vector subscript.
VA(0x004805e0, 0x131C)
DC_ADDRESS(0x07aa54, 0x1166)
MAC_ADDRESS(0x08f5a0, 0x1578)  // ret 0x1c + caller arg order/call set
DC_LOC(570, 781)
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

    // Dead in retail (never read; SoD 3.1 /Od 0x4e7500, unconfirmed in Complete):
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
        // Dead in retail (never read; SoD 3.1 /Od 0x4e7500, unconfirmed in
        // Complete): the cell the boat is left on.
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

    // Dead in retail (redundant; SoD 3.1 /Od 0x4e7500, unconfirmed in
    // Complete): nothing clears sendMove.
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
// Dead in retail (never read; SoD 3.1 /Od 0x4e8a00, unconfirmed in Complete):
// unusedZero and the second lookup stored in heroCell.
VA(0x00481900, 0x1C1)
DC_ADDRESS(0x07bbbc, 0x210)
MAC_ADDRESS(0x090b18, 0x1a4)  // exhaustive cursor-tail order/call set
OD_ADDRESS(0x4e8a00, 0x136)
DC_LOC(961, 25)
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

VA(0x00481ad0, 0x10D)
DC_ADDRESS(0x07bdcc, 0x116)
MAC_ADDRESS(0x090cbc, 0x130)
OD_ADDRESS(0x4e8b90, 0xff)
DC_LOC(989, 31)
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

VA(0x00481be0, 0x2ED)
DC_ADDRESS(0x07bee4, 0x2f4)
MAC_ADDRESS(0x090dec, 0x3f8)
OD_ADDRESS(0x4e8cd0, 0x35f)
DC_LOC(1027, 94)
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

VA(0x00481ed0, 0xF9)
DC_ADDRESS(0x07c1d8, 0x108)
MAC_ADDRESS(0x0911e4, 0x1bc)
OD_ADDRESS(0x4e9110, 0xde)
DC_LOC(1124, 32)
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

DC_ADDRESS(0x07c2e0, 0x48)
MAC_ADDRESS(0x0913a0, 0x64)
DC_LOC(1158, 7)
void advManager::OnTeleportHero(CMapChange* pMapChange)
{
    CMCTeleportHero* change = static_cast<CMCTeleportHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    TeleportTo(currentHero, change->m_point, NULL, true, true, false);
}

DC_ADDRESS(0x07c328, 0x68)
MAC_ADDRESS(0x091404, 0x64)
DC_LOC(1167, 8)
void advManager::OnClaimMine(CMapChange* pMapChange)
{
    CMCClaimMine* change = static_cast<CMCClaimMine*>(pMapChange);
    gpGame->ClaimMine(change->m_mineId, change->m_playerPos,
                      const_remote_action);
    CompleteDraw(false);
    UpdateScreen();
}

DC_ADDRESS(0x07c390, 0x36)
MAC_ADDRESS(0x091468, 0x68)
DC_LOC(1177, 7)
void advManager::OnClaimTown(CMapChange* pMapChange)
{
    CMCClaimTown* change = static_cast<CMCClaimTown*>(pMapChange);
    gpGame->ClaimTown(change->m_townId, change->m_playerPos, true, true);
    CompleteDraw(false);
    UpdateScreen();
}

DC_ADDRESS(0x07c3c8, 0x58)
MAC_ADDRESS(0x0914d0, 0x84)
DC_LOC(1186, 8)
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

DC_ADDRESS(0x07c420, 0x4e)
MAC_ADDRESS(0x091554, 0x6c)
DC_LOC(1196, 10)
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
//
// Evidence: SoD 3.1 calls GetHero once. At 0x4e9494..0x4e949d it stores,
// reloads and stores [ebp-0xc] before setting up the location comparison.
// A duplicated initializer fits those writes. A reference or an assignment
// in the condition does not.
DC_ADDRESS(0x07c470, 0xac)
MAC_ADDRESS(0x0915c0, 0x148)
DC_LOC(1208, 13)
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

DC_ADDRESS(0x07c51c, 0x66)
MAC_ADDRESS(0x091708, 0xa0)
DC_LOC(1224, 19)
void advManager::OnRecruitHero(CMapChange* pMapChange)
{
    CMCRecruitHero* change = static_cast<CMCRecruitHero*>(pMapChange);
    // Dead in retail (never read; SoD 3.1 /Od 0x4e9510, unconfirmed in Complete):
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

DC_ADDRESS(0x07c584, 0x5c)
MAC_ADDRESS(0x0917a8, 0xb4)
DC_LOC(1245, 6)
void advManager::OnDeadPlayer(CMapChange* pMapChange)
{
    CMCDeadPlayer* change = static_cast<CMCDeadPlayer*>(pMapChange);
    sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
            gpGame->GetPlayerName(change->m_playerPos));
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                 RES_COLOR, change->m_playerPos, const_no_resource, -1,
                 NORMAL_DIALOG_NO_SPECIAL, PLAYER_DEFEATED_TIMEOUT_MS);
}

DC_ADDRESS(0x07c5e0, 0x68)
MAC_ADDRESS(0x09185c, 0x34)
DC_LOC(1253, 5)
void advManager::OnClaimGenerator(CMapChange* pMapChange)
{
    CMCClaimGenerator* change =
        static_cast<CMCClaimGenerator*>(pMapChange);
    gpGame->ClaimGenerator(change->m_generatorId, change->m_playerPos);
}

DC_ADDRESS(0x07c648, 0x1a)
MAC_ADDRESS(0x091890, 0x34)
DC_LOC(1260, 5)
void advManager::OnClaimGarrison(CMapChange* pMapChange)
{
    CMCClaimGarrison* change =
        static_cast<CMCClaimGarrison*>(pMapChange);
    gpGame->ClaimGarrison(change->m_garrisonId, change->m_playerPos);
}

DC_ADDRESS(0x07c664, 0x24)
MAC_ADDRESS(0x0918c4, 0x34)
DC_LOC(1267, 5)
void advManager::OnClaimShipYard(CMapChange* pMapChange)
{
    CMCClaimShipYard* change =
        static_cast<CMCClaimShipYard*>(pMapChange);
    gpGame->ClaimShipyard(change->m_point, change->m_playerPos);
}

VA(0x00481fd0, 0x32)
DC_ADDRESS(0x07c688, 0x32)
MAC_ADDRESS(0x0918f8, 0x54)
OD_ADDRESS(0x4e9780, 0x40)
DC_LOC(1274, 10)
void advManager::OnHideHero(CMapChange* pMapChange)
{
    CMCHideHero* change = static_cast<CMCHideHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    if (!currentHero)
        return;
    currentHero->restore_cell();
}

VA(0x00482010, 0x328)
DC_ADDRESS(0x07c6bc, 0x33c)
MAC_ADDRESS(0x09194c, 0xa4)
OD_ADDRESS(0x4e97d0, 0x12f)
DC_LOC(1286, 55)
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

VA(0x00482390, 0x21)
DC_ADDRESS(0x07c9f8, 0x34)
MAC_ADDRESS(0x0919f0, 0x4c)
OD_ADDRESS(0x4e9950, 0x38)
DC_LOC(1343, 11)
void SendMapChange(CMapChange* pMapChange)
{
    if (!gbThisNetGotAdventureControl)
        return;
    if (!gbRemoteOn)
        return;
    TransmitRemoteData(pMapChange, NET_MESSAGE_RECIPIENT_ALL, false, true);
}
