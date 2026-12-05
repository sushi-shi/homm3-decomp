// 26 Dreamcast functions in link order; 20 compiler-generated $-thunks
// omitted. Complete adds the two retail-only level-button callbacks below.
#include "va.h"
#include "objnames.h"
#include "includes.h"

#include "viewwrld.h"

#include "advmgr.h"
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
// Original DC name: giViewWorldScaleFloat; ViewWorld selects the floating
// tile scale. viewwrld.obj's .data opens with it, beside giViewWorldScale.
DATA(0x0068c6b8) float giViewWorldScaleFloat = 11.84f;
DATA(0x0068c6bc) int giViewWorldScale = 11;
DATA(0x006aab68)
bool iVWMines;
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
// Original DC name: eVWLevel. Unreferenced by retail and Dreamcast code; the
// Dreamcast public sits between iVWArtifacts and iVWTowns at the same offsets
// as these two retail flags.
DATA(0x006aac10) TSkillMastery eVWLevel;
DATA(0x006aac14)
bool iVWTowns;
// Complete centers the scaled map in a 608 x 544 viewport. The DC
// iVWCenterOffsetW/H stores at 0x195e24/0x195e2c halve the visible tile
// extents; those cells are separate from these pixel margins.
DATA(0x006aac18) int g_viewportLeftMargin;
DATA(0x006aac1c) int g_viewportTopMargin;
DATA(0x006aac20) CSprite* csVWIcons;
DATA(0x006aac28) Bitmap16Bit* memoryBuffer;
DATA(0x006aac30)
bool iVWHeroes;

// The magic-number float-to-int conversion: the Dreamcast row is `static`,
// and TViewWorldWindow::init's scale-table loop is its only call site,
// where it is inlined. Dreamcast names the local `const unsigned long
// magic`; its 0x59c00000 bits are read as a float and added to the double
// argument through a named double temporary.
DC_ADDRESS(0x192ee8, 0x62)
LOC(100, 5)
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    double adjusted = d;
    adjusted = *reinterpret_cast<const float*>(&magic) + adjusted;
    return *reinterpret_cast<long*>(&adjusted);
}

// E:\gamedcs\viewwrld.cpp:110
// The view-world symbol blit, shared by all five VWDrawSymbols arms.
// Retail owns a body at 0x5f73b0 that the Dreamcast roster order maps onto
// exactly: VWDrawSprite, the two hero-part rows, the two boat-part rows and
// VWDrawSymbols occupy six consecutive carve rows between two functions this
// file already claims, and the SH4:x86 size ratios (320:333, 844:1015 twice,
// 424:481 twice) hold across the whole run.

// Two facts here are the retail bytes' and not the Dreamcast's. The 32/2
// float pool constants and the .data 0x68c6b8 tile scale give the centering
// offset through __ftol, and the DESTINATION passed to CSprite::Draw is the
// UNCLIPPED origin: the four clip statements trim the source rectangle and
// leave a separate copy of the origin untouched, which retail proves by
// keeping x and y live in ESI/EDI across the whole clip block and pushing
// those, never the clamped copies.
// The reviewed Mac body computes adjusted x before y, retains both separately,
// and updates frame before the draw. That source shape aligns 99/107 Mac
// instructions at -O3.
// Its left clip computes width as 32 - tilex, while Windows retail emits
// baseX + 24. Substituting the former here changed Windows control flow and
// lowered its byte match, so the retail expression remains below.
// DC 119/120 and 127/128 apply the clipped amount to the zeroed/full tile
// fields (tilex += 8 - x; tilew -= 8 - x) and 145/146 guard the draw with a
// positive tilew/tileh block; both forms are byte-identical to the direct
// assignments and early return (89.00%). Clipping the offset-adjusted x/y
// parameters and drawing from saved copies instead drops to 84.93%; retail
// compares the clipped copies (ECX/EAX) where VC6 here compares the originals.
// Loki's GCC body subtracts the offset from the x/y parameter slots just
// before the draw, but DC stores the adjusted copies at lines 111/114 and
// retail reuses the dead x/y slots for tilew/tiley. Spelling the late
// `x -= offset; y -= offset;` scores 93.39% yet keeps x/y live, so it is
// rejected; adjusting x/y first and clipping copies scores 87.05%.
VA(0x005f73b0, 0x14D)
DC_ADDRESS(0x192f4c, 0x140)
MAC_ADDRESS(0x202fa4, 0x1ac)  // exhaustive dc-order-map inside the VWDrawAdvObj bracket
LOC(110, 52)
void VWDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, int frame, int x, int y, int z)
{
    int offset = (32.0f - giViewWorldScaleFloat) / 2.0f;
    int drawX = x - offset;
    int baseX = x - offset;
    int drawY = y - offset;
    int baseY = y - offset;

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex += 8 - baseX;
        tilew -= 8 - baseX;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh += baseY;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew > 0 && tileh > 0) {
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
                      gpWindowManager->screenBitmap, drawX, drawY, false,
                      true);
    }
}

DC_ADDRESS(0x1968d0, 0x148)
LOC(166, 57)
inline void VWClipScaleToScreenBuffer(int destX, int destY)
{
    if (destX + giViewWorldScale < ADVENTURE_VIEW_LEFT
        || destX >= ADVENTURE_VIEW_RIGHT)
        return;
    if (destY + giViewWorldScale < ADVENTURE_VIEW_TOP
        || destY >= ADVENTURE_VIEW_BOTTOM)
        return;

    int mwidth = memoryBuffer->GetWidth();
    int swidth = gpWindowManager->screenBitmap->GetWidth();

    int screenX = destX;
    int screenY = destY;
    if (screenX < ADVENTURE_VIEW_LEFT)
        screenX = ADVENTURE_VIEW_LEFT;
    else if (screenX > ADVENTURE_VIEW_RIGHT)
        screenX = ADVENTURE_VIEW_RIGHT;
    if (screenY < ADVENTURE_VIEW_TOP)
        screenY = ADVENTURE_VIEW_TOP;
    else if (screenY > ADVENTURE_VIEW_BOTTOM)
        screenY = ADVENTURE_VIEW_BOTTOM;

    unsigned short* screenBufferLineStart =
        gpWindowManager->screenBitmap->GetMap(screenX, screenY);
    unsigned short* sourceBufferLineStart = memoryBuffer->GetMap(0, 0);

    for (int y = 0; y < giViewWorldScale; ++y) {
        if (destY + y < ADVENTURE_VIEW_TOP || destY + y >= ADVENTURE_VIEW_BOTTOM)
            continue;

        unsigned short* screenBuffer = screenBufferLineStart;
        for (int x = 0; x < giViewWorldScale; ++x) {
            if (destX + x >= ADVENTURE_VIEW_LEFT
                && destX + x < ADVENTURE_VIEW_RIGHT) {
                unsigned short* sourcePixel =
                    sourceBufferLineStart + scaleLine[x];
                if (*sourcePixel)
                    *screenBuffer = *sourcePixel;
                ++screenBuffer;
            }
        }
        // The retained call in the river/road expansions precedes the
        // row-offset calculation; keep that evaluation order explicit.
        sourceBufferLineStart = memoryBuffer->GetMap(0, 0);
        sourceBufferLineStart += mwidth * scaleLine[y];
        screenBufferLineStart += swidth;
    }
}

// This is the caller-facing half of the same source boundary; inlined into
// VWDrawAdvObj, including the nested clipped helper above.
// VWDrawRoad's residual (99.54%) is this row-offset product's operand
// registers; swapping the factors here is byte-flat in every expansion.
DC_ADDRESS(0x196a18, 0x100)
LOC(226, 34)
inline void VWScaleToScreenBuffer(int destX, int destY)
{
    if (destX < ADVENTURE_VIEW_LEFT
        || destX + giViewWorldScale >= ADVENTURE_VIEW_RIGHT
        || destY < ADVENTURE_VIEW_TOP
        || destY + giViewWorldScale >= ADVENTURE_VIEW_BOTTOM) {
        VWClipScaleToScreenBuffer(destX, destY);
        return;
    }

    int mwidth = memoryBuffer->GetWidth();
    int swidth = gpWindowManager->screenBitmap->GetWidth();
    unsigned short* screenBufferLineStart =
        gpWindowManager->screenBitmap->GetMap(destX, destY);
    unsigned short* sourceBufferLineStart = memoryBuffer->GetMap(0, 0);

    for (int y = 0; y < giViewWorldScale; ++y) {
        unsigned short* screenBuffer = screenBufferLineStart;
        for (int x = 0; x < giViewWorldScale; ++x) {
            unsigned short* sourcePixel = sourceBufferLineStart + scaleLine[x];
            if (*sourcePixel)
                *screenBuffer = *sourcePixel;
            ++screenBuffer;
        }
        sourceBufferLineStart =
            memoryBuffer->GetMap(0, 0) + mwidth * scaleLine[y];
        screenBufferLineStart += swidth;
    }
}

// DC 0x19310a/0x193120 (and the shadow twin) compute the cell offsets as
// (3 - column - 1) * 32 and (2 - row - 1) * 32.
VA(0x005f7500, 0x3F7)
DC_ADDRESS(0x19308c, 0x34c)
MAC_ADDRESS(0x203150, 0x530)
LOC(265, 77)
void advManager::VWDrawHeroPart(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        NewmapCell* heroCell = GetCell(currHero->get_location());

        if (!heroCell->IsBeachBorder) {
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
LOC(346, 77)
void advManager::VWDrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        NewmapCell* heroCell = GetCell(currHero->get_location());

        if (!heroCell->IsBeachBorder) {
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
LOC(427, 33)
void advManager::VWDrawBoatPart(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    NewmapCell* boatCell = GetCell(currBoat->get_location());

    if (!boatCell->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

VA(0x005f7ef0, 0x1E1)
DC_ADDRESS(0x1938cc, 0x1a8)
MAC_ADDRESS(0x203e48, 0x298)
LOC(464, 34)
void advManager::VWDrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    NewmapCell* boatCell = GetCell(currBoat->get_location());

    if (!boatCell->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

VA(0x005f80e0, 0x1F6)
DC_ADDRESS(0x193a74, 0x200)
MAC_ADDRESS(0x2040e0, 0x27c)
LOC(510, 60)
void advManager::VWDrawSymbols(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    if (!thisCell->is_trigger)
        return;

    unsigned char explored =
        (GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit) != 0;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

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

// Dreamcast supplies the original helper boundaries, locals, scope nesting
// and statement order. Complete's retail body independently corroborates the
// same six-layer object walk, separate hero/boat part scopes, flagged-object
// path, cursor cases, and final scaled-buffer helper expansion.
VA(0x005f82e0, 0x8F1)
DC_ADDRESS(0x193c74, 0x778)
MAC_ADDRESS(0x20435c, 0x9bc)  // link order + signature/callee/CFG corroboration
LOC(578, 235)
void advManager::VWDrawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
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

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin,
        baseY = destY * giViewWorldScale + g_viewportTopMargin;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero =
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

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
                    CSprite* sprPtr = map->Sprites[
                        map->Objects[objCell->ObjectIndex].TypeID];
                    // Dreamcast line 620 performs this third CObject lookup as a
                    // standalone source statement. Its value is optimized out of
                    // Complete, but the statement is part of the original shape.
                    unsigned short objectTypeIndex =
                        map->Objects[objCell->ObjectIndex].TypeID;

                    if (!explored
                        && (!iVWTerrains
                            || !akAdvObjectTypeTraits[objType->Type].m_isDecoration))
                        continue;

                    if (!objType->PlacementMask[
                            CObjectType::_getBitPos(objCell->CellX,
                                                    objCell->CellY)]
                        || objType->IsUnderlay)
                        continue;

                    drewSomething = 1;
                    if (hasFlag(objType->Type)) {
                        int triggerX;
                        int triggerY;
                        map->Objects[objCell->ObjectIndex].FindTrigger(
                            triggerX, triggerY);
                        int owner = GetFlaggedObjectOwner(
                            GetCell(type_point(triggerX, triggerY, z)));

                        sprPtr->DrawAdvObjWithFlag(
                            (animCtr
                             + map->Objects[objCell->ObjectIndex]
                                   .frameOffset)
                                % sprPtr->GetNumFrames(0),
                            (objType->Width - objCell->CellX - 1) * 32,
                            (objType->Height - objCell->CellY - 1) * 32,
                            32, 32, memoryBuffer, 0, 0,
                            gGamePalette->Palette[64 + owner], false);
                    } else {
                        sprPtr->DrawAdvObj(
                            (animCtr
                             + map->Objects[objCell->ObjectIndex]
                                   .frameOffset)
                                % sprPtr->GetNumFrames(0),
                            (objType->Width - objCell->CellX - 1) * 32,
                            (objType->Height - objCell->CellY - 1) * 32,
                            32, 32, memoryBuffer, 0, 0, false);
                    }
                }
            }

            if (foundHero && explored) {
                int part;
                int partHigh;
                int partLow;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = 2;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = 3;
                    partHigh = 5;
                } else {
                    continue;
                }

                for (part = partLow; part <= partHigh; ++part) {
                    if (heroParts[part].IsValid) {
                        drewSomething = 1;
                        VWDrawHeroPart(part, heroParts[part], baseX, baseY,
                                       0, 0, 32, 32);
                    }
                }
            }

            if (foundBoat && explored) {
                int boatPart;
                int boatPartHigh;
                int boatPartLow;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    boatPartLow = 0;
                    boatPartHigh = 2;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    boatPartLow = 3;
                    boatPartHigh = 5;
                } else {
                    continue;
                }

                for (boatPart = boatPartLow; boatPart <= boatPartHigh;
                     ++boatPart) {
                    if (boatParts[boatPart].IsValid) {
                        drewSomething = 1;
                        VWDrawBoatPart(boatPart, boatParts[boatPart], baseX, baseY,
                                       0, 0, 32, 32);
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
            int fallbackHeroPart;
            for (fallbackHeroPart = 0; fallbackHeroPart <= 5;
                 ++fallbackHeroPart) {
                if (heroParts[fallbackHeroPart].IsValid) {
                    drewSomething = 1;
                    VWDrawHeroPart(fallbackHeroPart,
                                   heroParts[fallbackHeroPart],
                                   baseX, baseY, 0, 0, 32, 32);
                }
            }
        }

        if (foundBoat && explored) {
            int fallbackBoatPart;
            for (fallbackBoatPart = 0; fallbackBoatPart <= 5;
                 ++fallbackBoatPart) {
                if (boatParts[fallbackBoatPart].IsValid) {
                    drewSomething = 1;
                    VWDrawBoatPart(fallbackBoatPart,
                                   boatParts[fallbackBoatPart],
                                   baseX, baseY, 0, 0, 32, 32);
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
// Residual (87.06%): `baseY` is DECLARED FIRST here - retail loads both
// iVWCenterOffsetW and iVWCenterOffsetH before either imul and multiplies
// destY first (`mov esi,eax / imul eax,[ebp+0x18] / imul esi,[ebp+0x14]`),
// which the baseX-first comma declaration cannot produce; the swap alone is
// worth 83.9809 -> 87.0563 and also fixes the prologue (retail loads srcX
// before `push ebx`) and srcX's register. Mac 0x204f54/0x204f6c
// calls GetLocalPlayerGamePos before GetMapExtra; CodeWarrior evaluates the
// joined `(1 << pos) & GetMapExtra(...)` the other way round, so the mask
// uses VWDrawAdvObj's two-statement form. As there, the masked bits are a
// second local: Dreamcast writes 1 << pos to playerBit's CodeView home
// (sp+0x48, read back once) and keeps the masked value in r9 for all five
// later tests; retail holds the bit in edi and stores `and eax, edi`
// (87.65 -> 88.69%; one reassigned playerBit gives `and esi, eax`). With the
// second local, Dreamcast's baseX-first order (lines 835, 836) is 85.04% as a
// comma declaration or as two statements. MEASURED AND REJECTED:
// the same baseY-first swap in VWDrawAdvObj itself (byte-flat, 96.4955). What is left is srcX/srcY:
// retail RE-READS both parameter homes for the inlined type_point
// (`mov ecx,[ebp+8] / mov esi,[ebp+0xc]` between the two bitfield words)
// where we still hold them in registers across the guard, plus the one
// under-inlined `memoryBuffer->GetMap(0,0)` inside VWScaleToScreenBuffer's
// row loop, which retail folds to `mov ebx,[memoryBuffer] / mov ebx,[ebx+0x30]`.
// THAT UNDER-INLINE IS NOW PRICED EXACTLY (`predict-inline --trace`): this body
// has cb 977, so budget 1954; by the VWScaleToScreenBuffer site it is down to
// 1383, giving the nested pool (1383-241)/1 = 1142 and then
// (1142-356)/6 = 131 at VWClipScaleToScreenBuffer's depth. Its three GetMap
// expansions cost 45 each and the third is refused with 41 left - short by 4.
// Any of these closes it: this body's cb >= 989 (+12), the depth-1 spend before
// the scale call 24 lower, one fewer call site in VWScaleToScreenBuffer
// (divisor 6 -> 5 gives 157), or VWClipScaleToScreenBuffer's cb <= 332.
// Measured and byte-flat: merging the two clip guards, plain-`if` clamps,
// splitting the entry guard into two or four ifs, and naming the type_point
// local. Measured worse: caching GetMap(0,0) in a local across the row loop
// (unit 96.76 -> 95.77 - retail reloads it), and dropping the clamp upper
// bounds (this body +1.36, unit -2.03).
// Bool foundHero/foundBoat locals fed by the restored bool scan helper are
// also byte-flat (89.05%); native local primitive 0x20 does not distinguish
// their original spelling, and the extra nested GetMap remains.
// 2026-10-08: GetMap spelled `reinterpret_cast<unsigned short*>(byte row) + x`
// (cb 43, as are C-style and Pitch*y forms; static_cast-via-void* is 45)
// admits that third expansion and matches the call set (87.86%), and lifts
// VWDrawShroud to 89.19%, but drops kb::oldmain 88.59 -> 87.95 and five exact
// winmgr/smackmgr/customcampaign bodies, which retail keeps calling it.
// Mac 0x205020 clears the scratch buffer through bzero, so the clear is
// ZeroMemory as in VWDrawShroud (Windows-flat, 87.65%).
// 2026-11-29 solver: besides GetMap's own cost, only root cb 990..2097
// (ours 949), a GetNumFrames or DrawAdvObjShadow site removal (DC 0x194656
// and 0x1946aa call both here) or a lighter scale/clip body fits; Dreamcast
// also calls both TDrawParts array constructors (0x1944a4/0x1944b2).
VA(0x005f8be0, 0x636)
DC_ADDRESS(0x1943ec, 0x462)
MAC_ADDRESS(0x204ea0, 0x5e4)  // exhaustive dc-order-map + VWCompleteDraw call order (5th layer)
LOC(822, 114)
void advManager::VWDrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    int baseY = destY * giViewWorldScale + g_viewportTopMargin,
        baseX = destX * giViewWorldScale + g_viewportLeftMargin;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero =
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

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

        if (!explored
            && (!iVWTerrains
                || !akAdvObjectTypeTraits[objType->Type].m_isDecoration))
            continue;

        if (!objType->ShadowMask[
                CObjectType::_getBitPos(objCell->CellX, objCell->CellY)]
            || objType->IsUnderlay)
            continue;

        drewSomething = 1;
        sprPtr->DrawAdvObjShadow(
            (animCtr
             + map->Objects[objCell->ObjectIndex].frameOffset)
                % sprPtr->GetNumFrames(0),
            (objType->Width - objCell->CellX - 1) * 32,
            (objType->Height - objCell->CellY - 1) * 32,
            32, 32, memoryBuffer, 0, 0, false);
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
        for (int part = 0; part <= 5; ++part) {
            if (heroParts[part].IsValid) {
                drewSomething = 1;
                VWDrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                     0, 0, 32, 32);
            }
        }
    }

    if (foundBoat && explored) {
        for (int boatPart = 0; boatPart <= 5; ++boatPart) {
            if (boatParts[boatPart].IsValid) {
                drewSomething = 1;
                VWDrawBoatPartShadow(boatPart, boatParts[boatPart],
                                     baseX, baseY, 0, 0, 32, 32);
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
LOC(946, 31)
void advManager::VWDrawRiver(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(playerBit & GetMapExtra(srcX, srcY, z)) && !iVWTerrains)
        return;

    if (!thisCell->RiverSet)
        return;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, 0, 0, 32, 32, memoryBuffer, 0, 0,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + 8);
}

// The scaled road layer - the river layer's twin, differing only in the
// tested bitfield (RoadSet, byte-aligned at the head of its own allocation
// unit), the tileset array and the two flip bits (4 and 5 instead of 2 and
// 3). Retail's identical instruction stream either side of those four
// differences is what pairs the two.
// Residual (99.5374%): four register/operand differences remain in the
// clipped scaler's row latch. Reading the buffer before calculating its
// offset recovers the native instruction order; reversing the multiplication
// operands is byte-flat. Keep the canonical shared scaler and pixel accessors.
// Retail's river and road differ in exactly this: the road reverses the
// factor order of both scaler expansions' row products, and our road
// reverses only the clipped one. No phase or declaration offset reaches it
// (compile-m, one assembly). Dreamcast's road has two more unrecorded lines
// than the river between baseY and the buffer clear (1004..1008 against
// 965..967), where the full-size DrawRoad adjusts tileh; a dead tileh
// adjustment there, with one to four dead tile locals, is byte-flat.
VA(0x005f95b0, 0x38B)
DC_ADDRESS(0x1949cc, 0x17c)
MAC_ADDRESS(0x205750, 0x2cc)  // exhaustive dc-order-map + VWCompleteDraw call order (3rd layer)
LOC(985, 33)
void advManager::VWDrawRoad(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(playerBit & GetMapExtra(srcX, srcY, z)) && !iVWTerrains)
        return;

    if (!thisCell->RoadSet)
        return;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, 0, 0, 32, 32, memoryBuffer, 0, 0,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + 8);
}

// Preserve the latched shroud decision and the star arm's early return;
// moving that arm behind a forward goto changes VC6's block placement.
// Mac 0x205b88/0x205ba4 explicitly assigns lookup in both branches, and
// 0x205bc4/0x205d98 call the two-argument zeroing routine. ZeroMemory uses
// the existing platform API while preserving Windows' inline zero fill.
// These two source controls are Windows-flat at 88.3551% (four states,
// two objects). Both ordinary CodeWarrior and retail retain eleven calls;
// the remaining shape comparison is not an exact Mac verdict.
// Probes (2026-09-29): Dreamcast rows 1053..1094 put the draw arm first under
// the inverted condition, with `if (allBlack) lookup = 0; else ...` (73.91%);
// retail keeps this no-draw-first order. DC 1045's bCloudFlip store before
// baseX/baseY is +0.04 only. Retail's frame is 0x10 against our 0xc: hflip
// and lookup get real locals where this body reuses the parameter homes.
// DC's unsigned-char bCloudFlip is a lowered bool: retail hands it to
// DrawShroudTile's bool parameter unconverted (86.72 -> 88.36%).
VA(0x005f9940, 0x44A)
DC_ADDRESS(0x194b48, 0x284)
MAC_ADDRESS(0x205a1c, 0x4dc)  // exhaustive dc-order-map + VWCompleteDraw call order (the iVWTerrains-gated layer)
LOC(1026, 79)
void advManager::VWDrawShroud(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0) {
        return;
    }
    if (srcY < 0) {
        return;
    }
    if (srcX >= MAP_WIDTH) {
        return;
    }
    if (srcY >= MAP_HEIGHT) {
        if (!gbAllBlack) {
            return;
        }
    }

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(playerBit & GetMapExtra(srcX, srcY, z))) {
        if (!iVWTerrains) {
            return;
        }
    }

    int lookup = 0;
    bool hflip = false;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

    unsigned char drawShroud;

    if (!gbAllBlack
        && ((GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit)
            || gbDrawingPuzzle)) {
        drawShroud = false;
    } else {
        drawShroud = true;
        if (gbAllBlack) {
            lookup = 0;
        } else {
            lookup = GetCloudLookup(srcX, srcY, z);
        }
        if (!lookup) {
            ZeroMemory(memoryBuffer->GetMap(0, 0),
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            starTileset->DrawShroudTile(
                ((srcX * 85 ^ srcY * 85) / 64) & 3, 0, 0, 32, 32, memoryBuffer,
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
            lookup = CLOUD_DRAW_FRAME_4;
        }
    }

    if (gbDrawingPuzzle) {
        return;
    }
    if (!drawShroud) {
        return;
    }

    ZeroMemory(memoryBuffer->GetMap(0, 0),
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
    cloudIcons->DrawShroudTile(
        lookup - 1, 0, 0, 32, 32, memoryBuffer, 0, 0, hflip, false);
    VWScaleToScreenBuffer(baseX, baseY + 8);
}

VA(0x005f9d90, 0x13C)
MAC_ADDRESS(0x204d18, 0x188)
void VWClipScaleToScreenBuffer(int destX, int destY);

VA(0x005f9ed0, 0x310)
DC_ADDRESS(0x194dcc, 0x1e2)
MAC_ADDRESS(0x205ef8, 0x370)
LOC(1114, 51)
void advManager::VWDrawUnderlay(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(playerBit & GetMapExtra(srcX, srcY, z)) && !iVWTerrains)
        return;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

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
                    (animCtr
                     + map->Objects[objCell->ObjectIndex]
                           .frameOffset)
                        % sprPtr->GetNumFrames(0),
                    (objType->Width - objCell->CellX - 1) * 32,
                    (objType->Height - objCell->CellY - 1) * 32,
                    32, 32, memoryBuffer, 0, 0, false);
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
LOC(1174, 87)
void advManager::VWDrawGround(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(playerBit & GetMapExtra(srcX, srcY, z)) && !iVWTerrains)
        return;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin;
    int baseY = destY * giViewWorldScale + g_viewportTopMargin;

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
                frame = 32 + (srcY & 3);
            }
        } else if (srcX == MAP_WIDTH) {
            if (srcY == -1) {
                frame = 17;
            } else if (srcY == MAP_HEIGHT) {
                frame = 18;
            } else if (srcY >= 0 && srcY < MAP_HEIGHT) {
                frame = 24 + (srcY & 3);
            }
        } else if (srcY == -1) {
            if (srcX >= 0 && srcX < MAP_WIDTH) {
                frame = 20 + (srcX & 3);
            }
        } else if (srcY == MAP_HEIGHT) {
            if (srcX >= 0 && srcX < MAP_HEIGHT) {
                frame = 28 + (srcX & 3);
            }
        }

        if (frame == -1) {
            frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);
        }

        memset(memoryBuffer->GetMap(0, 0), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        borderTileset->DrawTile(
            frame, 0, 0, 32, 32, memoryBuffer, 0, 0, false, false);

        VWScaleToScreenBuffer(baseX, baseY + 8);
    } else {
        memset(memoryBuffer->GetMap(0, 0), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, 0, 0, 32, 32, memoryBuffer, 0, 0,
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
LOC(1307, 86)
TViewWorldWindow::TViewWorldWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    ResourceManager::del_Spr_from_Cache();
    x = 0;
    y = 0;
    width = WINDOW_SCREEN_WIDTH;
    height = WINDOW_SCREEN_HEIGHT;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(
        607, 195, 190, 381, 14, "VWorld.pcx", 0x800));
    Widgets.push_back(new border(630, 26, 144, 144, RADAR_ID, 1));
    Widgets.push_back(new textWidget(
        608, 194, 188, 49, GameText->GetText(GENERAL_TEXT_VIEW_WORLD), "bigfont.fnt",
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
        650, 260, 130, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_TOWN), "Calli10R.fnt",
        font::PRIMARY, 0, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 280, 130, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_HERO), "Calli10R.fnt",
        font::PRIMARY, 1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 300, 130, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_ARTIFACT), "Calli10R.fnt",
        font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 320, 130, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_TELEPORTER), "Calli10R.fnt",
        font::PRIMARY, 3, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        650, 340, 130, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_GATE), "Calli10R.fnt",
        font::PRIMARY, 4, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        614, 368, 60, 18, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_MINE), "Calli10R.fnt",
        font::PRIMARY, 12, font::LEFT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        722, 368, 70, 18, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_RESOURCE), "Calli10R.fnt",
        font::PRIMARY, 13, font::RIGHT_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 384, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_WOOD), "Calli10R.fnt",
        font::PRIMARY, 6,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 404, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_MERCURY), "Calli10R.fnt",
        font::PRIMARY, 7,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 424, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_ORE), "Calli10R.fnt",
        font::PRIMARY, 8,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 444, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_SULFUR), "Calli10R.fnt",
        font::PRIMARY, 9,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 464, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_CRYSTAL), "Calli10R.fnt",
        font::PRIMARY, 10,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 484, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_GEMS), "Calli10R.fnt",
        font::PRIMARY, 11,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        648, 504, 120, 20, GameText->GetText(GENERAL_TEXT_VIEW_WORLD_GOLD), "Calli10R.fnt",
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
        viewWorldUndergroundHandler, 0, 1);
    m_surfaceButton = new type_func_button(
        686, 538, 32, 32, -1, "iam003.def",
        viewWorldSurfaceHandler, 0, 1);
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

    if (origin.z == 1 || gpGame->GetNumMapLevels() == 1)
        m_undergroundButton->hide();
    if (origin.z == 0)
        m_surfaceButton->hide();
}

VA_COMPGEN(0x005fbd30, 0x21, SCALAR_DELETING_DTOR, TViewWorldWindow)

VA(0x005fbd60, 0x86)
DC_ADDRESS(0x195ac4, 0x84)
MAC_ADDRESS(0x208d70, 0xe8)
LOC(1396, 10)
TViewWorldWindow::~TViewWorldWindow()
{
    delete memoryBuffer;
    ResourceManager::Dispose(csVWIcons);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    ResourceManager::del_Spr_from_Cache();
}

// Complete-only address-taken callback for the iAm003 surface button; the
// body clears origin.z and redraws the map.
// Both level callbacks answer a left click (WIDGET_DESELECT without the
// RIGHT modifier) only, as TViewArmyWindow's cast-spell callback does: swap which of the two level buttons is pressed, redraw
// the released one, repaint the world and the radar, and flip the
// whole screen.
VA(0x005fbdf0, 0xC6)
MAC_ADDRESS(0x208e58, 0xe4)
int viewWorldSurfaceHandler(message& msg)
{
    if (msg.codeX != widget::WIDGET_DESELECT
        || (msg.qualifier & MESSAGE_MODIFIER_RIGHT))
        return 0;
    TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.window);
    window->origin.z = 0;
    window->m_surfaceButton->hide();
    window->m_undergroundButton->show();
    window->m_undergroundButton->Draw();
    window->draw_window();
    gpAdvManager->UpdateRadar(window->origin, true, true, iVWMines, iVWHeroes,
                              iVWTowns);
    gpWindowManager->UpdateScreen();
    return 1;
}

// Complete-only address-taken callback for the iAm010 underground button;
// the body sets origin.z and redraws the map.
VA(0x005fbec0, 0xD0)
MAC_ADDRESS(0x208f3c, 0xe4)
int viewWorldUndergroundHandler(message& msg)
{
    if (msg.codeX != widget::WIDGET_DESELECT
        || (msg.qualifier & MESSAGE_MODIFIER_RIGHT))
        return 0;
    TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.window);
    window->origin.z = 1;
    window->m_surfaceButton->show();
    window->m_undergroundButton->hide();
    window->m_surfaceButton->Draw();
    window->draw_window();
    gpAdvManager->UpdateRadar(window->origin, true, true, iVWMines, iVWHeroes,
                              iVWTowns);
    gpWindowManager->UpdateScreen();
    return 1;
}

VA(0x005fbf90, 0x2A3)
DC_ADDRESS(0x195b48, 0x1e6)
MAC_ADDRESS(0x209020, 0x27c)
LOC(1409, 84)
void advManager::ViewWorld(int iWhatToDraw, TSkillMastery level)
{
    gbInViewWorld = 1;
    iVWArtifacts = false;
    iVWTowns = false;
    iVWHeroes = false;
    iVWResources = false;
    iVWTerrains = false;
    iVWMines = false;

    switch (iWhatToDraw) {
    case eSpellViewEarth:
        switch (level) {
        case eMasteryAdvanced:
            iVWMines = true;
            iVWResources = true;
            break;
        case eMasteryExpert:
            iVWTerrains = true;
            iVWMines = true;
            iVWResources = true;
            break;
        default:
            iVWResources = true;
            break;
        }
        break;
    case eSpellViewAir:
        switch (level) {
        case eMasteryAdvanced:
            iVWHeroes = true;
            iVWArtifacts = true;
            break;
        case eMasteryExpert:
            iVWTowns = true;
            iVWHeroes = true;
            iVWArtifacts = true;
            break;
        default:
            iVWArtifacts = true;
            break;
        }
        break;
    }

    giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
    giViewWorldScale = 11;
    csVWIcons = ResourceManager::GetSprite("VWsymbol.def");
    memoryBuffer = new Bitmap16Bit(64, 64);
    gpAdvManager->DemobilizeCurrHero(false, true);
    gpWindowManager->colorCyclingOn = 0;
    giCycleType = 2;
    {
        TViewWorldWindow viewWorldWindow;
        type_point mapCenter = get_map_center();

        viewWorldWindow.init(mapCenter, false);
        viewWorldWindow.draw_window();
        gpWindowManager->colorCyclingOn = 1;
        viewWorldWindow.DoModal(false);
    }
    gbInViewWorld = 0;
    UpdateRadar(false, true, iVWMines, iVWHeroes, iVWTowns);
    gpWindowManager->colorCyclingOn = 0;
    RedrawAdvScreen(1, 0);
    giCycleType = 0;
    gpWindowManager->colorCyclingOn = 1;
}

// Recentres the view-world map on new_center and repaints the radar.
// Every division by two is written `>> 1`. The scale table is the one call
// site of the file's `ftol`, and the two clamped extents are compared
// against MAP_WIDTH/MAP_HEIGHT for EQUALITY: a map that exactly fills the
// view keeps the origin at (0, 0, new_center.z) with no clamping at all.
// iSkipLevel is declared BELOW the two extent assignments.
// Original init@TViewWorldWindow@@QAAXUtype_point@@_N@Z proves bool updateFlag.
VA(0x005fc240, 0x274)
DC_ADDRESS(0x195d30, 0x2ca)
MAC_ADDRESS(0x20929c, 0x514)  // anchor-caller ViewWorld, anchor-callee UpdateRadar
LOC(1496, 51)
void TViewWorldWindow::init(type_point new_center, bool updateFlag)
{
    int i;

    viewable_width = 608 / giViewWorldScale;
    viewable_height = 544 / giViewWorldScale;
    float skipLevel = 32.0f / giViewWorldScaleFloat;
    for (i = 0; i < giViewWorldScale; i++)
        scaleLine[i] = ftol(static_cast<float>(i) * skipLevel);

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

    g_viewportLeftMargin = (608 - viewable_width * giViewWorldScale) >> 1;
    g_viewportTopMargin = (544 - viewable_height * giViewWorldScale) >> 1;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpAdvManager->UpdateRadar(origin, updateFlag, true, iVWMines, iVWHeroes,
                              iVWTowns);
    if (gpGame->GetNumMapLevels() > 1) {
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
// updateRadar and the puzzle path in the window handler.
DC_ADDRESS(0x195ffc, 0x42)
MAC_ADDRESS(0x2097b0, 0x58)
LOC(1549, 4)
void TViewWorldWindow::draw_window()
{
    gpAdvManager->VWCompleteDraw(origin.x, origin.y, origin.z,
                                viewable_width, viewable_height);
}

VA(0x005fc4c0, 0x2E0)
DC_ADDRESS(0x196040, 0x1e8)
MAC_ADDRESS(0x209808, 0x2b8)
LOC(1558, 82)
void advManager::VWCompleteDraw(int startX, int startY, int z, int drawwidth,
                                int drawheight)
{
    int row;
    int col;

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

// Original update_view_world@TViewWorldWindow@@AAAXAAUmessage@@@Z proves
// the private method's message reference; preserve that boundary in callers.
VA(0x005fc7a0, 0x147)
DC_ADDRESS(0x196228, 0xd4)
MAC_ADDRESS(0x209ac0, 0x178)
LOC(1646, 24)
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

    type_point center(origin.x + iVWCenterOffsetW,
                      origin.y + iVWCenterOffsetH, origin.z);

    init(center, true);
    draw_window();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
}

VA(0x005fc8f0, 0x213)
DC_ADDRESS(0x1962fc, 0x1e0)
MAC_ADDRESS(0x209c38, 0x2a8)
LOC(1675, 30)
void TViewWorldWindow::update_radar(int mrx, int mry, float fRadarDivisor)
{
    const widget* radar = gpAdvManager->advWindow->RadarWidget;
    int rx = radar->x;
    int ry = radar->y;
    int rw = radar->width;
    int rh = radar->height;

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

    origin.x = static_cast<int>((mrx - rx) / fRadarDivisor) - iVWCenterOffsetW;
    origin.y = static_cast<int>((mry - ry) / fRadarDivisor) - iVWCenterOffsetH;
    origin.x = max(static_cast<int>(origin.x), 0);
    origin.y = max(static_cast<int>(origin.y), 0);
    origin.x = min(static_cast<int>(origin.x),
                        MAP_WIDTH - viewable_width);
    origin.y = min(static_cast<int>(origin.y),
                        MAP_HEIGHT - viewable_height);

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
LOC(1710, 116)
int TViewWorldWindow::WindowHandler(message& msg)
{
    message rMsg;
    message rSaveMsg;
    type_point center;
    float radarDivisor;
    int handled;

    handled = CAdvPopup::WindowHandler(msg);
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
            if (msg.codeY != RADAR_ID)
                break;
            if (viewable_width == MAP_WIDTH && viewable_height == MAP_HEIGHT)
                break;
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
            update_radar(msg.mouseX, msg.mouseY, radarDivisor);
            do {
                Process1WindowsMessage();
                rSaveMsg = rMsg = gpInputManager->GetEvent();
                while (rMsg.id != MESSAGE_LEFT_BUTTON_UP
                       && rMsg.id != MESSAGE_NONE) {
                    if (rMsg.id == MESSAGE_MOUSE_MOVE)
                        rSaveMsg = rMsg;
                    Process1WindowsMessage();
                    rMsg = gpInputManager->GetEvent();
                }
                if (rSaveMsg.id == MESSAGE_MOUSE_MOVE)
                    update_radar(rSaveMsg.codeX, rSaveMsg.codeY,
                                 radarDivisor);
            } while (rMsg.id != MESSAGE_LEFT_BUTTON_UP);
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MAGNIFY_FAR_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FAR;
                giViewWorldScale = 7;
                update_view_world(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case MAGNIFY_MID_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
                giViewWorldScale = 11;
                update_view_world(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case MAGNIFY_FULL_ID:
                giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FULL;
                giViewWorldScale = 16;
                update_view_world(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case PUZZLE_ID:
                gpWindowManager->FadeScreen(1, 4, 0);
                gpAdvManager->ViewPuzzle();
                gpWindowManager->FadeScreen(1, 4, 0);
                gpAdvManager->RedrawAdvScreen(0, 0);
                DrawWindow(false,
                    heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                center = type_point(origin.x + iVWCenterOffsetW,
                                    origin.y + iVWCenterOffsetH, origin.z);
                init(center, false);
                draw_window();
                gpWindowManager->UpdateScreen();
                return MESSAGE_DISPATCH_CONSUME;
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
