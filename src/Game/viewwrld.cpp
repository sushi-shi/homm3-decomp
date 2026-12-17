// 26 Dreamcast functions in link order; 20 compiler-generated $-thunks
// omitted. Complete adds the two retail-only level-button callbacks below.
#include "va.h"
#include "objnames.h"
#include "includes.h"

#include "viewwrld.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "bitmap16.h"
#include "border.h"
#include "button.h"
#include "csprite.h"
#include "game.h"
#include "global.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "recruit.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Dreamcast publishes this source-private renderer state by name. Retail
// independently fixes each address through the repeated view-world draw
// family: the scale and sampling table feed every scaled blit, the two center
// offsets form each destination origin, and the buffer/sprite pair are owned
// by ViewWorld's setup/teardown path.
// THE VIEW-WORLD CHECKBOX STATE, hoisted here because VWDrawSymbols gates
// each of its five arms on one of them. advManager::ViewWorld's Dreamcast
// body keeps view_mines / view_heroes / view_towns as locals (S_REGREL32
// rows at dc 0x195b48); Complete's level callbacks below read them from
// viewwrld.obj's own .bss, with the external linkage proven below. The
// Dreamcast ALSO publishes all five as globals - iVWMines, iVWResources,
// iVWArtifacts, iVWTowns, iVWHeroes, every one of them `bool` - and their
// RELATIVE order survives the port intact: iVWResources sits immediately
// after iVWTerrains in both images (dc 0x38010/0x38014 against retail
// 0x6aab78/0x6aab79) and mines < artifacts < towns < heroes ascends the
// same way in both. That correspondence is what fixes the two addresses
// this file had no reader for until now.
// ViewWorld selects the floating
// tile scale. viewwrld.obj's .data opens with it, beside giViewWorldScale.
DATA(0x0068c6b8) float giViewWorldScaleFloat = 11.84f;
DATA(0x0068c6bc) int giViewWorldScale = 11;
DATA(0x006aab68)
bool iVWMines;
// Dead in retail (never used; confirmed in Complete): retail keeps the cell,
// and no code reads or writes it.
// Dreamcast's viewwrld.obj public; no retail code reads it, and retail
// keeps an unreferenced cell where its name falls in the .bss walk.
DATA(0x006aab70) int iVWPlayerColor;
DATA(0x006aab78) bool iVWTerrains;
DATA(0x006aab79)
bool iVWResources;
// The half-extents init derives from the two viewable dimensions and the
// three view-world readers below consume. Only viewwrld.obj references
// either address (four dir32 sites each: init writes both, and
// update_view_world / update_radar / WindowHandler read them), which is
// the Complete storage used by these readers. Dreamcast init likewise halves
// the two visible tile counts into iVWCenterOffsetH and iVWCenterOffsetW.
DATA(0x006aab7c)
static int iVWCenterOffsetH;
DATA(0x006aab80)
static int iVWCenterOffsetW;
DATA(0x006aab84) int scaleLine[32];
DATA(0x006aac08)
bool iVWArtifacts;
// Dead in retail (never used; confirmed in Complete): retail keeps the cell,
// and no code reads or writes it.
// Unreferenced by retail and Dreamcast code; the
// Dreamcast public sits between iVWArtifacts and iVWTowns at the same offsets
// as these two retail flags.
DATA(0x006aac10) TSkillMastery eVWLevel;
DATA(0x006aac14)
bool iVWTowns;
// Complete centers the scaled map in a 608 x 544 viewport. The DC
// iVWCenterOffsetW/H stores at 0x195e24/0x195e2c halve the visible tile
// extents; those cells are separate from these pixel margins. Names fit
// retail's .bss order; no native spelling.
DATA(0x006aac18) int g_viewWorldMapPosX;
DATA(0x006aac1c) int g_viewWorldMapPosY;
DATA(0x006aac20) CSprite* csVWIcons;
DATA(0x006aac28) Bitmap16Bit* memoryBuffer;
DATA(0x006aac30)
bool iVWHeroes;
// ViewWorld owns its set/reset lifetime. An "adventure repaint suppressed"
// latch: DemobilizeCurrHero's draw gate, ViewPuzzle's closing redraw and
// UpdateRadar (its in-popup early return and its radar-icon frame select)
// read it. viewwrld.obj's in Dreamcast (.data, a zero) and in retail, behind
// the walk-ordered .bss.
DATA(0x006aac3c) int gbInViewWorld = 0;

// The magic-number float-to-int conversion: the Dreamcast row is `static`,
// and TViewWorldWindow::init's scale-table loop is its only call site,
// where it is inlined. Dreamcast names the local `const unsigned long
// magic`; its 0x59c00000 bits are read as a float and added to the double
// argument in place (SoD 3.1 /Od 0x724750).
DC_ADDRESS(0x192ee8, 0x62)
DC_LOC(100, 5)
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d = *reinterpret_cast<const float*>(&magic) + d;
    return *reinterpret_cast<long*>(&d);
}

// E:\gamedcs\viewwrld.cpp:110
// The view-world symbol blit, shared by all five VWDrawSymbols arms.
// Retail owns a body at 0x5f73b0 that the Dreamcast roster order maps onto
// exactly: VWDrawSprite, the two hero-part rows, the two boat-part rows and
// VWDrawSymbols occupy six consecutive carve rows between two functions this
// file already claims, and the SH4:x86 size ratios (320:333, 844:1015 twice,
// 424:481 twice) hold across the whole run.

// The centering offset goes through __ftol from the 32/2 float constants
// and the tile scale; the clips trim the source rectangle only, and the
// destination passed to CSprite::Draw is the unclipped origin, recomputed
// at the call (SoD 3.1 /Od 0x71e100, which also writes each left/top clip
// as a negated edge plus the margin and returns early on an empty tile).
// The reviewed Mac body computes adjusted x before y, retains both
// separately, and updates frame before the draw.
VA(0x005f73b0, 0x14D)
DC_ADDRESS(0x192f4c, 0x140)
MAC_ADDRESS(0x202fa4, 0x1ac)  // exhaustive dc-order-map inside the VWDrawAdvObj bracket
OD_ADDRESS(0x71e100, 0x199)
DC_LOC(110, 52)
void VWDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, int frame, int x, int y, int z)
{
    int offset = (32.0f - giViewWorldScaleFloat) / 2.0f;
    int baseX = x - offset;
    int baseY = y - offset;

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex += -baseX + 8;
        tilew -= -baseX + 8;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    int owner = -1;
    if (thisCell->type == HERO)
        owner = gpGame->GetHero(thisCell->extraInfo)->playerOwner;
    else if (hasFlag(thisCell->type))
        owner = GetFlaggedObjectOwner(thisCell);

    if (owner >= 0)
        frame += owner * 19;
    else
        frame += 8 * 19;

    srcIcon->Draw(0, frame, tilex, tiley, tilew, tileh,
                  gpWindowManager->screenBitmap, x - offset, y - offset, false,
                  true);
}

// SoD 3.1 /Od 0x7201c0 keeps every edge sum in one scratch int declared
// ahead of the pointers and adds the row offset to the GetMap call in one
// expression.
//
// Evidence: the /Od frame puts the two loop counters after screenY, and
// Dreamcast leaves one unrecorded line there (189) before the first test,
// so they are declared together ahead of the loops rather than in each
// for. That body costs 369 IL tuples (375 with for-scoped counters), which
// leaves VWDrawRiver and VWDrawRoad the budget to expand
// VWScaleToScreenBuffer's last GetMap as the game does (97.92 and 97.99
// with the counters in the for statements).
DC_ADDRESS(0x1968d0, 0x148)
DC_LOC(166, 57)
inline void VWClipScaleToScreenBuffer(int destX, int destY)
{
    int pos;
    unsigned short* screenBuffer;
    unsigned short* screenBufferLineStart;
    unsigned short* sourceBuffer;
    unsigned short* sourceBufferLineStart;
    unsigned short* sourcePixel;

    pos = destX + giViewWorldScale;
    if (pos < ADVENTURE_VIEW_LEFT || destX >= ADVENTURE_VIEW_RIGHT)
        return;
    pos = destY + giViewWorldScale;
    if (pos < ADVENTURE_VIEW_TOP || destY >= ADVENTURE_VIEW_BOTTOM)
        return;

    int Mwidth = memoryBuffer->GetWidth();
    int Swidth = gpWindowManager->screenBitmap->GetWidth();

    int screenX = destX;
    int screenY = destY;
    int y, x;
    if (screenX < ADVENTURE_VIEW_LEFT)
        screenX = ADVENTURE_VIEW_LEFT;
    else if (screenX > ADVENTURE_VIEW_RIGHT)
        screenX = ADVENTURE_VIEW_RIGHT;
    if (screenY < ADVENTURE_VIEW_TOP)
        screenY = ADVENTURE_VIEW_TOP;
    else if (screenY > ADVENTURE_VIEW_BOTTOM)
        screenY = ADVENTURE_VIEW_BOTTOM;

    screenBufferLineStart =
        gpWindowManager->screenBitmap->GetMap(screenX, screenY);
    sourceBufferLineStart = memoryBuffer->GetMap(0, 0);

    for (y = 0; y < giViewWorldScale; ++y) {
        pos = destY + y;
        if (pos < ADVENTURE_VIEW_TOP || pos >= ADVENTURE_VIEW_BOTTOM)
            continue;

        sourceBuffer = sourceBufferLineStart;
        screenBuffer = screenBufferLineStart;
        for (x = 0; x < giViewWorldScale; ++x) {
            pos = destX + x;
            if (pos >= ADVENTURE_VIEW_LEFT && pos < ADVENTURE_VIEW_RIGHT) {
                sourcePixel = sourceBuffer + scaleLine[x];
                if (*sourcePixel)
                    *screenBuffer = *sourcePixel;
                ++screenBuffer;
            }
        }
        sourceBufferLineStart =
            memoryBuffer->GetMap(0, 0) + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

// This is the caller-facing half of the same source boundary; inlined into
// VWDrawAdvObj, including the nested clipped helper above.
//
// Evidence: SoD 3.1 /Od 0x720010 frames the loop counters after Swidth,
// where Dreamcast leaves one unrecorded line (243) before the first
// GetMap; they are declared there, as in the clipped twin. Swapping the
// row-offset product's factors is byte-flat in every expansion.
DC_ADDRESS(0x196a18, 0x100)
DC_LOC(226, 34)
inline void VWScaleToScreenBuffer(int destX, int destY)
{
    unsigned short* screenBuffer;
    unsigned short* screenBufferLineStart;
    unsigned short* sourceBuffer;
    unsigned short* sourceBufferLineStart;
    unsigned short* sourcePixel;

    if (destX < ADVENTURE_VIEW_LEFT
        || destX + giViewWorldScale >= ADVENTURE_VIEW_RIGHT
        || destY < ADVENTURE_VIEW_TOP
        || destY + giViewWorldScale >= ADVENTURE_VIEW_BOTTOM) {
        VWClipScaleToScreenBuffer(destX, destY);
        return;
    }

    int Mwidth = memoryBuffer->GetWidth();
    int Swidth = gpWindowManager->screenBitmap->GetWidth();
    int y, x;
    screenBufferLineStart = gpWindowManager->screenBitmap->GetMap(destX, destY);
    sourceBufferLineStart = memoryBuffer->GetMap(0, 0);

    for (y = 0; y < giViewWorldScale; ++y) {
        sourceBuffer = sourceBufferLineStart;
        screenBuffer = screenBufferLineStart;
        for (x = 0; x < giViewWorldScale; ++x) {
            sourcePixel = sourceBuffer + scaleLine[x];
            if (*sourcePixel)
                *screenBuffer = *sourcePixel;
            ++screenBuffer;
        }
        sourceBufferLineStart =
            memoryBuffer->GetMap(0, 0) + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

// DC 0x19310a/0x193120 (and the shadow twin) compute the cell offsets as
// (3 - column - 1) * 32 and (2 - row - 1) * 32.
VA(0x005f7500, 0x3F7)
DC_ADDRESS(0x19308c, 0x34c)
MAC_ADDRESS(0x203150, 0x530)
OD_ADDRESS(0x71e300, 0x36e)
DC_LOC(265, 77)
void advManager::VWDrawHeroPart(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                memoryBuffer, 0, 0,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    } else {
        flagIcons[currHero->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    }
}

VA(0x005f7900, 0x3F7)
DC_ADDRESS(0x1933d8, 0x34c)
MAC_ADDRESS(0x203680, 0x530)
OD_ADDRESS(0x71e750, 0x36e)
DC_LOC(346, 77)
void advManager::VWDrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHeroShadow(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                memoryBuffer, 0, 0,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    } else {
        flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    }
}

VA(0x005f7d00, 0x1E1)
DC_ADDRESS(0x193724, 0x1a8)
MAC_ADDRESS(0x203bb0, 0x298)
OD_ADDRESS(0x71eba0, 0x18a)
DC_LOC(427, 33)
void advManager::VWDrawBoatPart(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - boatCellY - 1) * 32,
            tiley + (2 - boatCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (3 - boatCellY - 1) * 32,
        tiley + (2 - boatCellX - 1) * 32, tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

VA(0x005f7ef0, 0x1E1)
DC_ADDRESS(0x1938cc, 0x1a8)
MAC_ADDRESS(0x203e48, 0x298)
OD_ADDRESS(0x71ed90, 0x18a)
DC_LOC(464, 34)
void advManager::VWDrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - boatCellY - 1) * 32,
            tiley + (2 - boatCellX - 1) * 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (3 - boatCellY - 1) * 32,
        tiley + (2 - boatCellX - 1) * 32, tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

VA(0x005f80e0, 0x1F6)
DC_ADDRESS(0x193a74, 0x200)
MAC_ADDRESS(0x2040e0, 0x27c)
OD_ADDRESS(0x71ef80, 0x2c3)
DC_LOC(510, 60)
void advManager::VWDrawSymbols(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    if (thisCell->is_trigger) {
        bool explored =
            (GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit) != 0;

        int baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
        int baseY = destY * giViewWorldScale + g_viewWorldMapPosY;

        switch (thisCell->type) {
        case ARTIFACT:
        case RANDOM_ARTIFACT:
        case RANDOM_ARTIFACT_1:
        case RANDOM_ARTIFACT_2:
        case RANDOM_ARTIFACT_3:
        case RANDOM_ARTIFACT_4:
            if (iVWArtifacts || explored)
                VWDrawSprite(csVWIcons, thisCell, 2, baseX, baseY + 8, z);
            break;
        case HERO:
        case RANDOM_HERO:
            if (iVWHeroes || explored)
                VWDrawSprite(csVWIcons, thisCell, 1, baseX, baseY + 8, z);
            break;
        case MINE:
            if (iVWMines || explored)
                VWDrawSprite(csVWIcons, thisCell, thisCell->objectIndex + 5,
                             baseX, baseY + 8, z);
            break;
        case RANDOM_RESOURCE:
        case RESOURCE:
            if (iVWResources || explored)
                VWDrawSprite(csVWIcons, thisCell, thisCell->objectIndex + 12,
                             baseX, baseY + 8, z);
            break;
        case RANDOM_TOWN:
        case TOWN:
            if (iVWTowns || explored)
                VWDrawSprite(csVWIcons, thisCell, 0, baseX, baseY + 8, z);
            break;
        }
    }
}

// Dreamcast supplies the original helper boundaries, locals, scope nesting
// and statement order. Complete's retail body independently corroborates the
// same six-layer object walk, separate hero/boat part scopes, flagged-object
// path, cursor cases, and final scaled-buffer helper expansion.
VA(0x005f82e0, 0x8F1)
DC_ADDRESS(0x193c74, 0x778)
MAC_ADDRESS(0x20435c, 0x9bc)  // link order + signature/callee/CFG corroboration
OD_ADDRESS(0x71f300, 0xa70)
DC_LOC(578, 235)
void advManager::VWDrawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    // Retail, Dreamcast and Mac all keep the raw mask (no 0/1 normalization).
    // The masked bits are a second local: Dreamcast lines 586 and 588 leave
    // 1 << pos in r13, which dies at once, and the masked value in r8, which
    // every later test reads; retail likewise keeps the bit in edi and
    // stores `and eax, edi` to a separate home. Its name is not recorded
    // (register locals are absent from CodeView); `explored` is the
    // project's. One reassigned playerBit measured 96.50%.
    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
    int drewSomething = 0;

    if (thisCell->ObjectCellList.size() > 0) {
        for (unsigned row = 0; row < 6; ++row) {
            for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell =
                    &thisCell->ObjectCellList[numObj];
                // DC 614 opens the layer test's arm and 667 closes eleven
                // scopes: the object body nests under the matching-layer
                // test (a layer `continue` scores 98.62%).
                if (objCell->Height == row) {
                    CObjectType* objType =
                        &map->ObjectTypes[
                            map->Objects[objCell->ObjectIndex].TypeID];
                    CSprite* SprPtr = map->Sprites[
                        map->Objects[objCell->ObjectIndex].TypeID];
                    // Dreamcast line 620 performs this third CObject lookup as a
                    // standalone source statement. Its value is optimized out of
                    // Complete, but the statement is part of the original shape.
                    int objectTypeIndex =
                        map->Objects[objCell->ObjectIndex].TypeID;

                    if ((explored
                         || (iVWTerrains
                             && akAdvObjectTypeTraits[objType->Type]
                                    .m_isDecoration))
                        && objType->PlacementMask[
                               CObjectType::_getBitPos(objCell->CellX,
                                                       objCell->CellY)]
                        && !objType->IsUnderlay) {
                        drewSomething = 1;
                        if (hasFlag(objType->Type)) {
                            CObject& object =
                                map->Objects[objCell->ObjectIndex];
                            int triggerX;
                            int triggerY;
                            object.FindTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                GetCell(type_point(triggerX, triggerY, z));
                            int owner = GetFlaggedObjectOwner(triggerCell);

                            SprPtr->DrawAdvObjWithFlag(
                                (map->Objects[objCell->ObjectIndex]
                                     .frameOffset
                                 + animCtr)
                                    % SprPtr->GetNumFrames(0),
                                tilex + (objType->Width - objCell->CellX - 1) * 32,
                                tiley + (objType->Height - objCell->CellY - 1) * 32,
                                tilew, tileh, memoryBuffer, 0, 0,
                                gGamePalette->Palette[64 + owner], false);
                        } else {
                            SprPtr->DrawAdvObj(
                                (map->Objects[objCell->ObjectIndex]
                                     .frameOffset
                                 + animCtr)
                                    % SprPtr->GetNumFrames(0),
                                tilex + (objType->Width - objCell->CellX - 1) * 32,
                                tiley + (objType->Height - objCell->CellY - 1) * 32,
                                tilew, tileh, memoryBuffer, 0, 0, false);
                        }
                    }
                }
            }

            if (foundHero && explored) {
                int partLow;
                int partHigh;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = 2;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = 3;
                    partHigh = 5;
                } else {
                    continue;
                }

                for (int part = partLow; part <= partHigh; ++part) {
                    if (heroParts[part].IsValid) {
                        drewSomething = 1;
                        VWDrawHeroPart(part, heroParts[part], baseX, baseY,
                                       tilex, tiley, tilew, tileh);
                    }
                }
            }

            if (foundBoat && explored) {
                int boatPartLow;
                int boatPartHigh;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    boatPartLow = 0;
                    boatPartHigh = 2;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    boatPartLow = 3;
                    boatPartHigh = 5;
                } else {
                    continue;
                }

                for (int boatPart = boatPartLow; boatPart <= boatPartHigh;
                     ++boatPart) {
                    if (boatParts[boatPart].IsValid) {
                        drewSomething = 1;
                        VWDrawBoatPart(boatPart, boatParts[boatPart], baseX, baseY,
                                       tilex, tiley, tilew, tileh);
                    }
                }
            }

            // DC 723..746 and Mac 0x204974..0x204a4c test both cursor rows
            // and each column independently, not as else-if chains.
            if (row == OBJECT_DRAW_LAYER_HERO_BACK
                && destY == CURSOR_DEST_Y0
                && this->cursorVisible && !::gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    this->DrawCursor(0, 0);
                if (destX == CURSOR_DEST_X1)
                    this->DrawCursor(1, 0);
                if (destX == CURSOR_DEST_X2)
                    this->DrawCursor(2, 0);
            }
            if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                && destY == CURSOR_DEST_Y1
                && this->cursorVisible && !::gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    this->DrawCursor(0, 1);
                if (destX == CURSOR_DEST_X1)
                    this->DrawCursor(1, 1);
                if (destX == CURSOR_DEST_X2)
                    this->DrawCursor(2, 1);
            }
        }
    } else {
        if (foundHero && explored) {
            int partLow = 0;
            int partHigh = 5;
            for (int part = partLow; part <= partHigh; ++part) {
                if (heroParts[part].IsValid) {
                    drewSomething = 1;
                    VWDrawHeroPart(part, heroParts[part],
                                   baseX, baseY, tilex, tiley, tilew, tileh);
                }
            }
        }

        if (foundBoat && explored) {
            int boatPartLow = 0;
            int boatPartHigh = 5;
            for (int boatPart = boatPartLow; boatPart <= boatPartHigh;
                 ++boatPart) {
                if (boatParts[boatPart].IsValid) {
                    drewSomething = 1;
                    VWDrawBoatPart(boatPart, boatParts[boatPart],
                                   baseX, baseY, tilex, tiley, tilew, tileh);
                }
            }
        }

        if (destY == CURSOR_DEST_Y0 && this->cursorVisible && explored) {
            if (destX == CURSOR_DEST_X0)
                this->DrawCursor(0, 0);
            if (destX == CURSOR_DEST_X1)
                this->DrawCursor(1, 0);
            if (destX == CURSOR_DEST_X2)
                this->DrawCursor(2, 0);
        }
        if (destY == CURSOR_DEST_Y1 && this->cursorVisible && explored) {
            if (destX == CURSOR_DEST_X0)
                this->DrawCursor(0, 1);
            if (destX == CURSOR_DEST_X1)
                this->DrawCursor(1, 1);
            if (destX == CURSOR_DEST_X2)
                this->DrawCursor(2, 1);
        }
    }

    if (drewSomething)
        VWScaleToScreenBuffer(baseX, baseY + 8);
}

// The scaled shadow layer. It is VWDrawAdvObj without the six-row draw-layer
// split: one flat pass over the cell's objects behind the same two filters,
// then the cursor shadows, then the hero and boat part shadows. advmgr.cpp's
// DrawAdvObjShadow supplies the cursor block verbatim with `playerBit` where
// the full-size renderer tests gbInViewWorld, and retail corroborates the
// whole shape - the two TDrawParts arrays cleared six entries at a time, the
// two ScanForHeroOrBoat calls, the drawCells/suppressDraw pair, and the
// `part <= 5` bound on both part loops.
// Like the full-size twins it keeps the tilex/tiley/tilew/tileh window (fixed
// at the scratch tile here) and names each part loop's partLow/partHigh bounds
// (advmgr.cpp DrawAdvObj; Dreamcast 899..904 and 916..921 leave six unrecorded
// lines before each loop). Those constant locals are what VC6's inline budget
// sees: they raise this body's cb from 949 to 993, enough for the third GetMap
// in the nested VWClipScaleToScreenBuffer expansion (needs 990), and with
// them srcY is no longer held across the prologue. SoD 3.1 /Od 0x720400
// gives the rest: the scaled origin declared ahead of the guard, the two
// found flags cleared before the scans, and the object filter as one
// condition (Dreamcast line 859, five branches).
// Mac 0x204f54/0x204f6c calls GetLocalPlayerGamePos before GetMapExtra, so
// the mask uses VWDrawAdvObj's two-statement form; Dreamcast keeps 1 << pos
// in playerBit's home and the masked value in r9, retail holds the bit in edi.
// Mac 0x205020 clears the scratch buffer through bzero; Windows uses
// ZeroMemory as in VWDrawShroud.
VA(0x005f8be0, 0x636)
DC_ADDRESS(0x1943ec, 0x462)
MAC_ADDRESS(0x204ea0, 0x5e4)  // exhaustive dc-order-map + VWCompleteDraw call order (5th layer)
OD_ADDRESS(0x720400, 0x5fe)
DC_LOC(822, 114)
void advManager::VWDrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    int drewSomething = 0;
    ZeroMemory(memoryBuffer->GetMap(0, 0),
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    for (int numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
        NewmapCell::TObjectCell* objCell = &thisCell->ObjectCellList[numObj];

        CObjectType* objType =
            &map->ObjectTypes[
                map->Objects[objCell->ObjectIndex].TypeID];
        CSprite* sprPtr = map->Sprites[
            map->Objects[objCell->ObjectIndex].TypeID];

        if ((explored
             || (iVWTerrains
                 && akAdvObjectTypeTraits[objType->Type].m_isDecoration))
            && objType->ShadowMask[
                   CObjectType::_getBitPos(objCell->CellX, objCell->CellY)]
            && !objType->IsUnderlay) {
            drewSomething = 1;
            sprPtr->DrawAdvObjShadow(
                (map->Objects[objCell->ObjectIndex].frameOffset
                 + animCtr)
                    % sprPtr->GetNumFrames(0),
                tilex + (objType->Width - objCell->CellX - 1) * 32,
                tiley + (objType->Height - objCell->CellY - 1) * 32,
                tilew, tileh, memoryBuffer, 0, 0, false);
        }
    }

    // DC 874..895 and Mac 0x2051d4..0x205298 test both cursor rows and each
    // column independently, not as else-if chains.
    if (destY == CURSOR_DEST_Y0 && cursorVisible && explored) {
        if (destX == CURSOR_DEST_X0)
            DrawCursorShadow(0, 0);
        if (destX == CURSOR_DEST_X1)
            DrawCursorShadow(1, 0);
        if (destX == CURSOR_DEST_X2)
            DrawCursorShadow(2, 0);
    }
    if (destY == CURSOR_DEST_Y1 && cursorVisible && explored) {
        if (destX == CURSOR_DEST_X0)
            DrawCursorShadow(0, 1);
        if (destX == CURSOR_DEST_X1)
            DrawCursorShadow(1, 1);
        if (destX == CURSOR_DEST_X2)
            DrawCursorShadow(2, 1);
    }

    if (foundHero && explored) {
        int partLow = 0;
        int partHigh = 5;
        for (int part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid) {
                drewSomething = 1;
                VWDrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
            }
        }
    }

    if (foundBoat && explored) {
        int boatPartLow = 0;
        int boatPartHigh = 5;
        for (int boatPart = boatPartLow; boatPart <= boatPartHigh;
             ++boatPart) {
            if (boatParts[boatPart].IsValid) {
                drewSomething = 1;
                VWDrawBoatPartShadow(boatPart, boatParts[boatPart],
                                     baseX, baseY, tilex, tiley, tilew, tileh);
            }
        }
    }

    if (drewSomething)
        VWScaleToScreenBuffer(baseX, baseY + 8);
}

// The scaled river layer. Dreamcast supplies the statement order, the two
// guards and the single tile blit: the four bounds, the
// GetMapExtra/iVWTerrains disjunction, the RiverSet test through the
// bitfield unit, the scaled origin pair, the clear of the scratch buffer
// and the DrawTile through riverTileset. advmgr.cpp's full-size DrawRiver is
// the unscaled twin. The native flip fields (DC 0x3e18..0x3e1b) feed
// DrawTile directly.
VA(0x005f9220, 0x38A)
DC_ADDRESS(0x194850, 0x17c)
MAC_ADDRESS(0x205484, 0x2cc)  // exhaustive dc-order-map + VWCompleteDraw call order (2nd layer)
OD_ADDRESS(0x720b80, 0x1ac)
DC_LOC(946, 31)
void advManager::VWDrawRiver(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    if (!thisCell->RiverSet)
        return;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + 8);
}

// The scaled road layer - the river layer's twin, differing only in the
// tested bitfield (RoadSet, byte-aligned at the head of its own allocation
// unit), the tileset array and the two flip bits (4 and 5 instead of 2 and
// 3). Retail's identical instruction stream either side of those four
// differences is what pairs the two.
// SoD 3.1 /Od 0x720da0 reads the scale global for each coordinate, as
// VWDrawRiver does.
VA(0x005f95b0, 0x38B)
DC_ADDRESS(0x1949cc, 0x17c)
MAC_ADDRESS(0x205750, 0x2cc)  // exhaustive dc-order-map + VWCompleteDraw call order (3rd layer)
DC_LOC(985, 33)
void advManager::VWDrawRoad(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    if (!thisCell->RoadSet)
        return;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + 8);
}

// Mac 0x205b88/0x205ba4 assigns lookup in both branches. At 0x205bc4 and
// 0x205d98 it clears the scratch bitmap with bzero. Windows uses ZeroMemory.
// SoD 3.1 /Od 0x720fc0 gives the statement order: one joined guard, the
// shroud test with its drawing arm first, the tile rectangle in locals and
// the star frame computed before the clear. The terrain and final draw
// tests nest as Dreamcast's scopes do (lines 1040/1041, 1091..1099); /Od
// emits the same code for the nested and joined forms, and Complete's
// inline budget needs the nested ones.
VA(0x005f9940, 0x44A)
DC_ADDRESS(0x194b48, 0x284)
MAC_ADDRESS(0x205a1c, 0x4dc)  // exhaustive dc-order-map + VWCompleteDraw call order (the iVWTerrains-gated layer)
OD_ADDRESS(0x720fc0, 0x300)
DC_LOC(1026, 79)
void advManager::VWDrawShroud(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || (srcY >= MAP_HEIGHT && !gbAllBlack)) {
        return;
    }

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit)) {
        if (!iVWTerrains) {
            return;
        }
    }

    int lookup = 0;
    bool drawShroud = false;
    bool hflip = false;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (gbAllBlack
        || (!(GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit)
            && !gbDrawingPuzzle)) {
        drawShroud = true;
        if (gbAllBlack) {
            lookup = 0;
        } else {
            lookup = GetCloudLookup(srcX, srcY, z);
        }
        if (!lookup) {
            int starFrame = ((srcX * 85 ^ srcY * 85) / 64) & 3;
            ZeroMemory(memoryBuffer->GetMap(0, 0),
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            starTileset->DrawShroudTile(
                starFrame, tilex, tiley, tilew, tileh, memoryBuffer,
                0, 0, false, false);
            VWScaleToScreenBuffer(baseX, baseY + 8);
            return;
        }

        if (lookup >= CLOUD_DRAW_FLIPPED_OFFSET) {
            hflip = true;
            lookup -= CLOUD_DRAW_FLIPPED_OFFSET;
        }
        if ((lookup == CLOUD_DRAW_FRAME_1 || lookup == CLOUD_DRAW_FRAME_5)
            && (srcX & 1)) {
            ++lookup;
        }
        if (lookup == CLOUD_DRAW_FRAME_3 && (srcY & 1)) {
            ++lookup;
        }
    } else {
        drawShroud = false;
    }

    if (!gbDrawingPuzzle) {
        if (drawShroud) {
            ZeroMemory(memoryBuffer->GetMap(0, 0),
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            cloudIcons->DrawShroudTile(
                lookup - 1, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
                hflip, false);
            VWScaleToScreenBuffer(baseX, baseY + 8);
        }
    }
}

VA(0x005f9d90, 0x13C)
MAC_ADDRESS(0x204d18, 0x188)
void VWClipScaleToScreenBuffer(int destX, int destY);

VA(0x005f9ed0, 0x310)
DC_ADDRESS(0x194dcc, 0x1e2)
MAC_ADDRESS(0x205ef8, 0x370)
OD_ADDRESS(0x721380, 0x2a2)
DC_LOC(1114, 51)
void advManager::VWDrawUnderlay(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    int drewSomething = 0;

    if (thisCell->ObjectCellList.size() > 0) {
        for (int numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
            NewmapCell::TObjectCell* objCell = &thisCell->ObjectCellList[numObj];

            CObjectType* objType =
                &map->ObjectTypes[
                    map->Objects[objCell->ObjectIndex].TypeID];
            CSprite* sprPtr = map->Sprites[
                map->Objects[objCell->ObjectIndex].TypeID];

            if (objType->IsUnderlay) {
                drewSomething = 1;

                sprPtr->DrawAdvObj(
                    (map->Objects[objCell->ObjectIndex].frameOffset
                     + animCtr)
                        % sprPtr->GetNumFrames(0),
                    tilex + (objType->Width - objCell->CellX - 1) * 32,
                    tiley + (objType->Height - objCell->CellY - 1) * 32,
                    tilew, tileh, memoryBuffer, 0, 0, false);
            }
        }
    }

    if (drewSomething)
        VWScaleToScreenBuffer(baseX, baseY + 8);
}

// The border arm's frame assignments and the fallback frame are braced
// bodies: Dreamcast records a coincident scope pair at each of lines 1201,
// 1205, 1209, 1216, 1220, 1224, 1231, 1238 and 1244, on alternate lines
// between their tests (1199, 1203, 1207, ...). The nine pairs are 18 IL
// tuples: the root costs 663, inside the 650..706 retail's budget needs for
// the last GetMap in the first VWScaleToScreenBuffer expansion (43 against
// 45 without them, 96.78%). The two guard returns (1176, 1186) have one
// scope each and stay unbraced.
VA(0x005fa1e0, 0x41F)
DC_ADDRESS(0x194fb0, 0x308)
MAC_ADDRESS(0x206268, 0x574)
OD_ADDRESS(0x7216d0, 0x35c)
DC_LOC(1174, 87)
void advManager::VWDrawGround(int srcX, int srcY, int z, int destX, int destY)
{
    int baseX;
    int baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    baseX = destX * giViewWorldScale + g_viewWorldMapPosX;
    baseY = destY * giViewWorldScale + g_viewWorldMapPosY;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    // Original quirk: the guard above already returned for every cell
    // outside the map, so this border arm never runs (and its last test
    // bounds srcX by MAP_HEIGHT).
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || srcY >= MAP_HEIGHT) {
        int frame = -1;
        if (srcX == -1) {
            if (srcY == -1) {
                frame = 16;
            } else if (srcY == MAP_HEIGHT) {
                frame = 19;
            } else if (srcY >= 0 && srcY < MAP_HEIGHT) {
                frame = 32 + ((srcY + 16) & 3);
            }
        } else if (srcX == MAP_WIDTH) {
            if (srcY == -1) {
                frame = 17;
            } else if (srcY == MAP_HEIGHT) {
                frame = 18;
            } else if (srcY >= 0 && srcY < MAP_HEIGHT) {
                frame = 24 + ((srcY + 16) & 3);
            }
        } else if (srcY == -1) {
            if (srcX >= 0 && srcX < MAP_WIDTH) {
                frame = 20 + ((srcX + 16) & 3);
            }
        } else if (srcY == MAP_HEIGHT) {
            if (srcX >= 0 && srcX < MAP_HEIGHT) {
                frame = 28 + ((srcX + 16) & 3);
            }
        }

        if (frame == -1) {
            frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);
        }

        memset(memoryBuffer->GetMap(0, 0), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        borderTileset->DrawTile(
            frame, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0, false,
            false);

        VWScaleToScreenBuffer(baseX, baseY + 8);
    } else {
        memset(memoryBuffer->GetMap(0, 0), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, tilex, tiley, tilew, tileh, memoryBuffer,
            0, 0,
            thisCell->GroundFlippedHorizontal,
            thisCell->GroundFlippedVertical);

        VWScaleToScreenBuffer(baseX, baseY + 8);
    }
}

// The shared source shape is Dreamcast's 41-line constructor dossier: popup
// base, explicit window bounds, vector reserve, ordered widget construction,
// AddWidget/MemError sweep, and the final MESSAGE_WIDGET broadcast. Complete
// expands the five icon rows to nineteen, the five text rows to fourteen,
// and adds the two address-taken surface/underground controls;
// sizeof(*this) is 0x78.
VA(0x005fa600, 0x1726)
DC_ADDRESS(0x1952b8, 0x80c)
MAC_ADDRESS(0x2067dc, 0x2594)  // caller stack extent + vtable 0x643c54
OD_ADDRESS(0x721b10, 0x1a68)
DC_LOC(1307, 86)
TViewWorldWindow::TViewWorldWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    x = 0;
    y = 0;
    width = WINDOW_SCREEN_WIDTH;
    height = WINDOW_SCREEN_HEIGHT;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(
        607, 195, 190, 381, 14, "VWorld.pcx", 0x800));
    Widgets.push_back(new border(630, 26, 144, 144, RADAR_ID, 1));
    Widgets.push_back(new textWidget(
        608, 194, 188, 49, (*GameText)[GENERAL_TEXT_VIEW_WORLD], "bigfont.fnt",
        font::HEADING, 15, font::CENTER_JUSTIFIED, 0, 8));

    int firstFrame = gpGame->GetLocalPlayerGamePos() * 19;
    Widgets.push_back(new iconWidget(
        612, 254, 32, 32, 21, "VWsymbol.def", firstFrame, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 274, 32, 32, 21, "VWsymbol.def", firstFrame + 1, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 294, 32, 32, 21, "VWsymbol.def", firstFrame + 2, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 314, 32, 32, 21, "VWsymbol.def", firstFrame + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 334, 32, 32, 21, "VWsymbol.def", firstFrame + 4, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 378, 32, 32, 21, "VWsymbol.def", firstFrame + 5, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 398, 32, 32, 21, "VWsymbol.def", firstFrame + 6, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 418, 32, 32, 21, "VWsymbol.def", firstFrame + 7, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 438, 32, 32, 21, "VWsymbol.def", firstFrame + 8, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 458, 32, 32, 21, "VWsymbol.def", firstFrame + 9, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 478, 32, 32, 21, "VWsymbol.def", firstFrame + 10, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        612, 498, 32, 32, 21, "VWsymbol.def", firstFrame + 11, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 378, 32, 32, 21, "VWsymbol.def", firstFrame + 12, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 398, 32, 32, 21, "VWsymbol.def", firstFrame + 13, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 418, 32, 32, 21, "VWsymbol.def", firstFrame + 14, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 438, 32, 32, 21, "VWsymbol.def", firstFrame + 15, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 458, 32, 32, 21, "VWsymbol.def", firstFrame + 16, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 478, 32, 32, 21, "VWsymbol.def", firstFrame + 17, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        761, 498, 32, 32, 21, "VWsymbol.def", firstFrame + 18, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        650, 260, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_TOWN], "Calli10R.fnt",
        font::PRIMARY, 0, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 280, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_HERO], "Calli10R.fnt",
        font::PRIMARY, 1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 300, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_ARTIFACT], "Calli10R.fnt",
        font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 320, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_TELEPORTER], "Calli10R.fnt",
        font::PRIMARY, 3, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 340, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GATE], "Calli10R.fnt",
        font::PRIMARY, 4, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        614, 368, 60, 18, (*GameText)[GENERAL_TEXT_VIEW_WORLD_MINE], "Calli10R.fnt",
        font::PRIMARY, 12, font::LEFT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        722, 368, 70, 18, (*GameText)[GENERAL_TEXT_VIEW_WORLD_RESOURCE], "Calli10R.fnt",
        font::PRIMARY, 13, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 384, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_WOOD], "Calli10R.fnt",
        font::PRIMARY, 6,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 404, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_MERCURY], "Calli10R.fnt",
        font::PRIMARY, 7,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 424, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_ORE], "Calli10R.fnt",
        font::PRIMARY, 8,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 444, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_SULFUR], "Calli10R.fnt",
        font::PRIMARY, 9,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 464, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_CRYSTAL], "Calli10R.fnt",
        font::PRIMARY, 10,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 484, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GEMS], "Calli10R.fnt",
        font::PRIMARY, 11,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 504, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GOLD], "Calli10R.fnt",
        font::PRIMARY, 5,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(
        608, 218, 60, 32, MAGNIFY_FAR_ID, "VWMag1.def", 0, 1, false, 2, 2));
    Widgets.push_back(new button(
        671, 218, 60, 32, MAGNIFY_MID_ID, "VWMag2.def", 0, 1, false, 3, 2));
    Widgets.push_back(new button(
        735, 218, 60, 32, MAGNIFY_FULL_ID, "VWMag4.def", 0, 1, false, 5, 2));

    Widgets.push_back(new bitmapBorder(
        611, 537, 68, 34, -1, "box66x32.pcx", 0x800));
    // Dreamcast 0x1952b8 proves the ordered widget append family; Complete
    // adds this puzzle row.
    Widgets.push_back(new button(
        612, 538, 66, 32, PUZZLE_ID, "VWPuz.def", 0, 1, false, KEYCODE_P, 2));

    m_undergroundButton = new type_func_button(
        686, 538, 32, 32, -1, "iam010.def",
        show_underground, 0, 1);
    m_surfaceButton = new type_func_button(
        686, 538, 32, 32, -1, "iam003.def",
        show_surface, 0, 1);
    // The level controls are Complete-only; Dreamcast 0x1952b8 proves the
    // surrounding append family uses push_back, with the two widget::hide
    // header-helper calls below.
    Widgets.push_back(m_undergroundButton);
    Widgets.push_back(m_surfaceButton);

    // DC lines 1370 and 1373 prove these are push_back calls too.
    Widgets.push_back(new bitmapBorder(
        725, 537, 68, 34, -1, "box66x32.pcx", 0x800));
    button* ok = new button(
        726, 538, 66, 32, DIALOG_RETURN_OK, "iOkay32.def", 0, 1, false,
        KEYCODE_ESCAPE, 2);
    ok->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(ok);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = MAGNIFY_MID_ID;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    BroadcastMessage(msg);

    m_undergroundButton->send_message(
        widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
        gpGame->GetLocalPlayerGamePos());
    m_surfaceButton->send_message(
        widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
        gpGame->GetLocalPlayerGamePos());

    if (origin.z == 1 || gpGame->worldMap.GetNumLevels() == 1)
        m_undergroundButton->hide();
    if (origin.z == 0)
        m_surfaceButton->hide();
}

VA_COMPGEN(0x005fbd30, 0x21, SCALAR_DELETING_DTOR, TViewWorldWindow)

VA(0x005fbd60, 0x86)
DC_ADDRESS(0x195ac4, 0x84)
MAC_ADDRESS(0x208d70, 0xe8)
OD_ADDRESS(0x723c70, 0xe3)
DC_LOC(1396, 10)
TViewWorldWindow::~TViewWorldWindow()
{
    delete memoryBuffer;
    ResourceManager::Dispose(csVWIcons);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Complete-only address-taken callback for the iAm003 surface button; the
// body clears origin.z and redraws the map.
// Both level callbacks answer a left click (WIDGET_DESELECT without the
// RIGHT modifier) only, as TViewArmyWindow's cast-spell callback does: swap which of the two level buttons is pressed, redraw
// the released one, repaint the world and the radar, and flip the
// whole screen.
VA(0x005fbdf0, 0xC6)
MAC_ADDRESS(0x208e58, 0xe4)
OD_ADDRESS(0x723d90, 0xc6)
int TViewWorldWindow::show_surface(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.window);
        window->origin.z = 0;
        window->m_surfaceButton->hide();
        window->m_undergroundButton->show();
        window->m_undergroundButton->Draw();
        window->draw_window();
        gpAdvManager->UpdateRadar(window->origin, true, true, iVWMines,
                                  iVWHeroes, iVWTowns);
        gpWindowManager->UpdateScreen();
        return 1;
    }
    return 0;
}

// Complete-only address-taken callback for the iAm010 underground button;
// the body sets origin.z and redraws the map.
VA(0x005fbec0, 0xD0)
MAC_ADDRESS(0x208f3c, 0xe4)
OD_ADDRESS(0x723e90, 0xc9)
int TViewWorldWindow::show_underground(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.window);
        window->origin.z = 1;
        window->m_surfaceButton->show();
        window->m_undergroundButton->hide();
        window->m_surfaceButton->Draw();
        window->draw_window();
        gpAdvManager->UpdateRadar(window->origin, true, true, iVWMines,
                                  iVWHeroes, iVWTowns);
        gpWindowManager->UpdateScreen();
        return 1;
    }
    return 0;
}

VA(0x005fbf90, 0x2A3)
DC_ADDRESS(0x195b48, 0x1e6)
MAC_ADDRESS(0x209020, 0x27c)
OD_ADDRESS(0x723f90, 0x2d0)
DC_LOC(1409, 84)
void advManager::ViewWorld(int iWhatToDraw, TSkillMastery level)
{
    gbInViewWorld = 1;
    iVWMines = iVWTerrains = iVWResources = iVWHeroes = iVWTowns =
        iVWArtifacts = false;

    switch (iWhatToDraw) {
    case eSpellViewEarth:
        switch (level) {
        case eMasteryAdvanced:
            iVWResources = iVWMines = true;
            break;
        case eMasteryExpert:
            iVWResources = iVWMines = iVWTerrains = true;
            break;
        default:
            iVWResources = true;
            break;
        }
        break;
    case eSpellViewAir:
        switch (level) {
        case eMasteryAdvanced:
            iVWArtifacts = iVWHeroes = true;
            break;
        case eMasteryExpert:
            iVWArtifacts = iVWHeroes = iVWTowns = true;
            break;
        default:
            iVWArtifacts = true;
            break;
        }
        break;
    }

    giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
    giViewWorldScale = giViewWorldScaleFloat;
    csVWIcons = ResourceManager::GetSprite("VWsymbol.def");
    memoryBuffer = new Bitmap16Bit(64, 64);
    gpAdvManager->DemobilizeCurrHero(false, true);
    gpWindowManager->colorCyclingOn = 0;
    giCycleType = 2;
    {
        TViewWorldWindow view_world_window;
        type_point map_center = get_map_center();

        view_world_window.init(map_center, false);
        view_world_window.draw_window();
        gpWindowManager->colorCyclingOn = 1;
        view_world_window.DoModal(false);
    }
    gbInViewWorld = 0;
    UpdateRadar(false, true, iVWMines, iVWHeroes, iVWTowns);
    gpWindowManager->colorCyclingOn = 0;
    RedrawAdvScreen(true, false);
    giCycleType = 0;
    gpWindowManager->colorCyclingOn = 1;
}

// Recentres the view-world map on new_center and repaints the radar.
// Every division by two is written `>> 1`. The scale table is the one call
// site of the file's `ftol`, and the two clamped extents are compared
// against MAP_WIDTH/MAP_HEIGHT for EQUALITY: a map that exactly fills the
// view keeps the origin at (0, 0, new_center.z) with no clamping at all.
// iSkipLevel is declared BELOW the two extent assignments.
VA(0x005fc240, 0x274)
DC_ADDRESS(0x195d30, 0x2ca)
MAC_ADDRESS(0x20929c, 0x514)  // anchor-caller ViewWorld, anchor-callee UpdateRadar
OD_ADDRESS(0x724320, 0x358)
DC_LOC(1496, 51)
void TViewWorldWindow::init(type_point new_center, bool updateFlag)
{
    viewable_width = 608 / giViewWorldScale;
    viewable_height = 544 / giViewWorldScale;
    float iSkipLevel = 32.0f / giViewWorldScaleFloat;
    for (int i = 0; i < giViewWorldScale; i++)
        scaleLine[i] = ftol(static_cast<float>(i) * iSkipLevel);

    if (viewable_width > MAP_WIDTH)
        viewable_width = MAP_WIDTH;
    if (viewable_height > MAP_HEIGHT)
        viewable_height = MAP_HEIGHT;
    iVWCenterOffsetW = viewable_width >> 1;
    iVWCenterOffsetH = viewable_height >> 1;

    origin.y = 0;
    origin.x = 0;
    origin.z = new_center.z;
    if (viewable_width != MAP_WIDTH) {
        origin.x = new_center.x - (viewable_width >> 1);
        if (origin.x < 0)
            origin.x = 0;
        if (origin.x + viewable_width >= MAP_WIDTH)
            origin.x = MAP_WIDTH - viewable_width;
    }
    if (viewable_height != MAP_HEIGHT) {
        origin.y = new_center.y - (viewable_height >> 1);
        if (origin.y < 0)
            origin.y = 0;
        if (origin.y + viewable_height >= MAP_HEIGHT)
            origin.y = MAP_HEIGHT - viewable_height;
    }

    g_viewWorldMapPosX = (608 - viewable_width * giViewWorldScale) >> 1;
    g_viewWorldMapPosY = (544 - viewable_height * giViewWorldScale) >> 1;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpAdvManager->UpdateRadar(origin, updateFlag, true, iVWMines, iVWHeroes,
                              iVWTowns);
    if (gpGame->worldMap.GetNumLevels() > 1) {
        if (origin.z == 1) {
            m_undergroundButton->hide();
            m_surfaceButton->show();
        } else {
            m_surfaceButton->hide();
            m_undergroundButton->show();
        }
    }
}

// This ordinary method's only source
// operation is the five-argument adventure repaint; the Mac build retains
// six calls across the level callbacks, ViewWorld, update_view_world,
// UpdateRadar and the puzzle path in the window handler.
DC_ADDRESS(0x195ffc, 0x42)
MAC_ADDRESS(0x2097b0, 0x58)
DC_LOC(1549, 4)
void TViewWorldWindow::draw_window()
{
    gpAdvManager->VWCompleteDraw(origin.x, origin.y, origin.z,
                                viewable_width, viewable_height);
}

VA(0x005fc4c0, 0x2E0)
DC_ADDRESS(0x196040, 0x1e8)
MAC_ADDRESS(0x209808, 0x2b8)
OD_ADDRESS(0x724800, 0x316)
DC_LOC(1558, 82)
void advManager::VWCompleteDraw(int startX, int startY, int z, int drawwidth,
                                int drawheight)
{
    int col;
    int row;

    gpWindowManager->screenBitmap->FillRect(8, 8, 592, 544, 0);
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawGround(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawRiver(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawRoad(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawUnderlay(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawAdvObjShadow(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawAdvObj(startX + col, startY + row, z, col, row);
    }
    if (!iVWTerrains) {
        for (row = -1; row <= drawheight; row++) {
            for (col = -1; col <= drawwidth; col++)
                VWDrawShroud(startX + col, startY + row, z, col, row);
        }
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            VWDrawSymbols(startX + col, startY + row, z, col, row);
    }
    DrawAdventureMapGems();
}

VA(0x005fc7a0, 0x147)
DC_ADDRESS(0x196228, 0xd4)
MAC_ADDRESS(0x209ac0, 0x178)
OD_ADDRESS(0x724be0, 0x11a)
DC_LOC(1646, 24)
void TViewWorldWindow::update_view_world(message& msg)
{
    message msg2;
    int i;

    for (i = 0; i < 3; i++) {
        msg2.id = MESSAGE_WIDGET;
        msg2.codeY = i + MAGNIFY_FAR_ID;
        msg2.codeX = widget::WIDGET_CLEAR_STATUS;
        msg2.extra = widget::WIDGET_HIGHLIGHTED;
        BroadcastMessage(msg2);
    }
    msg2.id = MESSAGE_WIDGET;
    msg2.codeY = msg.codeY;
    msg2.codeX = widget::WIDGET_SET_STATUS;
    msg2.extra = widget::WIDGET_HIGHLIGHTED;
    BroadcastMessage(msg2);

    init(type_point(origin.x + iVWCenterOffsetW,
                    origin.y + iVWCenterOffsetH, origin.z),
         true);
    draw_window();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
}

VA(0x005fc8f0, 0x213)
DC_ADDRESS(0x1962fc, 0x1e0)
MAC_ADDRESS(0x209c38, 0x2a8)
OD_ADDRESS(0x724d40, 0x27f)
DC_LOC(1675, 30)
void TViewWorldWindow::update_radar(int mrx, int mry, float fRadarDivisor)
{
    int rx = gpAdvManager->advWindow->RadarWidget->x;
    int ry = gpAdvManager->advWindow->RadarWidget->y;
    int rw = gpAdvManager->advWindow->RadarWidget->width;
    int rh = gpAdvManager->advWindow->RadarWidget->height;

    // Original quirk: the upper clamps use two radar pixels per tile, the
    // radar's scale only for a 72x72 map; the origin clamps below absorb it.
    if (mrx < rx)
        mrx = rx;
    if (mrx >= rx + rw)
        mrx = rx + MAP_WIDTH * 2 - 1;
    if (mry < ry)
        mry = ry;
    if (mry >= ry + rh)
        mry = ry + MAP_HEIGHT * 2 - 1;

    int mapX = (mrx - rx) / fRadarDivisor;
    int mapY = (mry - ry) / fRadarDivisor;
    origin.x = mapX - iVWCenterOffsetW;
    origin.y = mapY - iVWCenterOffsetH;
    origin.x = max(origin.x, 0);
    origin.y = max(origin.y, 0);
    origin.x = min(origin.x, MAP_WIDTH - viewable_width);
    origin.y = min(origin.y, MAP_HEIGHT - viewable_height);

    gpAdvManager->UpdateRadar(origin, true, true, iVWMines, iVWHeroes,
                              iVWTowns);
    draw_window();
    gpWindowManager->UpdateScreen(8, 8, 592, 544);
}

// The message-id test is an if-chain; the two codeX tests, the widget-id
// test and the map-dimension divisor are switches. The accept arm and the
// key arm share their last two statements.
// The radar drag is a pump: hold the button, keep the LAST mouse-move
// seen, and re-centre once per outer pass until the button comes up.
VA(0x005fcb10, 0x37F)
DC_ADDRESS(0x1964dc, 0x3f4)
MAC_ADDRESS(0x209ee0, 0x464)  // vtable slot 9 + anchor-callee update_view_world/update_radar
OD_ADDRESS(0x725060, 0x428)
DC_LOC(1710, 116)
int TViewWorldWindow::WindowHandler(message& msg)
{
    int handled = CAdvPopup::WindowHandler(msg);
    if (handled)
        return handled;

    if (!gpSoundManager->MusicPlaying())
        gpSoundManager->SwitchAmbientMusic(
            giTerrainToMusicTrack[gpAdvManager->lastTerrain]);

    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            gpWindowManager->dialogReturn = msg.codeY;
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (msg.codeY == RADAR_ID) {
                if (viewable_width == MAP_WIDTH && viewable_height == MAP_HEIGHT)
                    break;
                float radarDivisor;
                switch (MAP_HEIGHT) {
                case MAP_DIMENSION_SMALL:
                    radarDivisor = 4.0f;
                    break;
                case MAP_DIMENSION_MEDIUM:
                    radarDivisor = 2.0f;
                    break;
                case MAP_DIMENSION_LARGE:
                    radarDivisor = 1.3333f;
                    break;
                default:
                    radarDivisor = 1.0f;
                    break;
                }
                int mouseX = msg.mouseX;
                int mouseY = msg.mouseY;
                update_radar(mouseX, mouseY, radarDivisor);

                message rMsg;
                message rSaveMsg;
                rMsg.id = MESSAGE_NONE;
                while (rMsg.id != MESSAGE_LEFT_BUTTON_UP) {
                    Process1WindowsMessage();
                    rMsg = gpInputManager->GetEvent();
                    rSaveMsg = rMsg;
                    while (rMsg.id != MESSAGE_LEFT_BUTTON_UP
                           && rMsg.id != MESSAGE_NONE) {
                        if (rMsg.id == MESSAGE_MOUSE_MOVE)
                            rSaveMsg = rMsg;
                        Process1WindowsMessage();
                        rMsg = gpInputManager->GetEvent();
                    }
                    if (rSaveMsg.id == MESSAGE_MOUSE_MOVE) {
                        update_radar(rSaveMsg.codeX, rSaveMsg.codeY,
                                     radarDivisor);
                        rSaveMsg.id = MESSAGE_NONE;
                    }
                }
            }
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MAGNIFY_FAR_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FAR;
                giViewWorldScale = giViewWorldScaleFloat;
                update_view_world(msg);
                break;
            case MAGNIFY_MID_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
                giViewWorldScale = giViewWorldScaleFloat;
                update_view_world(msg);
                break;
            case MAGNIFY_FULL_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FULL;
                giViewWorldScale = giViewWorldScaleFloat;
                update_view_world(msg);
                break;
            case PUZZLE_ID:
                gpWindowManager->FadeScreen(1, 4, false);
                gpAdvManager->ViewPuzzle();
                gpWindowManager->FadeScreen(1, 4, false);
                gpAdvManager->RedrawAdvScreen(false, false);
                DrawWindow(false,
                    heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                init(type_point(origin.x + iVWCenterOffsetW,
                                origin.y + iVWCenterOffsetH, origin.z),
                     false);
                draw_window();
                gpWindowManager->UpdateScreen();
                break;
            case ACCEPT_ID:
                gpWindowManager->dialogReturn = msg.codeY;
                msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;
        }
    }
    return MESSAGE_DISPATCH_CONSUME;
}
