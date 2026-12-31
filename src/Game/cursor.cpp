#include "era.h"
#include "era_sites.h"
#include "era_before_battle.h"
#include "era_beasts.h"
#include "era_enhancement.h"
#include "era_fate.h"
#include "era_career.h"
#include "era_hooks.h"
#include "objnames.h"

#include "cursor.h"

#include "advmgr.h"
#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "hdoptions.h"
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
#include "town.h"
#include "winmgr.h"
#include "Platform/Sound.h"

enum ECursorMoveTuning {
    CURSOR_IRREGULAR_STEP_PIXELS = 10,
    CURSOR_IRREGULAR_MIDDLE_STEP_PIXELS =
        ADV_TILE_SIZE - 2 * CURSOR_IRREGULAR_STEP_PIXELS,
    CURSOR_WALK_FRAMES = 8
};

// The same speed setting indexes both the pixel step and the frame delay.
static const i32 giPixelsPerStep[] = {
    2, 8, CURSOR_IRREGULAR_STEP_PIXELS, 16, ADV_TILE_SIZE
};
static const i32 giStepDelay[] = { 100, 50, 50, 50, 100 };

// Current and queued walking sounds. The next sample starts when the
// eight-frame walk cycle wraps.
platform::Sample hWalkSample = NULL;
sample* newWalkSample = NULL;

// HD's walk at 60 frames a second (UI.AdvMgr.HigherFPS). The frames one
// step of a hero takes, by speed setting: a walk and a gallop last as long
// as in the original, 200 and 100 ms, a canter 133 ms instead of 150.
//
//     setting    0   walk   canter   gallop
//     frames    24     12        8        6
static const i32 g_smoothStepFrames[] = { 24, 12, 8, 6 };
// The walk cycle keeps its pace: it moves on with every third frame.
const i32 SMOOTH_FRAMES_PER_WALK_FRAME = 3;
static bool g_smoothStep = false;
static u32 g_smoothStepDraws = 0;

namespace {
// The latest times of a measurement; a new one takes the oldest's place.
class TLatestTimes {
public:
    enum { MAX_TIMES = 40 };

    explicit TLatestTimes(i32 size) : m_size(size), m_count(0), m_next(0) {}
    void Clear()
    {
        m_count = 0;
        m_next = 0;
    }
    void Add(i32 milliseconds)
    {
        m_times[m_next] = milliseconds;
        m_next = (m_next + 1) % m_size;
        if (m_count < m_size)
            ++m_count;
    }
    bool IsFull() const { return m_count == m_size; }
    i32 CountOver(i32 milliseconds) const
    {
        i32 count = 0;
        for (i32 i = 0; i < m_count; ++i) {
            if (m_times[i] > milliseconds)
                ++count;
        }
        return count;
    }

private:
    i32 m_times[MAX_TIMES];
    i32 m_size;
    i32 m_count;
    i32 m_next;
};

// With setting 2 the game draws at 60 frames a second only while it is
// fast enough.
//
//        a frame of the old walk leaves more than 33 of its 50 ms:
//        the first one drawn, or later 30 of the last 40
//      +------------------------------------------------------+
//      |                                                      v
//     off                                                     on
//      ^                                                      |
//      +------------------------------------------------------+
//        of the last 30 frames, 10 come more than 3 ms late or
//        3 more than 16 ms
class TSmoothMovement {
public:
    // How many of the latest frames each measurement looks at.
    enum { SPARE_FRAMES = 40, LATE_FRAMES = 30 };

    TSmoothMovement()
        : m_on(false), m_firstFrame(true), m_measuring(false), m_spare(SPARE_FRAMES),
          m_late(LATE_FRAMES)
    {
    }

    bool IsOn() const
    {
        return gHDOptions.higherFps == HIGHER_FPS_ON
            || (gHDOptions.higherFps == HIGHER_FPS_WHEN_FAST && m_on);
    }
    // A frame of the old walk, shown until deadline, has been drawn.
    void OldFrameDrawn(u32 deadline);
    // So has one of the 60 frames a second.
    void SmoothFrameDrawn(u32 deadline);

private:
    void Switch(bool on)
    {
        m_on = on;
        m_measuring = false;
    }

    bool m_on;
    bool m_firstFrame;
    // Times are kept from the first remarkable one until a full set holds
    // none.
    bool m_measuring;
    TLatestTimes m_spare;
    TLatestTimes m_late;
};

void TSmoothMovement::OldFrameDrawn(u32 deadline)
{
    const i32 enoughSpare = 33;
    const i32 enoughFrames = 30;
    if (gHDOptions.higherFps != HIGHER_FPS_WHEN_FAST || m_on)
        return;
    const i32 spare = GameTime::Elapsed(deadline, GameTime::Get());
    if (!m_measuring) {
        if (spare <= 0)
            return;
        const bool first = m_firstFrame;
        m_firstFrame = false;
        if (spare <= enoughSpare)
            return;
        if (first) {
            Switch(true);
            return;
        }
        m_measuring = true;
        m_spare.Clear();
    }
    m_spare.Add(spare > 0 ? spare : 0);
    const i32 fastFrames = m_spare.CountOver(enoughSpare);
    if (fastFrames >= enoughFrames)
        Switch(true);
    else if (m_spare.IsFull() && fastFrames == 0)
        m_measuring = false;
}

void TSmoothMovement::SmoothFrameDrawn(u32 deadline)
{
    const i32 slightlyLate = 3;
    const i32 tooManySlightlyLate = 10;
    const i32 frameLate = 16;
    const i32 tooManyFrameLate = 3;
    if (gHDOptions.higherFps != HIGHER_FPS_WHEN_FAST || !m_on)
        return;
    const i32 late = GameTime::Elapsed(GameTime::Get(), deadline);
    if (!m_measuring) {
        if (late <= 0)
            return;
        m_measuring = true;
        m_late.Clear();
    }
    m_late.Add(late > 0 ? late : 0);
    const i32 lateFrames = m_late.CountOver(slightlyLate);
    if (m_late.CountOver(frameLate) >= tooManyFrameLate || lateFrames >= tooManySlightlyLate)
        Switch(false);
    else if (m_late.IsFull() && lateFrames == 0)
        m_measuring = false;
}

TSmoothMovement g_smoothMovement;
}

bool SmoothMovementIsOn()
{
    return g_smoothMovement.IsOn();
}

void advManager::StartCursor(EMapDirection direction)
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

void advManager::DrawCursor(i32 CellX, i32 CellY)
{
    if (!bShowIt || bSpecialHideCursor)
        return;

    i32 refX = (CellX + gScreen.heroColumn - 1) * ADV_TILE_SIZE;
    i32 refY = (CellY + gScreen.heroRow - 1) * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;
    if (!bHeroMoving) {
        // A dragged map keeps its part-cell offset (HD).
        refX += scrollX;
        refY += scrollY;
    }

    hero* curr = gpGame->GetCurrHero();
    if (!curr)
        return;
    boat* currBoat = curr->get_boat();
    if (currBoat) {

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
        Era::mapHero(*curr, cursorIcons[curr->hero_class])->DrawHero(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    }
}

void advManager::DrawCursorShadow(i32 CellX, i32 CellY)
{
    if (!bShowIt || bSpecialHideCursor)
        return;

    i32 refX = (CellX + gScreen.heroColumn - 1) * ADV_TILE_SIZE;
    i32 refY = (CellY + gScreen.heroRow - 1) * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;
    if (!bHeroMoving) {
        refX += scrollX;
        refY += scrollY;
    }

    hero* curr = gpGame->GetCurrHero();
    if (!curr)
        return;
    boat* currBoat = curr->get_boat();
    if (currBoat) {
        boatIcons[currBoat->type]->DrawHeroShadow(
            cursorSequence, cursorFrameCount,
            CellX * ADV_TILE_SIZE, CellY * ADV_TILE_SIZE,
            ADV_TILE_SIZE, ADV_TILE_SIZE,
            gpWindowManager->screenBitmap,
            refX, refY, curr->GetHflip());
    } else {
        Era::mapHero(*curr, cursorIcons[curr->hero_class])->DrawHeroShadow(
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

    i32 refX = (gScreen.heroColumn - 1) * ADV_TILE_SIZE;
    i32 refY = (gScreen.heroRow - 1) * ADV_TILE_SIZE + ADVENTURE_SCREEN_Y;
    i32 clipx = 0;
    i32 clipy = 0;
    i32 rightClip = 0;
    i32 bottomClip = 0;

    if (map_origin.x + gScreen.heroColumn - 1 < 0) {
        i32 shiftX = abs((map_origin.x + gScreen.heroColumn - 1) * ADV_TILE_SIZE)
                   + scrollX;
        clipx += shiftX;
        refX += shiftX;
    }
    // Retail bug: the right and bottom edges leave out the scroll offset, so
    // a see-through hero that moves there is cut off in the wrong place.
    if (map_origin.x + gScreen.heroColumn + 2 >= MAP_WIDTH)
        rightClip += abs((MAP_WIDTH - (map_origin.x + gScreen.heroColumn + 2))
                         * ADV_TILE_SIZE);

    if (map_origin.y + gScreen.heroRow - 1 < 0) {
        i32 shiftY = abs((map_origin.y + gScreen.heroRow - 1) * ADV_TILE_SIZE)
                   + scrollY;
        clipy += shiftY;
        refY += shiftY;
    }
    if (map_origin.y + gScreen.heroRow + 1 >= MAP_HEIGHT)
        bottomClip += abs((MAP_HEIGHT - (map_origin.y + gScreen.heroRow + 1))
                          * ADV_TILE_SIZE);

    hero* curr = gpGame->GetCurrHero();
    if (!bHeroMoving) {
        refX += scrollX;
        refY += scrollY;
    }

    boat* currBoat = curr->get_boat();
    if (currBoat) {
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
        Era::mapHero(*curr, cursorIcons[curr->hero_class])->DrawHeroAlpha(
            cursorSequence, cursorFrameCount, clipx, clipy,
            HERO_BOAT_WIDTH - clipx - rightClip,
            HERO_BOAT_HEIGHT - clipy - bottomClip,
            gpWindowManager->screenBitmap, refX, refY,
            curr->GetHflip());
    }

    if (bHeroMoving) {
        const i32 nextFrame = (cursorFrameCount + 1) % CURSOR_WALK_FRAMES;
        if (!nextFrame && newWalkSample) {
            gpSoundManager->StopSample(hWalkSample);
            hWalkSample =
                gpSoundManager->MemorySample(newWalkSample);
            newWalkSample = NULL;
        }
        if (!g_smoothStep || g_smoothStepDraws++ % SMOOTH_FRAMES_PER_WALK_FRAME == 0)
            cursorFrameCount = nextFrame;
    } else {
        cursorFrameCount = 0;
    }
}

void advManager::TurnTo(EMapDirection newDirection)
{
    cursorDirection = newDirection;
    StopCursor(false);
}

i32 advManager::GetMoveShowIt(hero* currHero, EMapDirection direction)
{
    if (Era::hiddenByCover(currHero,giCurWatchPlayer))
        return 0;
    i32 xInc = normalDirTable[direction].m_x;
    i32 yInc = normalDirTable[direction].m_y;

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
        bool bIsRemoteMove, i32 iOrigX, i32 iOrigY, bool standEnd,
        i32* bFoughtBattle)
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

NewmapCell* advManager::handle_stop_on_trigger(hero* curr, NewmapCell* destCell, bool bIsRemoteMove, bool standEnd, i32* bFoughtBattle, i32 curMoveCost, i32 nextMoveMinCost)
{
    StopCursor(true);

    if (bShowIt) {
        map_origin.x = curr->mapX - gScreen.heroColumn;
        map_origin.y = curr->mapY - gScreen.heroRow;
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

// The hero starts a cell away from the view's middle and glides there.
//
//   gallop, east:   32 -> 27 -> 21 -> 16 -> 11 -> 5 -> 0   17 ms apart
void advManager::GlideHero(i32 speedIndex, i32 xInc, i32 yInc)
{
    const i32 frames = g_smoothStepFrames[speedIndex];
    const u32 startTime = GameTime::Get();
    TNoIdleWait awake;
    g_smoothStep = true;
    for (i32 frame = 1; frame <= frames; ++frame) {
        const u32 deadline = startTime + SmoothFrameTime(frame);
        const i32 offset =
            (2 * ADV_TILE_SIZE * (frames - frame) + frames) / (2 * frames);
        scrollX = xInc * offset;
        scrollY = yInc * offset;
        CompleteDraw(false);
        gpWindowManager->UpdateScreen(
            ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
            gScreen.MapUpdateWidth(), gScreen.MapViewHeight());
        if (frame < frames)
            g_smoothMovement.SmoothFrameDrawn(deadline);
        GameTime::DelayTil(deadline);
    }
    g_smoothStep = false;
}

// The hero moves to the destination first. The view then scrolls one
// tile into place. At ten pixels per frame the middle step absorbs the
// two extra pixels.
//
//   remaining offset   32 --10--> 22 --12--> 10 --10--> 0
void advManager::animate_move(hero* curr, EMapDirection direction, i32 xInc, i32 yInc)
{
    scrollX = scrollY = 0;
    StartCursor(direction);
    bHeroMoving = true;

    curr->mapX += xInc;
    curr->mapY += yInc;

    if (bShowIt) {
        i32 speedIndex;
        speedIndex = gConfig.walkSpeed[gpCurPlayer->IsLocalHuman()];

        map_origin.x = curr->mapX - gScreen.heroColumn;
        map_origin.y = curr->mapY - gScreen.heroRow;
        map_origin.z = curr->mapZ;
        gbForceCompleteDraw = 1;

        if (speedIndex == TSystemOptionsWindow::HERO_SPEED_JUMP) {
            CompleteDraw(false);
            gpWindowManager->UpdateScreen(
                ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                gScreen.MapUpdateWidth(), gScreen.MapViewHeight());
        } else if (SmoothMovementIsOn()) {
            GlideHero(speedIndex, xInc, yInc);
        } else {
            i32 walk_speed;
            i32 iScrollDelayValue;
            i32 iterations;
            static const i32 startVals[3] = { -ADV_TILE_SIZE, 0, ADV_TILE_SIZE };

            walk_speed = giPixelsPerStep[speedIndex];
            iScrollDelayValue = giStepDelay[speedIndex];
            iterations = ADV_TILE_SIZE / walk_speed;

            scrollX = startVals[xInc + 1];
            scrollY = startVals[yInc + 1];

            for (i32 i = 0; i < iterations; ++i) {
                u32 next_frame_time;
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
                    gScreen.MapUpdateWidth(), gScreen.MapViewHeight());
                g_smoothMovement.OldFrameDrawn(next_frame_time);
                GameTime::DelayTil(next_frame_time);
            }
        }
    }

    bHeroMoving = false;
}

// A hero flying over a pickup neither visits it nor earns plunder.
static bool visits_object(hero* curr, const NewmapCell* cell, const type_point& target)
{
    return (!curr->IsFlying(false) || curr->get_target() == target)
        && (!akAdvObjectTypeTraits[cell->type].m_stopOnTrigger
            || !curr->IsFlying(true)
            || cell->type == BOAT);
}

// A step can stop at an object before entering its cell. Boarding and
// disembarking record separate hide and show operations for the boat and
// hero. A remote step replays the move without sending another message.
NewmapCell* advManager::MoveHero(EMapDirection direction, bool standEnd,
                                 type_point& trigger_point, i32* bNoMove,
                                 bool bComputerMove, i32* bFoughtBattle, bool bIsRemoteMove)
{
    i32 curMoveCost;
    i32 nextMoveMinCost;
    bool hasEvent = false;
    bool became_boat = false;
    NewmapCell* returnCell;
    hero* curr;
    i32 iOrigX;
    i32 iOrigY;
    i32 xInc;
    i32 yInc;

    TBattleSaver::StepStarts(gpGame->GetCurrHero(), direction);
    if (gpCurPlayer->IsLocalHuman())
        SetNoDialogMenus(0);

    gbHitEvent = 0;
    *bFoughtBattle = 0;
    *bNoMove = 0;
    returnCell = NULL;

    curr = gpGame->GetCurrHero();
    if (!curr)
        return returnCell;
    if (!bIsRemoteMove && !bComputerMove)
        Era::beforeStep(*curr);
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

    NewmapCell* destCell = GetCell(trigger_point);
    boat* oldBoat;

    curMoveCost = GetTerrainCost(curr, curr->get_location(), direction,
                                 curr->currMobility);
    if (curr->flags & hero::HERO_FLAG_IN_BOAT) {
        nextMoveMinCost = MinimumTerrainCost(
            destCell, curr->currMobility - curMoveCost, curr->get_secondary_skill(eSecSkillPathfinding),
            eMasteryInvalid, eMasteryInvalid,
            curr->heroArmy.get_creature_total(eCreatureNomad) > 0, curr);
    } else {
        // Retail bug: only the spells count here, not Angel Wings or Boots of
        // Levitation. The cost comes out too high on cursed ground with slow
        // terrain. It also does over an obstacle or water, if a weaker spell
        // of the same kind is active. The hero then loses the points left
        // and can hang there.
        nextMoveMinCost = MinimumTerrainCost(
            destCell, curr->currMobility - curMoveCost, curr->get_secondary_skill(eSecSkillPathfinding),
            curr->flightLevel, curr->waterWalkLevel,
            curr->heroArmy.get_creature_total(eCreatureNomad) > 0, curr);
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
    curr->facing = static_cast<u8>(direction);

    if ((curr->flags & hero::HERO_FLAG_IN_BOAT)
        && destCell->type == ANCHOR_POINT) {
        oldBoat = gpGame->GetHeroBoat(curr->id, true);

        if (gbRemoteOn && bIsRemoteMove) {
            curr->restore_cell();
            curr->flags &= ~hero::HERO_FLAG_IN_BOAT;
        }

        // A hero whose boat is missing lands without leaving one behind.
        // The original placed the missing boat.
        gpGame->record_hide_hero(curr, curr->playerOwner, false);
        if (oldBoat)
            gpGame->record_show_boat(oldBoat, curr->get_location());
        gpGame->record_show_hero(curr, curr->playerOwner, trigger_point, false);

        if (oldBoat) {
            oldBoat->mapX = curr->mapX;
            oldBoat->mapY = curr->mapY;
            oldBoat->mapZ = curr->mapZ;
            oldBoat->obscure_cell();
            oldBoat->facing = curr->facing;
            oldBoat->occupied = false;
        }
        cursorVisible = false;
        became_boat = true;
        StopCursor(true);
        CompleteDraw(false);
        UpdateScreen();
    }

    if (bShowRoute) {
        u16* route =
            GetRouteArrayPtr(curr->mapX + xInc, curr->mapY + yInc, curr->mapZ);
        *route = 0;
    }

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
                // 0x4806D9 tests bit 3 of the terrain. This includes rock
                // as well as water, unlike the route check at 0x4814C0.
                if (!(Era::plugins() ? (destCell->GroundSet & eTerrainWater) != 0
                      : (gpGame->GetHero(destCell->GetHeroId())->flags
                         & hero::HERO_FLAG_IN_BOAT) != 0))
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

    if (!bIsRemoteMove) {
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

    // HeroCheck (0x00754584): a dazzled hero sees nothing new, and the scripts and the darkness
    // of its dragons do not notice the step.
    const bool dazzled = Era::fated(curr, Era::Dazzled);
    if (!dazzled)
        gpGame->SetVisibility(curr->mapX + xInc, curr->mapY + yInc, curr->mapZ, curr->playerOwner,
                              Era::fated(curr, Era::ShortSighted) ? 2 : curr->GetVisibility(), bIsRemoteMove);
    // OnHeroMove: the land ahead is seen, the hero still stands on the old
    // square and has not paid for the step.
    if (!dazzled && !bIsRemoteMove) {
        const type_point ahead(curr->mapX + xInc, curr->mapY + yInc, curr->mapZ);
        const bool gone = !Era::stepping(*curr, ahead);
        if (gone) {
            if (bFoughtBattle)
                *bFoughtBattle = true;
            return NULL;
        }
        Era::noteStride(curr);
    }
    if (!dazzled)
        Era::darken(curr, curr->mapX + xInc, curr->mapY + yInc);

    if (gbRemoteOn && bIsRemoteMove) {
        u16 teamMask = gpGame->GetTeamMask(curr->playerOwner);
        i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();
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
        if (visits_object(curr, eventCell, trigger_point))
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
        default:
            // Pass the event cell on to the end of the move.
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
void advManager::CheckAdjacentMon(i32* bFoughtBattle)
{
    hero* curr = gpGame->GetCurrHero();
    type_point location(curr->mapX, curr->mapY, curr->mapZ);
    type_point monster;

    if (FindAdjacentMonster(location, monster, NO_PATH_POINT)) {
        StopCursor(true);
        curr->targetY = NO_HERO_TARGET;
        curr->targetX = NO_HERO_TARGET;
        CompleteDraw(false);
        UpdateScreen();

        // Retail bug: the hero panel is not drawn again after this fight. The
        // skills of an artifact won from the monsters are missing there until
        // the next event or selection.
        NewmapCell* monsterCell = GetCell(monster);
        MeetAdjacentMonster(monsterCell, curr, monster,
                            gpCurPlayer->IsLocalHuman()
                                && !gbGoSolo);
        *bFoughtBattle = 1;
    }
}

i32 advManager::ValidMoveWithEvent(hero* thisHero, EMapDirection direction)
{
    i32 deltaX = normalDirTable[direction].m_x;
    i32 deltaY = normalDirTable[direction].m_y;
    i32 destX = thisHero->mapX + deltaX;
    i32 destY = thisHero->mapY + deltaY;

    if (destX < 0 || destX > MAP_WIDTH - 1
            || destY < 0 || destY > MAP_HEIGHT - 1)
        return 0;

    NewmapCell* destCell = map->cell(destX, destY, thisHero->mapZ);
    if (destCell->type == HERO) {
        if (!(thisHero->flags & hero::HERO_FLAG_IN_BOAT))
            return 1;
        // In ERA a ship also reaches a hero who walks on the water.
        if (Era::plugins() && destCell->GroundSet == eTerrainWater)
            return 1;
        return (gpGame->GetHero(destCell->GetHeroId())->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    }
    return ValidMove(thisHero, direction, 1, false);
}

i32 advManager::ValidMove(const hero* currHero, EMapDirection direction, i32 bWithEvent,
                          bool normal_move_only)
{
    i32 deltaX = normalDirTable[direction].m_x;
    i32 deltaY = normalDirTable[direction].m_y;
    i32 srcX = currHero->mapX;
    i32 srcY = currHero->mapY;
    i32 destX = srcX + deltaX;
    i32 destY = srcY + deltaY;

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
    i32 stepsNorth = (1 << direction) & MAP_STEPS_NORTH;
    i32 stepsSouth = (1 << direction) & MAP_STEPS_SOUTH;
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
        hero* occupant = gpGame->GetHero(destCell->GetHeroId());
        if (occupant->playerOwner != currHero->playerOwner)
            return 0;
    }

    return 1;
}

void advManager::OnMoveHero(CMapChange* pMapChange)
{
    CMCMoveHero* change = static_cast<CMCMoveHero*>(pMapChange);
    const THeroID heroId = THeroID(change->m_heroId);
    hero* currentHero = gpGame->GetHero(heroId);
    NewmapCell* eventCell;
    if (currentHero->get_location() != change->m_point)
        return;

    gpAdvManager->SetHeroContext(heroId);
    type_point trigger_point;
    i32 dummy1;
    i32 dummy2;
    eventCell = MoveHero(
        EMapDirection(change->m_dir), change->m_standEnd != 0, trigger_point, &dummy1,
        true, &dummy2, true);
    if (eventCell && (eventCell->type == ANCHOR_POINT || eventCell->type == BOAT))
        DoAIEvent(eventCell, currentHero, trigger_point);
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

// The town in whose gate the hero stands, or NULL.
static town* TownAtHero(const hero* who)
{
    const i32 townId = gpGame->GetTownId(who->mapX, who->mapY, who->mapZ);
    return townId >= 0 ? gpGame->GetTown(townId) : NULL;
}

// In the HD edition the other machines add a placed hero to its player's
// hero list and select it, as the sending machine did. The game only puts
// the hero on the map, so their copy of that player's list stays stale
// until the next full game transfer.
void advManager::OnRecruitHero(CMapChange* pMapChange)
{
    CMCRecruitHero* change = static_cast<CMCRecruitHero*>(pMapChange);
    if (gHDOptions.active
        && change->m_playerPos >= 0 && change->m_playerPos < kNumPlayers
        && change->m_heroId >= 0 && change->m_heroId < kNumHeroes) {
        playerData* owner = &gpGame->player[change->m_playerPos];
        if (owner->FindHero(change->m_heroId) < 0) {
            for (i32 slot = 0; slot < playerData::HERO_SLOT_COUNT; slot++) {
                if (owner->heroes[slot] == eHeroNone) {
                    owner->heroes[slot] = change->m_heroId;
                    owner->numHeroes++;
                    break;
                }
            }
        }
        owner->currHero = change->m_heroId;
    }
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    currentHero->mapX = change->m_point.x;
    currentHero->mapY = change->m_point.y;
    currentHero->mapZ = change->m_point.z;
    currentHero->flags = 0;
    currentHero->facing = MAP_DIRECTION_EAST;
    currentHero->playerOwner = static_cast<i8>(change->m_playerPos);
    if (gHDOptions.active) {
        // The hero came out of this town's garrison.
        town* here = TownAtHero(currentHero);
        if (here && here->garrisonHero == currentHero->id)
            here->garrisonHero = eHeroNone;
    }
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

// In the HD edition a hero hidden in a garrison leaves its owner's hero
// list on the other machines too, the owner has no hero selected and the
// town knows its garrison hero. The game only takes the hero off the map.
void advManager::OnHideHero(CMapChange* pMapChange)
{
    CMCHideHero* change = static_cast<CMCHideHero*>(pMapChange);
    hero* currentHero = gpGame->GetHero(change->m_heroId);
    if (!currentHero)
        return;
    if (gHDOptions.active && currentHero->playerOwner >= 0
        && currentHero->playerOwner < kNumPlayers) {
        playerData* owner = &gpGame->player[currentHero->playerOwner];
        i32 found = owner->FindHero(currentHero->id);
        if (found >= 0) {
            for (i32 i = found; i < playerData::HERO_SLOT_COUNT - 1; i++)
                owner->heroes[i] = owner->heroes[i + 1];
            owner->heroes[playerData::HERO_SLOT_COUNT - 1] = eHeroNone;
            owner->numHeroes--;
        }
        owner->currHero = eHeroNone;
    }
    if (gHDOptions.active) {
        town* here = TownAtHero(currentHero);
        if (here)
            here->garrisonHero = currentHero->id;
    }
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
    default:
        // Only adventure map changes are applied here.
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
