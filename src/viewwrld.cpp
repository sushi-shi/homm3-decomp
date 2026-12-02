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
DATA(0x0068c6bc) int g_viewWorldScale = 11;
DATA(0x006aab68)
bool g_viewMines;
DATA(0x006aab78) bool g_vwTerrains;
DATA(0x006aab79)
bool g_viewResources;
// The half-extents init derives from the two viewable dimensions and the
// three view-world readers below consume. Only viewwrld.obj references
// either address (four dir32 sites each: init writes both, and
// update_view_world / update_radar / WindowHandler read them), which is
// what makes them file statics rather than shared globals. The names are
// role-based house placeholders; neither CodeView corpus spells them.
DATA(0x006aab7c)
static int g_viewHalfHeight;
DATA(0x006aab80)
static int g_viewHalfWidth;
DATA(0x006aab84) int g_scaleLine[32];
DATA(0x006aac08)
bool g_viewArtifacts;
// Original DC name: eVWLevel. Unreferenced by retail and Dreamcast code; the
// Dreamcast public sits between iVWArtifacts and iVWTowns at the same offsets
// as these two retail flags.
DATA(0x006aac10) TSkillMastery g_vwLevel;
DATA(0x006aac14)
bool g_viewTowns;
DATA(0x006aac18) int g_vwCenterOffsetW;
DATA(0x006aac1c) int g_vwCenterOffsetH;
DATA(0x006aac20) CSprite* g_csVwIcons;
DATA(0x006aac28) Bitmap16Bit* g_memoryBuffer;
DATA(0x006aac30)
bool g_viewHeroes;

// E:\gamedcs\viewwrld.cpp:100
// The magic-number float-to-int conversion: the Dreamcast row is `static`,
// and TViewWorldWindow::init's scale-table loop is its only call site,
// where it is inlined. Dreamcast names the local `const unsigned long
// magic`; its 0x59c00000 bits are read as a float and added to the double
// argument through a named double temporary.
DC_ADDRESS(0x192ee8, 0x62)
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
void vwDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, int frame, int x, int y, int z)
{
    int offset = (32.0f - g_viewWorldScaleFloat) / 2.0f;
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
        if (thisCell->m_type == HERO)
            owner = gpGame->getHero(thisCell->m_extraInfo)->playerOwner;
        else if (hasFlag(thisCell->m_type))
            owner = getFlaggedObjectOwner(thisCell);

        if (owner >= 0)
            frame += owner * 19;
        else
            frame += 8 * 19;

        srcIcon->Draw(0, frame, tilex, tiley, tilew, tileh,
                      gpWindowManager->m_screenBitmap, drawX, drawY, false,
                      true);
    }
}

DC_ADDRESS(0x1968d0, 0x148)
inline void vwClipScaleToScreenBuffer(int destX, int destY)
{
    if (destX + g_viewWorldScale < ADVENTURE_VIEW_LEFT
        || destX >= ADVENTURE_VIEW_RIGHT)
        return;
    if (destY + g_viewWorldScale < ADVENTURE_VIEW_TOP
        || destY >= ADVENTURE_VIEW_BOTTOM)
        return;

    int mwidth = g_memoryBuffer->GetWidth();
    int swidth = gpWindowManager->m_screenBitmap->GetWidth();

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
        gpWindowManager->m_screenBitmap->GetMap(screenX, screenY);
    unsigned short* sourceBufferLineStart = g_memoryBuffer->GetMap(0, 0);

    for (int y = 0; y < g_viewWorldScale; ++y) {
        if (destY + y < ADVENTURE_VIEW_TOP || destY + y >= ADVENTURE_VIEW_BOTTOM)
            continue;

        unsigned short* screenBuffer = screenBufferLineStart;
        for (int x = 0; x < g_viewWorldScale; ++x) {
            if (destX + x >= ADVENTURE_VIEW_LEFT
                && destX + x < ADVENTURE_VIEW_RIGHT) {
                unsigned short* sourcePixel =
                    sourceBufferLineStart + g_scaleLine[x];
                if (*sourcePixel)
                    *screenBuffer = *sourcePixel;
                ++screenBuffer;
            }
        }
        // The retained call in the river/road expansions precedes the
        // row-offset calculation; keep that evaluation order explicit.
        sourceBufferLineStart = g_memoryBuffer->GetMap(0, 0);
        sourceBufferLineStart += mwidth * g_scaleLine[y];
        screenBufferLineStart += swidth;
    }
}

// E:\gamedcs\viewwrld.cpp:226
// This is the caller-facing half of the same source boundary; inlined into
// VWDrawAdvObj, including the nested clipped helper above.
// vwDrawRoad's residual (99.54%) is this row-offset product's operand
// registers; swapping the factors here is byte-flat in every expansion.
DC_ADDRESS(0x196a18, 0x100)
inline void vwScaleToScreenBuffer(int destX, int destY)
{
    if (destX < ADVENTURE_VIEW_LEFT
        || destX + g_viewWorldScale >= ADVENTURE_VIEW_RIGHT
        || destY < ADVENTURE_VIEW_TOP
        || destY + g_viewWorldScale >= ADVENTURE_VIEW_BOTTOM) {
        vwClipScaleToScreenBuffer(destX, destY);
        return;
    }

    int mwidth = g_memoryBuffer->GetWidth();
    int swidth = gpWindowManager->m_screenBitmap->GetWidth();
    unsigned short* screenBufferLineStart =
        gpWindowManager->m_screenBitmap->GetMap(destX, destY);
    unsigned short* sourceBufferLineStart = g_memoryBuffer->GetMap(0, 0);

    for (int y = 0; y < g_viewWorldScale; ++y) {
        unsigned short* screenBuffer = screenBufferLineStart;
        for (int x = 0; x < g_viewWorldScale; ++x) {
            unsigned short* sourcePixel = sourceBufferLineStart + g_scaleLine[x];
            if (*sourcePixel)
                *screenBuffer = *sourcePixel;
            ++screenBuffer;
        }
        sourceBufferLineStart =
            g_memoryBuffer->GetMap(0, 0) + mwidth * g_scaleLine[y];
        screenBufferLineStart += swidth;
    }
}

// DC 0x19310a/0x193120 (and the shadow twin) compute the cell offsets as
// (3 - column - 1) * 32 and (2 - row - 1) * 32.
VA(0x005f7500, 0x3F7)
DC_ADDRESS(0x19308c, 0x34c)
MAC_ADDRESS(0x203150, 0x530)
void advManager::vwDrawHeroPart(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->getHero(heroParts.m_id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->getHeroBoat(currHero->id, true);
        NewmapCell* heroCell = getCell(currHero->getLocation());

        if (!heroCell->m_isBeachBorder) {
            m_boatFrothIcons[currBoat->m_type]->DrawHero(
                currHero->getStandSequence(),
                m_animCtr
                    % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                g_memoryBuffer, 0, 0,
                currHero->getHflip());
        }

        m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr % m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());

        m_boatIcons[currBoat->m_type]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr
                % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());
    } else {
        m_flagIcons[currHero->playerOwner]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr % m_flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());

        m_cursorIcons[currHero->hero_class]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr
                % m_cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());
    }
}

VA(0x005f7900, 0x3F7)
DC_ADDRESS(0x1933d8, 0x34c)
MAC_ADDRESS(0x203680, 0x530)
void advManager::vwDrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->getHero(heroParts.m_id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->getHeroBoat(currHero->id, true);
        NewmapCell* heroCell = getCell(currHero->getLocation());

        if (!heroCell->m_isBeachBorder) {
            m_boatFrothIcons[currBoat->m_type]->DrawHeroShadow(
                currHero->getStandSequence(),
                m_animCtr
                    % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                g_memoryBuffer, 0, 0,
                currHero->getHflip());
        }

        m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr % m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());

        m_boatIcons[currBoat->m_type]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr
                % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());
    } else {
        m_flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr % m_flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());

        m_cursorIcons[currHero->hero_class]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr
                % m_cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currHero->getHflip());
    }
}

VA(0x005f7d00, 0x1E1)
DC_ADDRESS(0x193724, 0x1a8)
MAC_ADDRESS(0x203bb0, 0x298)
void advManager::vwDrawBoatPart(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->getBoat(boatParts.m_id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    NewmapCell* boatCell = getCell(currBoat->getLocation());

    if (!boatCell->m_isBeachBorder) {
        m_boatFrothIcons[currBoat->m_type]->DrawHero(
            currBoat->getStandSequence(),
            m_animCtr
                % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currBoat->getHflip());
    }

    m_boatIcons[currBoat->m_type]->DrawHero(
        currBoat->getStandSequence(),
        m_animCtr % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        g_memoryBuffer, 0, 0,
        currBoat->getHflip());
}

VA(0x005f7ef0, 0x1E1)
DC_ADDRESS(0x1938cc, 0x1a8)
MAC_ADDRESS(0x203e48, 0x298)
void advManager::vwDrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->getBoat(boatParts.m_id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    NewmapCell* boatCell = getCell(currBoat->getLocation());

    if (!boatCell->m_isBeachBorder) {
        m_boatFrothIcons[currBoat->m_type]->DrawHeroShadow(
            currBoat->getStandSequence(),
            m_animCtr
                % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            g_memoryBuffer, 0, 0,
            currBoat->getHflip());
    }

    m_boatIcons[currBoat->m_type]->DrawHeroShadow(
        currBoat->getStandSequence(),
        m_animCtr % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        g_memoryBuffer, 0, 0,
        currBoat->getHflip());
}

VA(0x005f80e0, 0x1F6)
DC_ADDRESS(0x193a74, 0x200)
MAC_ADDRESS(0x2040e0, 0x27c)
void advManager::vwDrawSymbols(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    if (!thisCell->m_isTrigger)
        return;

    unsigned char explored =
        (getMapExtra(srcX, srcY, z) & g_mapVisibilityBit) != 0;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    switch (thisCell->m_type) {
    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        if (g_viewArtifacts || explored)
            vwDrawSprite(g_csVwIcons, thisCell, 2, baseX, baseY + 8, z);
        break;
    case HERO:
    case RANDOM_HERO:
        if (g_viewHeroes || explored)
            vwDrawSprite(g_csVwIcons, thisCell, 1, baseX, baseY + 8, z);
        break;
    case MINE:
        if (g_viewMines || explored)
            vwDrawSprite(g_csVwIcons, thisCell, thisCell->m_objectIndex + 5,
                         baseX, baseY + 8, z);
        break;
    case RANDOM_RESOURCE:
    case RESOURCE:
        if (g_viewResources || explored)
            vwDrawSprite(g_csVwIcons, thisCell, thisCell->m_objectIndex + 12,
                         baseX, baseY + 8, z);
        break;
    case RANDOM_TOWN:
    case TOWN:
        if (g_viewTowns || explored)
            vwDrawSprite(g_csVwIcons, thisCell, 0, baseX, baseY + 8, z);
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
void advManager::vwDrawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    // Retail, Dreamcast and Mac all keep the raw mask (no 0/1 normalization).
    // The masked bits are a second local: Dreamcast lines 586 and 588 leave
    // 1 << pos in r13, which dies at once, and the masked value in r8, which
    // every later test reads; retail likewise keeps the bit in edi and
    // stores `and eax, edi` to a separate home. Its name is not recorded
    // (register locals are absent from CodeView); `explored` is the
    // project's. One reassigned playerBit measured 96.50%.
    int explored = getMapExtra(srcX, srcY, z) & playerBit;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW,
        baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero =
        scanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        scanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    memset(g_memoryBuffer->GetMap(0, 0), 0,
           g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());
    int drewSomething = 0;

    if (thisCell->m_objects.size() > 0) {
        for (unsigned row = 0; row < 6; ++row) {
            for (int numObj = 0; numObj < thisCell->m_objects.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell =
                    &thisCell->m_objects[numObj];
                // DC 614 opens the layer test's arm and 667 closes eleven
                // scopes: the object body nests under the matching-layer
                // test (a layer `continue` scores 98.62%).
                if (objCell->m_layer == row) {
                    CObjectType* objType =
                        &m_fullMap->m_objectTypes[
                            m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
                    CSprite* sprPtr = m_fullMap->m_sprites[
                        m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
                    // Dreamcast line 620 performs this third CObject lookup as a
                    // standalone source statement. Its value is optimized out of
                    // Complete, but the statement is part of the original shape.
                    unsigned short objectTypeIndex =
                        m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex;

                    if (!explored
                        && (!g_vwTerrains
                            || !akAdvObjectTypeTraits[objType->m_objectType].m_isDecoration))
                        continue;

                    if (!objType->m_drawCells[
                            CObjectType::_getBitPos(objCell->m_cellX,
                                                    objCell->m_cellY)]
                        || objType->m_isUnderlay)
                        continue;

                    drewSomething = 1;
                    if (hasFlag(objType->m_objectType)) {
                        int triggerX;
                        int triggerY;
                        m_fullMap->m_objects[objCell->m_objectIndex].findTrigger(
                            triggerX, triggerY);
                        int owner = getFlaggedObjectOwner(
                            getCell(type_point(triggerX, triggerY, z)));

                        sprPtr->DrawAdvObjWithFlag(
                            (m_animCtr
                             + m_fullMap->m_objects[objCell->m_objectIndex]
                                   .m_animationOffset)
                                % sprPtr->GetNumFrames(0),
                            (objType->m_width - objCell->m_cellX - 1) * 32,
                            (objType->m_height - objCell->m_cellY - 1) * 32,
                            32, 32, g_memoryBuffer, 0, 0,
                            g_systemPalette->Palette[64 + owner], false);
                    } else {
                        sprPtr->DrawAdvObj(
                            (m_animCtr
                             + m_fullMap->m_objects[objCell->m_objectIndex]
                                   .m_animationOffset)
                                % sprPtr->GetNumFrames(0),
                            (objType->m_width - objCell->m_cellX - 1) * 32,
                            (objType->m_height - objCell->m_cellY - 1) * 32,
                            32, 32, g_memoryBuffer, 0, 0, false);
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
                    if (heroParts[part].m_isValid) {
                        drewSomething = 1;
                        vwDrawHeroPart(part, heroParts[part], baseX, baseY,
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
                    if (boatParts[boatPart].m_isValid) {
                        drewSomething = 1;
                        vwDrawBoatPart(boatPart, boatParts[boatPart], baseX, baseY,
                                       0, 0, 32, 32);
                    }
                }
            }

            // DC 723..746 and Mac 0x204974..0x204a4c test both cursor rows
            // and each column independently, not as else-if chains.
            if (row == OBJECT_DRAW_LAYER_HERO_BACK
                && destY == CURSOR_DEST_Y0
                && this->m_drawCursor && !::gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    this->drawCursor(0, 0);
                if (destX == CURSOR_DEST_X1)
                    this->drawCursor(1, 0);
                if (destX == CURSOR_DEST_X2)
                    this->drawCursor(2, 0);
            }
            if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                && destY == CURSOR_DEST_Y1
                && this->m_drawCursor && !::gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    this->drawCursor(0, 1);
                if (destX == CURSOR_DEST_X1)
                    this->drawCursor(1, 1);
                if (destX == CURSOR_DEST_X2)
                    this->drawCursor(2, 1);
            }
        }
    } else {
        if (foundHero && explored) {
            int fallbackHeroPart;
            for (fallbackHeroPart = 0; fallbackHeroPart <= 5;
                 ++fallbackHeroPart) {
                if (heroParts[fallbackHeroPart].m_isValid) {
                    drewSomething = 1;
                    vwDrawHeroPart(fallbackHeroPart,
                                   heroParts[fallbackHeroPart],
                                   baseX, baseY, 0, 0, 32, 32);
                }
            }
        }

        if (foundBoat && explored) {
            int fallbackBoatPart;
            for (fallbackBoatPart = 0; fallbackBoatPart <= 5;
                 ++fallbackBoatPart) {
                if (boatParts[fallbackBoatPart].m_isValid) {
                    drewSomething = 1;
                    vwDrawBoatPart(fallbackBoatPart,
                                   boatParts[fallbackBoatPart],
                                   baseX, baseY, 0, 0, 32, 32);
                }
            }
        }

        if (destY == CURSOR_DEST_Y0 && this->m_drawCursor && explored) {
            if (destX == CURSOR_DEST_X0)
                this->drawCursor(0, 0);
            if (destX == CURSOR_DEST_X1)
                this->drawCursor(1, 0);
            if (destX == CURSOR_DEST_X2)
                this->drawCursor(2, 0);
        }
        if (destY == CURSOR_DEST_Y1 && this->m_drawCursor && explored) {
            if (destX == CURSOR_DEST_X0)
                this->drawCursor(0, 1);
            if (destX == CURSOR_DEST_X1)
                this->drawCursor(1, 1);
            if (destX == CURSOR_DEST_X2)
                this->drawCursor(2, 1);
        }
    }

    if (drewSomething)
        vwScaleToScreenBuffer(baseX, baseY + 8);
}

// E:\gamedcs\viewwrld.cpp:822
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
// calls getLocalPlayerGamePos before getMapExtra; CodeWarrior evaluates the
// joined `(1 << pos) & getMapExtra(...)` the other way round, so the mask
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
// vwDrawShroud to 89.19%, but drops kb::oldmain 88.59 -> 87.95 and five exact
// winmgr/smackmgr/customcampaign bodies, which retail keeps calling it.
// Mac 0x205020 clears the scratch buffer through bzero, so the clear is
// ZeroMemory as in vwDrawShroud (Windows-flat, 87.65%).
// 2026-11-29 solver: besides GetMap's own cost, only root cb 990..2097
// (ours 949), a GetNumFrames or DrawAdvObjShadow site removal (DC 0x194656
// and 0x1946aa call both here) or a lighter scale/clip body fits; Dreamcast
// also calls both TDrawParts array constructors (0x1944a4/0x1944b2).
VA(0x005f8be0, 0x636)
DC_ADDRESS(0x1943ec, 0x462)
MAC_ADDRESS(0x204ea0, 0x5e4)  // exhaustive dc-order-map + VWCompleteDraw call order (5th layer)
void advManager::vwDrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    int explored = getMapExtra(srcX, srcY, z) & playerBit;

    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH,
        baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero =
        scanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        scanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    int drewSomething = 0;
    ZeroMemory(g_memoryBuffer->GetMap(0, 0),
               g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

    for (int numObj = 0; numObj < thisCell->m_objects.size(); ++numObj) {
        NewmapCell::TObjectCell* objCell = &thisCell->m_objects[numObj];

        CObjectType* objType =
            &m_fullMap->m_objectTypes[
                m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
        CSprite* sprPtr = m_fullMap->m_sprites[
            m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];

        if (!explored
            && (!g_vwTerrains
                || !akAdvObjectTypeTraits[objType->m_objectType].m_isDecoration))
            continue;

        if (!objType->m_shadowCells[
                CObjectType::_getBitPos(objCell->m_cellX, objCell->m_cellY)]
            || objType->m_isUnderlay)
            continue;

        drewSomething = 1;
        sprPtr->DrawAdvObjShadow(
            (m_animCtr
             + m_fullMap->m_objects[objCell->m_objectIndex].m_animationOffset)
                % sprPtr->GetNumFrames(0),
            (objType->m_width - objCell->m_cellX - 1) * 32,
            (objType->m_height - objCell->m_cellY - 1) * 32,
            32, 32, g_memoryBuffer, 0, 0, false);
    }

    // DC 874..895 and Mac 0x2051d4..0x205298 test both cursor rows and each
    // column independently, not as else-if chains.
    if (destY == CURSOR_DEST_Y0 && m_drawCursor && explored) {
        if (destX == CURSOR_DEST_X0)
            drawCursorShadow(0, 0);
        if (destX == CURSOR_DEST_X1)
            drawCursorShadow(1, 0);
        if (destX == CURSOR_DEST_X2)
            drawCursorShadow(2, 0);
    }
    if (destY == CURSOR_DEST_Y1 && m_drawCursor && explored) {
        if (destX == CURSOR_DEST_X0)
            drawCursorShadow(0, 1);
        if (destX == CURSOR_DEST_X1)
            drawCursorShadow(1, 1);
        if (destX == CURSOR_DEST_X2)
            drawCursorShadow(2, 1);
    }

    if (foundHero && explored) {
        for (int part = 0; part <= 5; ++part) {
            if (heroParts[part].m_isValid) {
                drewSomething = 1;
                vwDrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                     0, 0, 32, 32);
            }
        }
    }

    if (foundBoat && explored) {
        for (int boatPart = 0; boatPart <= 5; ++boatPart) {
            if (boatParts[boatPart].m_isValid) {
                drewSomething = 1;
                vwDrawBoatPartShadow(boatPart, boatParts[boatPart],
                                     baseX, baseY, 0, 0, 32, 32);
            }
        }
    }

    if (drewSomething)
        vwScaleToScreenBuffer(baseX, baseY + 8);
}

// E:\gamedcs\viewwrld.cpp:946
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
void advManager::vwDrawRiver(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    if (!(playerBit & getMapExtra(srcX, srcY, z)) && !g_vwTerrains)
        return;

    if (!thisCell->m_riverSet)
        return;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    memset(g_memoryBuffer->GetMap(0, 0), 0,
           g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

    m_riverTileset[thisCell->m_riverSet]->DrawTile(
        thisCell->m_riverIndex, 0, 0, 32, 32, g_memoryBuffer, 0, 0,
        thisCell->m_riverFlippedHorizontal,
        thisCell->m_riverFlippedVertical);

    vwScaleToScreenBuffer(baseX, baseY + 8);
}

// E:\gamedcs\viewwrld.cpp:985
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
// 965..967), where the full-size drawRoad adjusts tileh; a dead tileh
// adjustment there, with one to four dead tile locals, is byte-flat.
VA(0x005f95b0, 0x38B)
DC_ADDRESS(0x1949cc, 0x17c)
MAC_ADDRESS(0x205750, 0x2cc)  // exhaustive dc-order-map + VWCompleteDraw call order (3rd layer)
void advManager::vwDrawRoad(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    if (!(playerBit & getMapExtra(srcX, srcY, z)) && !g_vwTerrains)
        return;

    if (!thisCell->m_roadSet)
        return;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    memset(g_memoryBuffer->GetMap(0, 0), 0,
           g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

    m_roadTileset[thisCell->m_roadSet]->DrawTile(
        thisCell->m_roadIndex, 0, 0, 32, 32, g_memoryBuffer, 0, 0,
        thisCell->m_roadFlippedHorizontal,
        thisCell->m_roadFlippedVertical);

    vwScaleToScreenBuffer(baseX, baseY + 8);
}

// E:\gamedcs\viewwrld.cpp:1026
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
void advManager::vwDrawShroud(int srcX, int srcY, int z, int destX, int destY)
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
        if (!g_completeDrawAllCells) {
            return;
        }
    }

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    if (!(playerBit & getMapExtra(srcX, srcY, z))) {
        if (!g_vwTerrains) {
            return;
        }
    }

    int lookup = 0;
    bool hflip = false;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    unsigned char drawShroud;

    if (!g_completeDrawAllCells
        && ((getMapExtra(srcX, srcY, z) & g_mapVisibilityBit)
            || gbDrawingPuzzle)) {
        drawShroud = false;
    } else {
        drawShroud = true;
        if (g_completeDrawAllCells) {
            lookup = 0;
        } else {
            lookup = getCloudLookup(srcX, srcY, z);
        }
        if (!lookup) {
            ZeroMemory(g_memoryBuffer->GetMap(0, 0),
                   g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());
            m_starTileset->DrawShroudTile(
                ((srcX * 85 ^ srcY * 85) / 64) & 3, 0, 0, 32, 32, g_memoryBuffer,
                0, 0, false, false);
            vwScaleToScreenBuffer(baseX, baseY + 8);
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

    ZeroMemory(g_memoryBuffer->GetMap(0, 0),
           g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());
    m_cloudIcons->DrawShroudTile(
        lookup - 1, 0, 0, 32, 32, g_memoryBuffer, 0, 0, hflip, false);
    vwScaleToScreenBuffer(baseX, baseY + 8);
}

VA(0x005f9d90, 0x13C)
MAC_ADDRESS(0x204d18, 0x188)
void vwClipScaleToScreenBuffer(int destX, int destY);

VA(0x005f9ed0, 0x310)
DC_ADDRESS(0x194dcc, 0x1e2)
MAC_ADDRESS(0x205ef8, 0x370)
void advManager::vwDrawUnderlay(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    if (!(playerBit & getMapExtra(srcX, srcY, z)) && !g_vwTerrains)
        return;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    memset(g_memoryBuffer->GetMap(0, 0), 0,
           g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

    int drewSomething = 0;

    if (thisCell->m_objects.size() > 0) {
        for (int numObj = 0; numObj < thisCell->m_objects.size(); ++numObj) {
            NewmapCell::TObjectCell* objCell = &thisCell->m_objects[numObj];

            CObjectType* objType =
                &m_fullMap->m_objectTypes[
                    m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
            CSprite* sprPtr = m_fullMap->m_sprites[
                m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];

            if (objType->m_isUnderlay) {
                drewSomething = 1;

                sprPtr->DrawAdvObj(
                    (m_animCtr
                     + m_fullMap->m_objects[objCell->m_objectIndex]
                           .m_animationOffset)
                        % sprPtr->GetNumFrames(0),
                    (objType->m_width - objCell->m_cellX - 1) * 32,
                    (objType->m_height - objCell->m_cellY - 1) * 32,
                    32, 32, g_memoryBuffer, 0, 0, false);
            }
        }
    }

    if (drewSomething)
        vwScaleToScreenBuffer(baseX, baseY + 8);
}

VA(0x005fa1e0, 0x41F)
DC_ADDRESS(0x194fb0, 0x308)
MAC_ADDRESS(0x206268, 0x574)
void advManager::vwDrawGround(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->getLocalPlayerGamePos();

    if (!(playerBit & getMapExtra(srcX, srcY, z)) && !g_vwTerrains)
        return;

    int baseX = destX * g_viewWorldScale + g_vwCenterOffsetW;
    int baseY = destY * g_viewWorldScale + g_vwCenterOffsetH;

    // Original quirk: the guard above already returned for every cell
    // outside the map, so this border arm never runs (and its last test
    // bounds srcX by MAP_HEIGHT).
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || srcY >= MAP_HEIGHT) {
        int frame = -1;
        if (srcX == -1) {
            if (srcY == -1)
                frame = 16;
            else if (srcY == MAP_HEIGHT)
                frame = 19;
            else if (srcY >= 0 && srcY < MAP_HEIGHT)
                frame = 32 + (srcY & 3);
        } else if (srcX == MAP_WIDTH) {
            if (srcY == -1)
                frame = 17;
            else if (srcY == MAP_HEIGHT)
                frame = 18;
            else if (srcY >= 0 && srcY < MAP_HEIGHT)
                frame = 24 + (srcY & 3);
        } else if (srcY == -1) {
            if (srcX >= 0 && srcX < MAP_WIDTH)
                frame = 20 + (srcX & 3);
        } else if (srcY == MAP_HEIGHT) {
            if (srcX >= 0 && srcX < MAP_HEIGHT)
                frame = 28 + (srcX & 3);
        }

        if (frame == -1)
            frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);

        memset(g_memoryBuffer->GetMap(0, 0), 0,
               g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

        m_borderTileset->DrawTile(
            frame, 0, 0, 32, 32, g_memoryBuffer, 0, 0, false, false);

        vwScaleToScreenBuffer(baseX, baseY + 8);
    } else {
        memset(g_memoryBuffer->GetMap(0, 0), 0,
               g_memoryBuffer->GetHeight() * g_memoryBuffer->GetPitch());

        m_groundTileset[thisCell->m_groundSet]->DrawTile(
            thisCell->m_groundIndex, 0, 0, 32, 32, g_memoryBuffer, 0, 0,
            thisCell->m_flags0011 & 1,
            (thisCell->m_flags0011 >> 1) & 1);

        vwScaleToScreenBuffer(baseX, baseY + 8);
    }
}

// E:\gamedcs\viewwrld.cpp:1307
// The shared source shape is Dreamcast's 41-line constructor dossier: popup
// base, explicit window bounds, vector reserve, ordered widget construction,
// AddWidget/MemError sweep, and the final MESSAGE_WIDGET broadcast. Complete
// expands the five icon rows to nineteen, the five text rows to fourteen,
// and adds the two address-taken surface/underground controls;
// sizeof(*this) is 0x78.
VA(0x005fa600, 0x1726)
DC_ADDRESS(0x1952b8, 0x80c)
MAC_ADDRESS(0x2067dc, 0x2594)  // caller stack extent + vtable 0x643c54
TViewWorldWindow::TViewWorldWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    ResourceManager::del_Spr_from_Cache();
    m_x = 0;
    m_y = 0;
    m_width = WINDOW_SCREEN_WIDTH;
    m_height = WINDOW_SCREEN_HEIGHT;

    m_widgets.reserve(NWIDGETS);

    m_widgets.push_back(new bitmapBorder(
        607, 195, 190, 381, 14, "VWorld.pcx", 0x800));
    m_widgets.push_back(new border(630, 26, 144, 144, RADAR_ID, 1));
    m_widgets.push_back(new textWidget(
        608, 194, 188, 49, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD), "bigfont.fnt",
        font::HEADING, 15, font::CENTER_JUSTIFIED, 0, 8));

    int firstFrame = gpGame->getLocalPlayerGamePos() * 19;
    m_widgets.push_back(new iconWidget(
        612, 254, 32, 32, 21, "VWsymbol.def", firstFrame, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 274, 32, 32, 21, "VWsymbol.def", firstFrame + 1, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 294, 32, 32, 21, "VWsymbol.def", firstFrame + 2, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 314, 32, 32, 21, "VWsymbol.def", firstFrame + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 334, 32, 32, 21, "VWsymbol.def", firstFrame + 4, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 378, 32, 32, 21, "VWsymbol.def", firstFrame + 5, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 398, 32, 32, 21, "VWsymbol.def", firstFrame + 6, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 418, 32, 32, 21, "VWsymbol.def", firstFrame + 7, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 438, 32, 32, 21, "VWsymbol.def", firstFrame + 8, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 458, 32, 32, 21, "VWsymbol.def", firstFrame + 9, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 478, 32, 32, 21, "VWsymbol.def", firstFrame + 10, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        612, 498, 32, 32, 21, "VWsymbol.def", firstFrame + 11, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 378, 32, 32, 21, "VWsymbol.def", firstFrame + 12, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 398, 32, 32, 21, "VWsymbol.def", firstFrame + 13, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 418, 32, 32, 21, "VWsymbol.def", firstFrame + 14, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 438, 32, 32, 21, "VWsymbol.def", firstFrame + 15, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 458, 32, 32, 21, "VWsymbol.def", firstFrame + 16, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 478, 32, 32, 21, "VWsymbol.def", firstFrame + 17, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        761, 498, 32, 32, 21, "VWsymbol.def", firstFrame + 18, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(
        650, 260, 130, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_TOWN), "Calli10R.fnt",
        font::PRIMARY, 0, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        650, 280, 130, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_HERO), "Calli10R.fnt",
        font::PRIMARY, 1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        650, 300, 130, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_ARTIFACT), "Calli10R.fnt",
        font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        650, 320, 130, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_TELEPORTER), "Calli10R.fnt",
        font::PRIMARY, 3, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        650, 340, 130, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_GATE), "Calli10R.fnt",
        font::PRIMARY, 4, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        614, 368, 60, 18, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_MINE), "Calli10R.fnt",
        font::PRIMARY, 12, font::LEFT_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        722, 368, 70, 18, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_RESOURCE), "Calli10R.fnt",
        font::PRIMARY, 13, font::RIGHT_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 384, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_WOOD), "Calli10R.fnt",
        font::PRIMARY, 6,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 404, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_MERCURY), "Calli10R.fnt",
        font::PRIMARY, 7,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 424, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_ORE), "Calli10R.fnt",
        font::PRIMARY, 8,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 444, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_SULFUR), "Calli10R.fnt",
        font::PRIMARY, 9,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 464, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_CRYSTAL), "Calli10R.fnt",
        font::PRIMARY, 10,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 484, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_GEMS), "Calli10R.fnt",
        font::PRIMARY, 11,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        648, 504, 120, 20, g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_GOLD), "Calli10R.fnt",
        font::PRIMARY, 5,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(
        608, 218, 60, 32, MAGNIFY_FAR_ID, "VWMag1.def", 0, 1, false, 2, 2));
    m_widgets.push_back(new button(
        671, 218, 60, 32, MAGNIFY_MID_ID, "VWMag2.def", 0, 1, false, 3, 2));
    m_widgets.push_back(new button(
        735, 218, 60, 32, MAGNIFY_FULL_ID, "VWMag4.def", 0, 1, false, 5, 2));

    m_widgets.push_back(new bitmapBorder(
        611, 537, 68, 34, -1, "box66x32.pcx", 0x800));
    // Dreamcast 0x1952b8 proves the ordered widget append family; Complete
    // adds this puzzle row.
    m_widgets.push_back(new button(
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
    m_widgets.push_back(m_undergroundButton);
    m_widgets.push_back(m_surfaceButton);

    // DC lines 1370 and 1373 prove these are push_back calls too.
    m_widgets.push_back(new bitmapBorder(
        725, 537, 68, 34, -1, "box66x32.pcx", 0x800));
    button* ok = new button(
        726, 538, 66, 32, DIALOG_RETURN_OK, "iOkay32.def", 0, 1, false,
        KEYCODE_ESCAPE, 2);
    ok->setHotkey(KEYCODE_ENTER);
    m_widgets.push_back(ok);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }

    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeY = MAGNIFY_MID_ID;
    msg.m_codeX = widget::WIDGET_SET_STATUS;
    msg.m_extra = widget::WIDGET_HIGHLIGHTED;
    broadcastMessage(msg);

    m_undergroundButton->sendMessage(
        widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
        gpGame->getLocalPlayerGamePos());
    m_surfaceButton->sendMessage(
        widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
        gpGame->getLocalPlayerGamePos());

    if (m_origin.m_z == 1 || gpGame->getNumMapLevels() == 1)
        m_undergroundButton->hide();
    if (m_origin.m_z == 0)
        m_surfaceButton->hide();
}

VA_COMPGEN(0x005fbd30, 0x21, SCALAR_DELETING_DTOR, TViewWorldWindow)

VA(0x005fbd60, 0x86)
DC_ADDRESS(0x195ac4, 0x84)
MAC_ADDRESS(0x208d70, 0xe8)
TViewWorldWindow::~TViewWorldWindow()
{
    delete g_memoryBuffer;
    ResourceManager::Dispose(g_csVwIcons);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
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
    if (msg.m_codeX != widget::WIDGET_DESELECT
        || (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT))
        return 0;
    TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.m_window);
    window->m_origin.m_z = 0;
    window->m_surfaceButton->hide();
    window->m_undergroundButton->show();
    window->m_undergroundButton->draw();
    window->drawWindow();
    gpAdvManager->updateRadar(window->m_origin, true, true, g_viewMines, g_viewHeroes,
                              g_viewTowns);
    gpWindowManager->updateScreen();
    return 1;
}

// Complete-only address-taken callback for the iAm010 underground button;
// the body sets origin.z and redraws the map.
VA(0x005fbec0, 0xD0)
MAC_ADDRESS(0x208f3c, 0xe4)
int viewWorldUndergroundHandler(message& msg)
{
    if (msg.m_codeX != widget::WIDGET_DESELECT
        || (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT))
        return 0;
    TViewWorldWindow* window = static_cast<TViewWorldWindow*>(msg.m_window);
    window->m_origin.m_z = 1;
    window->m_surfaceButton->show();
    window->m_undergroundButton->hide();
    window->m_surfaceButton->draw();
    window->drawWindow();
    gpAdvManager->updateRadar(window->m_origin, true, true, g_viewMines, g_viewHeroes,
                              g_viewTowns);
    gpWindowManager->updateScreen();
    return 1;
}

VA(0x005fbf90, 0x2A3)
DC_ADDRESS(0x195b48, 0x1e6)
MAC_ADDRESS(0x209020, 0x27c)
void advManager::viewWorld(int whatToDraw, TSkillMastery level)
{
    g_inViewWorld = 1;
    g_viewArtifacts = false;
    g_viewTowns = false;
    g_viewHeroes = false;
    g_viewResources = false;
    g_vwTerrains = false;
    g_viewMines = false;

    switch (whatToDraw) {
    case SPELL_VIEW_EARTH:
        switch (level) {
        case eMasteryAdvanced:
            g_viewMines = true;
            g_viewResources = true;
            break;
        case eMasteryExpert:
            g_vwTerrains = true;
            g_viewMines = true;
            g_viewResources = true;
            break;
        default:
            g_viewResources = true;
            break;
        }
        break;
    case SPELL_VIEW_AIR:
        switch (level) {
        case eMasteryAdvanced:
            g_viewHeroes = true;
            g_viewArtifacts = true;
            break;
        case eMasteryExpert:
            g_viewTowns = true;
            g_viewHeroes = true;
            g_viewArtifacts = true;
            break;
        default:
            g_viewArtifacts = true;
            break;
        }
        break;
    }

    g_viewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
    g_viewWorldScale = 11;
    g_csVwIcons = ResourceManager::GetSprite("VWsymbol.def");
    g_memoryBuffer = new Bitmap16Bit(64, 64);
    gpAdvManager->demobilizeCurrHero(false, true);
    gpWindowManager->m_colorCyclingOn = 0;
    giCycleType = 2;
    {
        TViewWorldWindow viewWorldWindow;
        type_point mapCenter = getMapCenter();

        viewWorldWindow.init(mapCenter, false);
        viewWorldWindow.drawWindow();
        gpWindowManager->m_colorCyclingOn = 1;
        viewWorldWindow.doModal(false);
    }
    g_inViewWorld = 0;
    updateRadar(false, true, g_viewMines, g_viewHeroes, g_viewTowns);
    gpWindowManager->m_colorCyclingOn = 0;
    redrawAdvScreen(1, 0);
    giCycleType = 0;
    gpWindowManager->m_colorCyclingOn = 1;
}

// E:\gamedcs\viewwrld.cpp:1496
// Recentres the view-world map on new_center and repaints the radar.
// Every division by two is written `>> 1`. The scale table is the one call
// site of the file's `ftol`, and the two clamped extents are compared
// against MAP_WIDTH/MAP_HEIGHT for EQUALITY: a map that exactly fills the
// view keeps the origin at (0, 0, new_center.z) with no clamping at all.
// iSkipLevel is declared BELOW the two extent assignments.
VA(0x005fc240, 0x274)
DC_ADDRESS(0x195d30, 0x2ca)
MAC_ADDRESS(0x20929c, 0x514)  // anchor-caller ViewWorld, anchor-callee UpdateRadar
// Original init@TViewWorldWindow@@QAAXUtype_point@@_N@Z proves bool updateFlag.
void TViewWorldWindow::init(type_point newCenter, bool updateFlag)
{
    int i;

    m_viewableWidth = 608 / g_viewWorldScale;
    m_viewableHeight = 544 / g_viewWorldScale;
    float skipLevel = 32.0f / g_viewWorldScaleFloat;
    for (i = 0; i < g_viewWorldScale; i++)
        g_scaleLine[i] = ftol(static_cast<float>(i) * skipLevel);

    if (m_viewableWidth > MAP_WIDTH)
        m_viewableWidth = MAP_WIDTH;
    if (m_viewableHeight > MAP_HEIGHT)
        m_viewableHeight = MAP_HEIGHT;
    g_viewHalfWidth = m_viewableWidth >> 1;
    g_viewHalfHeight = m_viewableHeight >> 1;

    m_origin.m_y = 0;
    m_origin.m_x = 0;
    m_origin.m_z = newCenter.m_z;
    if (m_viewableWidth != MAP_WIDTH) {
        m_origin.m_x = newCenter.m_x - (m_viewableWidth >> 1);
        if (m_origin.m_x < 0)
            m_origin.m_x = 0;
        if (m_origin.m_x + m_viewableWidth >= MAP_WIDTH)
            m_origin.m_x = MAP_WIDTH - m_viewableWidth;
    }
    if (m_viewableHeight != MAP_HEIGHT) {
        m_origin.m_y = newCenter.m_y - (m_viewableHeight >> 1);
        if (m_origin.m_y < 0)
            m_origin.m_y = 0;
        if (m_origin.m_y + m_viewableHeight >= MAP_HEIGHT)
            m_origin.m_y = MAP_HEIGHT - m_viewableHeight;
    }

    g_vwCenterOffsetW = (608 - m_viewableWidth * g_viewWorldScale) >> 1;
    g_vwCenterOffsetH = (544 - m_viewableHeight * g_viewWorldScale) >> 1;
    gpMouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpAdvManager->updateRadar(m_origin, updateFlag, true, g_viewMines, g_viewHeroes,
                              g_viewTowns);
    if (gpGame->getNumMapLevels() > 1) {
        if (m_origin.m_z == 1) {
            m_undergroundButton->hide();
            m_surfaceButton->show();
        } else {
            m_surfaceButton->hide();
            m_undergroundButton->show();
        }
    }
}

// E:\gamedcs\viewwrld.cpp:1549. This ordinary method's only source
// operation is the five-argument adventure repaint; the Mac build retains
// six calls across the level callbacks, viewWorld, updateViewWorld,
// updateRadar and the puzzle path in the window handler.
DC_ADDRESS(0x195ffc, 0x42)
MAC_ADDRESS(0x2097b0, 0x58)
void TViewWorldWindow::drawWindow()
{
    gpAdvManager->vwCompleteDraw(m_origin.m_x, m_origin.m_y, m_origin.m_z,
                                m_viewableWidth, m_viewableHeight);
}

VA(0x005fc4c0, 0x2E0)
DC_ADDRESS(0x196040, 0x1e8)
MAC_ADDRESS(0x209808, 0x2b8)
void advManager::vwCompleteDraw(int startX, int startY, int z, int drawwidth,
                                int drawheight)
{
    int row;
    int col;

    gpWindowManager->m_screenBitmap->FillRect(8, 8, 592, 544, 0);
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawGround(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawRiver(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawRoad(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawUnderlay(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawAdvObjShadow(startX + col, startY + row, z, col, row);
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawAdvObj(startX + col, startY + row, z, col, row);
    }
    if (!g_vwTerrains) {
        for (row = -1; row <= drawheight; row++) {
            for (col = -1; col <= drawwidth; col++)
                vwDrawShroud(startX + col, startY + row, z, col, row);
        }
    }
    for (row = -1; row <= drawheight; row++) {
        for (col = -1; col <= drawwidth; col++)
            vwDrawSymbols(startX + col, startY + row, z, col, row);
    }
    drawAdventureMapGems();
}

VA(0x005fc7a0, 0x147)
DC_ADDRESS(0x196228, 0xd4)
MAC_ADDRESS(0x209ac0, 0x178)
// Original update_view_world@TViewWorldWindow@@AAAXAAUmessage@@@Z proves
// the private method's message reference; preserve that boundary in callers.
void TViewWorldWindow::updateViewWorld(message& msg)
{
    message msg2;
    int i;

    for (i = 0; i < 3; i++) {
        msg2.m_id = MESSAGE_WIDGET;
        msg2.m_codeY = i + MAGNIFY_FAR_ID;
        msg2.m_codeX = widget::WIDGET_CLEAR_STATUS;
        msg2.m_extra = widget::WIDGET_HIGHLIGHTED;
        broadcastMessage(msg2);
    }
    msg2.m_id = MESSAGE_WIDGET;
    msg2.m_codeY = msg.m_codeY;
    msg2.m_codeX = widget::WIDGET_SET_STATUS;
    msg2.m_extra = widget::WIDGET_HIGHLIGHTED;
    broadcastMessage(msg2);

    type_point center(m_origin.m_x + g_viewHalfWidth,
                      m_origin.m_y + g_viewHalfHeight, m_origin.m_z);

    init(center, true);
    drawWindow();
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    gpWindowManager->updateScreen();
}

VA(0x005fc8f0, 0x213)
DC_ADDRESS(0x1962fc, 0x1e0)
MAC_ADDRESS(0x209c38, 0x2a8)
void TViewWorldWindow::updateRadar(int mrx, int mry, float radarDivisor)
{
    const widget* radar = gpAdvManager->m_advWindow->m_radarWidget;
    int rx = radar->m_x;
    int ry = radar->m_y;
    int rw = radar->m_width;
    int rh = radar->m_height;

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

    m_origin.m_x = static_cast<int>((mrx - rx) / radarDivisor) - g_viewHalfWidth;
    m_origin.m_y = static_cast<int>((mry - ry) / radarDivisor) - g_viewHalfHeight;
    m_origin.m_x = max(static_cast<int>(m_origin.m_x), 0);
    m_origin.m_y = max(static_cast<int>(m_origin.m_y), 0);
    m_origin.m_x = min(static_cast<int>(m_origin.m_x),
                        MAP_WIDTH - m_viewableWidth);
    m_origin.m_y = min(static_cast<int>(m_origin.m_y),
                        MAP_HEIGHT - m_viewableHeight);

    gpAdvManager->updateRadar(m_origin, true, true, g_viewMines, g_viewHeroes,
                              g_viewTowns);
    drawWindow();
    gpWindowManager->updateScreen(8, 8, 592, 544);
}

// E:\gamedcs\viewwrld.cpp:1710
// The message-id test is an if-chain; the two codeX tests, the widget-id
// test and the map-dimension divisor are switches. The accept arm and the
// key arm share their last two statements.
// The radar drag is a pump: hold the button, keep the LAST mouse-move
// seen, and re-centre once per outer pass until the button comes up.
VA(0x005fcb10, 0x37F)
DC_ADDRESS(0x1964dc, 0x3f4)
MAC_ADDRESS(0x209ee0, 0x464)  // vtable slot 9 + anchor-callee update_view_world/update_radar
int TViewWorldWindow::windowHandler(message& msg)
{
    message rMsg;
    message rSaveMsg;
    type_point center;
    float radarDivisor;
    int handled;

    handled = CAdvPopup::windowHandler(msg);
    if (handled)
        return handled;

    if (!gpSoundManager->musicPlaying())
        gpSoundManager->switchAmbientMusic(
            giTerrainToMusicTrack[gpAdvManager->m_lastTerrain]);

    if (msg.m_id == MESSAGE_KEY_DOWN) {
        switch (msg.m_codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            gpWindowManager->m_dialogReturn = msg.m_codeY;
            msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
    } else if (msg.m_id == MESSAGE_WIDGET) {
        switch (msg.m_codeX) {
        case widget::WIDGET_SELECT:
            if (msg.m_codeY != RADAR_ID)
                break;
            if (m_viewableWidth == MAP_WIDTH && m_viewableHeight == MAP_HEIGHT)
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
            updateRadar(msg.m_mouseX, msg.m_mouseY, radarDivisor);
            do {
                process1WindowsMessage();
                rSaveMsg = rMsg = gpInputManager->getEvent();
                while (rMsg.m_id != MESSAGE_LEFT_BUTTON_UP
                       && rMsg.m_id != MESSAGE_NONE) {
                    if (rMsg.m_id == MESSAGE_MOUSE_MOVE)
                        rSaveMsg = rMsg;
                    process1WindowsMessage();
                    rMsg = gpInputManager->getEvent();
                }
                if (rSaveMsg.m_id == MESSAGE_MOUSE_MOVE)
                    updateRadar(rSaveMsg.m_codeX, rSaveMsg.m_codeY,
                                 radarDivisor);
            } while (rMsg.m_id != MESSAGE_LEFT_BUTTON_UP);
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case MAGNIFY_FAR_ID:
                g_viewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FAR;
                g_viewWorldScale = 7;
                updateViewWorld(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case MAGNIFY_MID_ID:
                g_viewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
                g_viewWorldScale = 11;
                updateViewWorld(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case MAGNIFY_FULL_ID:
                g_viewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_FULL;
                g_viewWorldScale = 16;
                updateViewWorld(msg);
                return MESSAGE_DISPATCH_CONSUME;
            case PUZZLE_ID:
                gpWindowManager->fadeScreen(1, 4, 0);
                gpAdvManager->viewPuzzle();
                gpWindowManager->fadeScreen(1, 4, 0);
                gpAdvManager->redrawAdvScreen(0, 0);
                drawWindow(false,
                    WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
                center = type_point(m_origin.m_x + g_viewHalfWidth,
                                    m_origin.m_y + g_viewHalfHeight, m_origin.m_z);
                init(center, false);
                drawWindow();
                gpWindowManager->updateScreen();
                return MESSAGE_DISPATCH_CONSUME;
            case ACCEPT_ID:
                gpWindowManager->m_dialogReturn = msg.m_codeY;
                msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;
        }
    }
    return MESSAGE_DISPATCH_CONSUME;
}
