#include <string.h>

#include "era.h"
#include "era_choices.h"
#include "era_landmarks.h"
#include "era_maps.h"
#include "era_sites.h"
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
#include "hdoptions.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// VWsymbol.def repeats the same strip for each player, then for neutral.
// The map and its legend use these offsets within a strip.
//
//   0       1      2         3          4       5..11    12..18
//   town    hero   artifact  teleporter gate    mines    resources
//                                               wood through gold
enum EViewWorldSymbol {
    VW_SYMBOL_TOWN = 0,
    VW_SYMBOL_HERO,
    VW_SYMBOL_ARTIFACT,
    VW_SYMBOL_TELEPORTER,
    VW_SYMBOL_GATE,
    VW_SYMBOL_MINE,
    VW_SYMBOL_RESOURCE = VW_SYMBOL_MINE + NUM_RESOURCES,
    VW_SYMBOLS_PER_PLAYER = VW_SYMBOL_RESOURCE + NUM_RESOURCES
};

float giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
i32 giViewWorldScale = static_cast<i32>(VIEW_WORLD_TILE_SCALE_MID);
bool iVWMines;
// Unused.
// Object colors come from the individual owners.
i32 iVWPlayerColor;
bool iVWTerrains;
bool iVWResources;
// Half the number of visible tiles at the current scale.
static i32 iVWCenterOffsetH;
static i32 iVWCenterOffsetW;
i32 scaleLine[ADV_TILE_SIZE];
bool iVWArtifacts;
// Unused.
// ViewWorld uses the spell level passed to it.
TSkillMastery eVWLevel;
bool iVWTowns;
// Pixel offsets that center the map inside the viewport.
i32 iVWXPixelOffset;
i32 iVWYPixelOffset;
CSprite* csVWIcons;
Bitmap16Bit* memoryBuffer;
bool iVWHeroes;
// Suppress adventure map redraws until the world view closes.
i32 gbInViewWorld = 0;

// Adding 1.5 * 2^52 rounds to an integer in the low word of the double.
static i32 ftol(double d)
{
    const u32 magic = 0x59c00000;
    d = *reinterpret_cast<const float*>(&magic) + d;
    return *reinterpret_cast<i32*>(&d);
}

// Clip the icon's source rectangle while keeping the original draw origin.
void VWDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, i32 frame, i32 x, i32 y, i32 z)
{
    i32 offset = (ADV_TILE_SIZE - giViewWorldScaleFloat) / 2.0f;
    i32 baseX = x - offset;
    i32 baseY = y - offset;

    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    i32 owner = NO_PLAYER;
    if (thisCell->type == HERO)
        owner = gpGame->GetHero(thisCell->GetHeroId())->playerOwner;
    else if (hasFlag(thisCell->type))
        owner = GetFlaggedObjectOwner(thisCell);

    if (owner >= 0)
        frame += owner * VW_SYMBOLS_PER_PLAYER;
    else
        frame += kNumPlayers * VW_SYMBOLS_PER_PLAYER;

    // Retail bug: the picture is cut at the edge of the view but drawn from
    // its uncut position, so symbols at the left and top edges are shifted.
    srcIcon->Draw(0, frame, tilex, tiley, tilew, tileh,
                  gpWindowManager->screenBitmap, x - offset, y - offset, false,
                  true);
}

// The rows of the two copies below are written once for both screen
// formats; a bitmap's rows lie a pitch apart, counted here in pixels.
template <class TPixel>
static void VWClipScaleRows(TPixel* screenBufferLineStart,
                            TPixel* sourceStart, i32 destX, i32 destY)
{
    i32 pos;
    TPixel* screenBuffer;
    TPixel* sourceBuffer;
    TPixel* sourcePixel;
    TPixel* sourceBufferLineStart = sourceStart;
    i32 Mwidth = memoryBuffer->GetPitch() / static_cast<i32>(sizeof(TPixel));
    i32 Swidth = gpWindowManager->screenBitmap->GetPitch()
        / static_cast<i32>(sizeof(TPixel));
    i32 y, x;

    for (y = 0; y < giViewWorldScale; ++y) {
        pos = destY + y;
        if (pos < ADVENTURE_VIEW_TOP || pos >= gScreen.mapViewBottom)
            continue;

        sourceBuffer = sourceBufferLineStart;
        screenBuffer = screenBufferLineStart;
        for (x = 0; x < giViewWorldScale; ++x) {
            pos = destX + x;
            if (pos >= ADVENTURE_VIEW_LEFT && pos < gScreen.mapViewRight) {
                sourcePixel = sourceBuffer + scaleLine[x];
                if (*sourcePixel)
                    *screenBuffer = *sourcePixel;
                ++screenBuffer;
            }
        }
        sourceBufferLineStart = sourceStart + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

template <class TPixel>
static void VWScaleRows(TPixel* screenBufferLineStart, TPixel* sourceStart)
{
    TPixel* screenBuffer;
    TPixel* sourceBuffer;
    TPixel* sourcePixel;
    TPixel* sourceBufferLineStart = sourceStart;
    i32 Mwidth = memoryBuffer->GetPitch() / static_cast<i32>(sizeof(TPixel));
    i32 Swidth = gpWindowManager->screenBitmap->GetPitch()
        / static_cast<i32>(sizeof(TPixel));
    i32 y, x;

    for (y = 0; y < giViewWorldScale; ++y) {
        sourceBuffer = sourceBufferLineStart;
        screenBuffer = screenBufferLineStart;
        for (x = 0; x < giViewWorldScale; ++x) {
            sourcePixel = sourceBuffer + scaleLine[x];
            if (*sourcePixel)
                *screenBuffer = *sourcePixel;
            ++screenBuffer;
        }
        sourceBufferLineStart = sourceStart + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

// Retail bug: Both loops select the next source row using the current
// index. At 16 pixels per tile, an unclipped tile samples like this.
//
//   Destination       0  1  2  3  ...  14 15
//   Source column     0  2  4  6  ...  28 30
//   Source row        0  0  2  4  ...  26 28
inline void VWClipScaleToScreenBuffer(i32 destX, i32 destY)
{
    i32 pos;

    pos = destX + giViewWorldScale;
    if (pos < ADVENTURE_VIEW_LEFT || destX >= gScreen.mapViewRight)
        return;
    pos = destY + giViewWorldScale;
    if (pos < ADVENTURE_VIEW_TOP || destY >= gScreen.mapViewBottom)
        return;

    i32 screenX = destX;
    i32 screenY = destY;
    if (screenX < ADVENTURE_VIEW_LEFT)
        screenX = ADVENTURE_VIEW_LEFT;
    else if (screenX > gScreen.mapViewRight)
        screenX = gScreen.mapViewRight;
    if (screenY < ADVENTURE_VIEW_TOP)
        screenY = ADVENTURE_VIEW_TOP;
    else if (screenY > gScreen.mapViewBottom)
        screenY = gScreen.mapViewBottom;

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    if (TrueColorScreen()) {
        VWClipScaleRows(screen->GetMap32(screenX, screenY),
                        memoryBuffer->GetMap32(), destX, destY);
    } else {
        VWClipScaleRows(screen->GetMap(screenX, screenY),
                        memoryBuffer->GetMap(), destX, destY);
    }
}

inline void VWScaleToScreenBuffer(i32 destX, i32 destY)
{
    if (destX < ADVENTURE_VIEW_LEFT
        || destX + giViewWorldScale >= gScreen.mapViewRight
        || destY < ADVENTURE_VIEW_TOP
        || destY + giViewWorldScale >= gScreen.mapViewBottom) {
        VWClipScaleToScreenBuffer(destX, destY);
        return;
    }

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    if (TrueColorScreen())
        VWScaleRows(screen->GetMap32(destX, destY), memoryBuffer->GetMap32());
    else
        VWScaleRows(screen->GetMap(destX, destY), memoryBuffer->GetMap());
}

// Hero and boat sprites span three columns and two rows.
void advManager::VWDrawHeroPart(i32 part, TDrawParts& heroParts, i32 baseX, i32 baseY, i32 tilex, i32 tiley, i32 tilew, i32 tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.GetHeroId());

    i32 heroCellX = part % HERO_BOAT_COLUMNS;
    i32 heroCellY = part / HERO_BOAT_COLUMNS;

    boat* currBoat = currHero->get_boat();
    if (currBoat) {
        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                HERO_BOAT_SOURCE_X(tilex, heroCellX),
                HERO_BOAT_SOURCE_Y(tiley, heroCellY),
                tilew, tileh,
                memoryBuffer, 0, 0,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    } else {
        flagIcons[currHero->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    }
}

void advManager::VWDrawHeroPartShadow(i32 part, TDrawParts& heroParts, i32 baseX, i32 baseY, i32 tilex, i32 tiley, i32 tilew, i32 tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.GetHeroId());

    i32 heroCellX = part % HERO_BOAT_COLUMNS;
    i32 heroCellY = part / HERO_BOAT_COLUMNS;

    boat* currBoat = currHero->get_boat();
    if (currBoat) {
        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHeroShadow(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                HERO_BOAT_SOURCE_X(tilex, heroCellX),
                HERO_BOAT_SOURCE_Y(tiley, heroCellY),
                tilew, tileh,
                memoryBuffer, 0, 0,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    } else {
        flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, heroCellX),
            HERO_BOAT_SOURCE_Y(tiley, heroCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currHero->GetHflip());
    }
}

void advManager::VWDrawBoatPart(i32 part, TDrawParts& boatParts, i32 baseX, i32 baseY, i32 tilex, i32 tiley, i32 tilew, i32 tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    i32 boatCellX = part % HERO_BOAT_COLUMNS;
    i32 boatCellY = part / HERO_BOAT_COLUMNS;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, boatCellX),
            HERO_BOAT_SOURCE_Y(tiley, boatCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        HERO_BOAT_SOURCE_X(tilex, boatCellX),
        HERO_BOAT_SOURCE_Y(tiley, boatCellY),
        tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

void advManager::VWDrawBoatPartShadow(i32 part, TDrawParts& boatParts, i32 baseX, i32 baseY, i32 tilex, i32 tiley, i32 tilew, i32 tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    i32 boatCellX = part % HERO_BOAT_COLUMNS;
    i32 boatCellY = part / HERO_BOAT_COLUMNS;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, boatCellX),
            HERO_BOAT_SOURCE_Y(tiley, boatCellY),
            tilew, tileh,
            memoryBuffer, 0, 0,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        HERO_BOAT_SOURCE_X(tilex, boatCellX),
        HERO_BOAT_SOURCE_Y(tiley, boatCellY),
        tilew, tileh,
        memoryBuffer, 0, 0,
        currBoat->GetHflip());
}

void advManager::VWDrawSymbols(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    if (thisCell->is_trigger) {
        bool explored =
            (GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit) != 0;

        i32 baseX = destX * giViewWorldScale + iVWXPixelOffset;
        i32 baseY = destY * giViewWorldScale + iVWYPixelOffset;

        switch (thisCell->type) {
        case ARTIFACT:
        case RANDOM_ARTIFACT:
        case RANDOM_ARTIFACT_1:
        case RANDOM_ARTIFACT_2:
        case RANDOM_ARTIFACT_3:
        case RANDOM_ARTIFACT_4:
            if (iVWArtifacts || explored)
                VWDrawSprite(csVWIcons, thisCell, VW_SYMBOL_ARTIFACT,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case HERO:
        case RANDOM_HERO:
            if ((iVWHeroes || explored) && !Era::hiddenVisitor(thisCell,giCurWatchPlayer))
                VWDrawSprite(csVWIcons, thisCell, VW_SYMBOL_HERO,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case MINE:
            if (iVWMines || explored)
                // Retail bug: an abandoned mine has number 7, one past the
                // gold mine, so it gets the wood pile symbol. What it
                // really gives is stored in its mine.
                VWDrawSprite(csVWIcons, thisCell,
                             thisCell->objectIndex + VW_SYMBOL_MINE,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case RANDOM_RESOURCE:
        case RESOURCE:
            if (iVWResources || explored)
                // Mithril has no symbol of its own and shows the one of gold.
                VWDrawSprite(csVWIcons, thisCell,
                             (Era::isMithrilPile(thisCell) ? GOLD : thisCell->objectIndex)
                                 + VW_SYMBOL_RESOURCE,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case RANDOM_TOWN:
        case TOWN:
            if (iVWTowns || explored)
                VWDrawSprite(csVWIcons, thisCell, VW_SYMBOL_TOWN,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case LITH_ONEWAY_ENTRANCE:
        case LITH_ONEWAY_EXIT:
        case LITH_TWOWAY:
        case UNDERGROUND_GATE:
            // The icons are in the game's files, but only ERA shows them.
            if (Era::plugins() && explored)
                VWDrawSprite(csVWIcons, thisCell,
                             thisCell->type == UNDERGROUND_GATE ? VW_SYMBOL_GATE : VW_SYMBOL_TELEPORTER,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        default:
            // Other objects have no symbol in the world view.
            break;
        }
    }
}

// Draw an object's cells in height order. Hero and boat parts share
// these layers so scenery can cover part of the sprite.
void advManager::VWDrawAdvObj(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    i32 explored = GetMapExtra(srcX, srcY, z) & playerBit;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;

    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
    i32 drewSomething = 0;

    if (thisCell->ObjectCellList.size() > 0) {
        // View World stops one layer short of the adventure map.
        for (u32 row = 0; row < OBJECT_DRAW_LAYER_LAST; ++row) {
            for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell =
                    &thisCell->ObjectCellList[numObj];
                if (objCell->Height == row) {
                    const i32 objectTypeIndex = map->Objects[objCell->ObjectIndex].TypeID;
                    CObjectType* objType = &map->ObjectTypes[objectTypeIndex];
                    CSprite* SprPtr = map->Sprites[objectTypeIndex];

                    const bool visible = explored || (iVWTerrains
                        && akAdvObjectTypeTraits[objType->Type].m_isDecoration);
                    if (visible
                        && objType->PlacementMask[
                               CObjectType::_getBitPos(objCell->CellX, objCell->CellY)]
                        && !objType->IsUnderlay) {
                        drewSomething = 1;
                        i32 owner = NO_PLAYER;
                        const bool site = Era::worldSiteFlag(objType->Type, objCell->ObjectIndex, explored != 0, owner);
                        if (site || hasFlag(objType->Type)) {
                            if (!site) {
                                CObject& object = map->Objects[objCell->ObjectIndex];
                                i32 triggerX;
                                i32 triggerY;
                                object.FindTrigger(triggerX, triggerY);
                                NewmapCell* triggerCell = GetCell(type_point(triggerX, triggerY, z));
                                owner = GetFlaggedObjectOwner(triggerCell);
                            }

                            SprPtr->DrawAdvObjWithFlag(
                                (map->Objects[objCell->ObjectIndex]
                                     .frameOffset
                                 + animCtr)
                                    % SprPtr->GetNumFrames(),
                                tilex + (objType->Width - objCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (objType->Height - objCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, memoryBuffer, 0, 0,
                                gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner], false);
                        } else {
                            SprPtr->DrawAdvObj(
                                (map->Objects[objCell->ObjectIndex]
                                     .frameOffset
                                 + animCtr)
                                    % SprPtr->GetNumFrames(),
                                tilex + (objType->Width - objCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (objType->Height - objCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, memoryBuffer, 0, 0, false);
                        }
                    }
                }
            }

            if (foundHero && explored) {
                i32 partLow;
                i32 partHigh;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = HERO_BOAT_COLUMNS - 1;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = HERO_BOAT_COLUMNS;
                    partHigh = HERO_BOAT_PARTS - 1;
                } else {
                    continue;
                }

                for (i32 part = partLow; part <= partHigh; ++part) {
                    if (heroParts[part].IsValid) {
                        drewSomething = 1;
                        VWDrawHeroPart(part, heroParts[part], baseX, baseY,
                                       tilex, tiley, tilew, tileh);
                    }
                }
            }

            if (foundBoat && explored) {
                i32 boatPartLow;
                i32 boatPartHigh;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    boatPartLow = 0;
                    boatPartHigh = HERO_BOAT_COLUMNS - 1;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    boatPartLow = HERO_BOAT_COLUMNS;
                    boatPartHigh = HERO_BOAT_PARTS - 1;
                } else {
                    continue;
                }

                for (i32 boatPart = boatPartLow; boatPart <= boatPartHigh;
                     ++boatPart) {
                    if (boatParts[boatPart].IsValid) {
                        drewSomething = 1;
                        VWDrawBoatPart(boatPart, boatParts[boatPart], baseX, baseY,
                                       tilex, tiley, tilew, tileh);
                    }
                }
            }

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
            i32 partLow = 0;
            i32 partHigh = HERO_BOAT_PARTS - 1;
            for (i32 part = partLow; part <= partHigh; ++part) {
                if (heroParts[part].IsValid) {
                    drewSomething = 1;
                    VWDrawHeroPart(part, heroParts[part],
                                   baseX, baseY, tilex, tiley, tilew, tileh);
                }
            }
        }

        if (foundBoat && explored) {
            i32 boatPartLow = 0;
            i32 boatPartHigh = HERO_BOAT_PARTS - 1;
            for (i32 boatPart = boatPartLow; boatPart <= boatPartHigh;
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
        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

// Draw all the shadows in one pass before drawing any of the objects.
void advManager::VWDrawAdvObjShadow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    i32 explored = GetMapExtra(srcX, srcY, z) & playerBit;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;

    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    i32 drewSomething = 0;
    // Retail bug: a shadow only darkens what is already in the buffer. The
    // buffer is empty here and empty pixels are not copied to the screen,
    // so View World never shows the shadows of objects.
    memset(memoryBuffer->GetMap(), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
        NewmapCell::TObjectCell* objCell = &thisCell->ObjectCellList[numObj];

        CObjectType* objType =
            &map->ObjectTypes[
                map->Objects[objCell->ObjectIndex].TypeID];
        CSprite* sprPtr = map->Sprites[
            map->Objects[objCell->ObjectIndex].TypeID];

        const bool visible = explored || (iVWTerrains
            && akAdvObjectTypeTraits[objType->Type].m_isDecoration);
        if (visible
            && objType->ShadowMask[
                   CObjectType::_getBitPos(objCell->CellX, objCell->CellY)]
            && !objType->IsUnderlay) {
            drewSomething = 1;
            sprPtr->DrawAdvObjShadow(
                (map->Objects[objCell->ObjectIndex].frameOffset
                 + animCtr)
                    % sprPtr->GetNumFrames(),
                tilex + (objType->Width - objCell->CellX - 1) * ADV_TILE_SIZE,
                tiley + (objType->Height - objCell->CellY - 1) * ADV_TILE_SIZE,
                tilew, tileh, memoryBuffer, 0, 0, false);
        }
    }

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
        i32 partLow = 0;
        i32 partHigh = HERO_BOAT_PARTS - 1;
        for (i32 part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid) {
                drewSomething = 1;
                VWDrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
            }
        }
    }

    if (foundBoat && explored) {
        i32 boatPartLow = 0;
        i32 boatPartHigh = HERO_BOAT_PARTS - 1;
        for (i32 boatPart = boatPartLow; boatPart <= boatPartHigh;
             ++boatPart) {
            if (boatParts[boatPart].IsValid) {
                drewSomething = 1;
                VWDrawBoatPartShadow(boatPart, boatParts[boatPart],
                                     baseX, baseY, tilex, tiley, tilew, tileh);
            }
        }
    }

    if (drewSomething)
        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

void advManager::VWDrawRiver(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    if (!thisCell->RiverSet)
        return;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

void advManager::VWDrawRoad(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    if (!thisCell->RoadSet)
        return;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

void advManager::VWDrawShroud(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || (srcY >= MAP_HEIGHT && !gbAllBlack)) {
        return;
    }

    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    // Retail bug: this leaves for every unexplored tile, so the cloud edges
    // below are never drawn without the terrain spell. The explored part
    // ends in hard black steps.
    if (!(GetMapExtra(srcX, srcY, z) & playerBit)) {
        if (!iVWTerrains) {
            return;
        }
    }

    i32 lookup = 0;
    bool drawShroud = false;
    bool bCloudFlip = false;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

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
            i32 starFrame = ((srcX * 85 ^ srcY * 85) / 64) & 3;
            memset(memoryBuffer->GetMap(), 0,
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            starTileset->DrawShroudTile(
                starFrame, tilex, tiley, tilew, tileh, memoryBuffer,
                0, 0, false, false);
            VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
            return;
        }

        if (lookup >= CLOUD_DRAW_FLIPPED_OFFSET) {
            bCloudFlip = true;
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
            memset(memoryBuffer->GetMap(), 0,
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            cloudIcons->DrawShroudTile(
                lookup - 1, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
                bCloudFlip, false);
            VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
        }
    }
}

void advManager::VWDrawUnderlay(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    i32 drewSomething = 0;

    if (thisCell->ObjectCellList.size() > 0) {
        for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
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
                        % sprPtr->GetNumFrames(),
                    tilex + (objType->Width - objCell->CellX - 1) * ADV_TILE_SIZE,
                    tiley + (objType->Height - objCell->CellY - 1) * ADV_TILE_SIZE,
                    tilew, tileh, memoryBuffer, 0, 0, false);
            }
        }
    }

    if (drewSomething)
        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

void advManager::VWDrawGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    if (!(GetMapExtra(srcX, srcY, z) & playerBit) && !iVWTerrains)
        return;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    // Unreachable.
    // The entry guard rejects off-map cells before the border is drawn.
    // DrawGround shows the frame layout for edg.def.
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || srcY >= MAP_HEIGHT) {
        i32 frame = -1;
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
            // The bottom border tests x against the map height. All maps are
            // square, so this makes no difference.
            if (srcX >= 0 && srcX < MAP_HEIGHT) {
                frame = 28 + ((srcX + 16) & 3);
            }
        }

        if (frame == -1) {
            frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);
        }

        memset(memoryBuffer->GetMap(), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        borderTileset->DrawTile(
            frame, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0, false,
            false);

        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
    } else {
        memset(memoryBuffer->GetMap(), 0,
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, tilex, tiley, tilew, tileh, memoryBuffer,
            0, 0,
            thisCell->GroundFlippedHorizontal,
            thisCell->GroundFlippedVertical);

        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
    }
}

TViewWorldWindow::TViewWorldWindow()
    : CAdvPopup(0, 0, gScreen.width, gScreen.height, NORMAL)
{
    x = 0;
    y = 0;
    width = gScreen.width;
    height = gScreen.height;

    Widgets.reserve(NWIDGETS);

    // The HD edition draws the legend from its own taller picture, which
    // reaches down to the taller panel's status view.
    const bool hdLegend = gHDOptions.active
        && ResourceManager::FindOverrideFile("HD_VWrld.bmp");
    const i32 legendHeight = 381;
    const i32 tallLegendHeight = 445;
    Widgets.push_back(new bitmapBorder(
        607, 195, 190,
        hdLegend && gScreen.panelExtraHeight ? tallLegendHeight : legendHeight,
        LEGEND_ID, hdLegend ? "HD_VWrld.pcx" : "VWorld.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new border(
        ADVENTURE_RADAR_LEFT, ADVENTURE_RADAR_TOP,
        ADVENTURE_RADAR_SIZE, ADVENTURE_RADAR_SIZE, RADAR_ID, widget::BORDER));
    Widgets.push_back(new textWidget(
        608, 194, 188, 49, (*GameText)[GENERAL_TEXT_VIEW_WORLD], "bigfont.fnt",
        font::HEADING, 15, font::CENTER_JUSTIFIED));

    i32 firstFrame = gpGame->GetLocalPlayerGamePos() * VW_SYMBOLS_PER_PLAYER;
    Widgets.push_back(new iconWidget(
        612, 254, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_TOWN));
    Widgets.push_back(new iconWidget(
        612, 274, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_HERO));
    Widgets.push_back(new iconWidget(
        612, 294, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_ARTIFACT));
    Widgets.push_back(new iconWidget(
        612, 314, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_TELEPORTER));
    Widgets.push_back(new iconWidget(
        612, 334, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_GATE));
    Widgets.push_back(new iconWidget(
        612, 378, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + WOOD));
    Widgets.push_back(new iconWidget(
        612, 398, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + MERCURY));
    Widgets.push_back(new iconWidget(
        612, 418, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + ORE));
    Widgets.push_back(new iconWidget(
        612, 438, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + SULFUR));
    Widgets.push_back(new iconWidget(
        612, 458, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + CRYSTAL));
    Widgets.push_back(new iconWidget(
        612, 478, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + GEMS));
    Widgets.push_back(new iconWidget(
        612, 498, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_MINE + GOLD));
    Widgets.push_back(new iconWidget(
        761, 378, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + WOOD));
    Widgets.push_back(new iconWidget(
        761, 398, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + MERCURY));
    Widgets.push_back(new iconWidget(
        761, 418, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + ORE));
    Widgets.push_back(new iconWidget(
        761, 438, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + SULFUR));
    Widgets.push_back(new iconWidget(
        761, 458, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + CRYSTAL));
    Widgets.push_back(new iconWidget(
        761, 478, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + GEMS));
    Widgets.push_back(new iconWidget(
        761, 498, 32, 32, LEGEND_SYMBOL_ID, "VWsymbol.def",
        firstFrame + VW_SYMBOL_RESOURCE + GOLD));

    Widgets.push_back(new textWidget(
        650, 260, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_TOWN], "Calli10R.fnt",
        font::PRIMARY, 0, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        650, 280, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_HERO], "Calli10R.fnt",
        font::PRIMARY, 1, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        650, 300, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_ARTIFACT], "Calli10R.fnt",
        font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        650, 320, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_TELEPORTER], "Calli10R.fnt",
        font::PRIMARY, 3, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        650, 340, 130, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GATE], "Calli10R.fnt",
        font::PRIMARY, 4, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        614, 368, 60, 18, (*GameText)[GENERAL_TEXT_VIEW_WORLD_MINE], "Calli10R.fnt",
        font::PRIMARY, 12, font::LEFT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        722, 368, 70, 18, (*GameText)[GENERAL_TEXT_VIEW_WORLD_RESOURCE], "Calli10R.fnt",
        font::PRIMARY, 13, font::RIGHT_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 384, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_WOOD], "Calli10R.fnt",
        font::PRIMARY, 6,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 404, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_MERCURY], "Calli10R.fnt",
        font::PRIMARY, 7,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 424, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_ORE], "Calli10R.fnt",
        font::PRIMARY, 8,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 444, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_SULFUR], "Calli10R.fnt",
        font::PRIMARY, 9,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 464, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_CRYSTAL], "Calli10R.fnt",
        font::PRIMARY, 10,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 484, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GEMS], "Calli10R.fnt",
        font::PRIMARY, 11,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        648, 504, 120, 20, (*GameText)[GENERAL_TEXT_VIEW_WORLD_GOLD], "Calli10R.fnt",
        font::PRIMARY, 5,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        608, 218, 60, 32, MAGNIFY_FAR_ID, "VWMag1.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_1));
    Widgets.push_back(new button(
        671, 218, 60, 32, MAGNIFY_MID_ID, "VWMag2.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_2));
    Widgets.push_back(new button(
        735, 218, 60, 32, MAGNIFY_FULL_ID, "VWMag4.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_4));

    Widgets.push_back(new bitmapBorder(
        611, 537, MAP_BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT,
        NO_WIDGET_ID, "box66x32.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new button(
        612, 538, MAP_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, PUZZLE_ID,
        "VWPuz.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_P));

    m_undergroundButton = new type_func_button(
        686, 538, 32, 32, NO_WIDGET_ID, "iam010.def", show_underground);
    m_surfaceButton = new type_func_button(
        686, 538, 32, 32, NO_WIDGET_ID, "iam003.def", show_surface);
    Widgets.push_back(m_undergroundButton);
    Widgets.push_back(m_surfaceButton);

    Widgets.push_back(new bitmapBorder(
        725, 537, MAP_BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT,
        NO_WIDGET_ID, "box66x32.pcx", widget::BITMAP_BORDER));
    button* ok = new button(
        726, 538, MAP_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOkay32.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE);
    ok->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(ok);

    // The legend panel keeps to the screen's right edge, as the
    // adventure map's panel does.
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it) {
            (*it)->x = static_cast<i16>((*it)->x + gScreen.stretchX);
            AddWidget(*it, APPEND_PRIORITY);
        } else {
            MemError();
        }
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

    // Retail bug: The constructor reads origin.z before init sets it. The
    // Surface button can stay visible on a map without an underground. A
    // click on it brings up the Underground button, and that one draws a
    // level that does not exist.
    // WoG starts with the surface controls. On a two-level map, init
    // selects the actual layer once the adventure map center is known.
    const i32 level = Era::plugins() ? 0 : origin.z;
    if (level == Era::CatalogLayerUnderground || gpGame->worldMap.GetNumLevels() == 1)
        m_undergroundButton->hide();
    if (level == Era::CatalogLayerSurface)
        m_surfaceButton->hide();
}

TViewWorldWindow::~TViewWorldWindow()
{
    delete memoryBuffer;
    ResourceManager::Dispose(csVWIcons);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

i32 TViewWorldWindow::show_surface(message& msg)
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

i32 TViewWorldWindow::show_underground(message& msg)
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

void advManager::ViewWorld(i32 iWhatToDraw, TSkillMastery level)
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

    if (Era::plugins()) {
        if (iWhatToDraw == eSpellViewEarth || iWhatToDraw == eSpellViewAir)
            Era::rememberSight(giCurPlayer, iWhatToDraw == eSpellViewAir, level);
        else if (iWhatToDraw <= 0) {
            // The spells of today work in the ordinary view too.
            const i32 earth = Era::worldSight(giCurPlayer, false);
            const i32 air = Era::worldSight(giCurPlayer, true);
            iVWResources = earth > 0;
            iVWMines = earth > eMasteryAdvanced;
            iVWTerrains = earth > eMasteryExpert;
            iVWArtifacts = air > 0;
            iVWHeroes = air > eMasteryAdvanced;
            iVWTowns = air > eMasteryExpert;
        }
    }

    giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
    giViewWorldScale = giViewWorldScaleFloat;
    csVWIcons = ResourceManager::GetSprite("VWsymbol.def");
    memoryBuffer = new Bitmap16Bit(64, 64);
    gpAdvManager->DemobilizeCurrHero();
    gpWindowManager->colorCyclingOn = 0;
    giCycleType = COLOR_CYCLE_VIEW_WORLD;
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
    RedrawAdvScreen();
    giCycleType = COLOR_CYCLE_NORMAL;
    gpWindowManager->colorCyclingOn = 1;
}

// Keep the full map centered when it fits. On larger maps clamp the
// origin to the last complete screen of tiles.
void TViewWorldWindow::init(type_point new_center, bool updateFlag)
{
    viewable_width = gScreen.MapUpdateWidth() / giViewWorldScale;
    viewable_height = gScreen.MapViewHeight() / giViewWorldScale;
    float iSkipLevel = ADV_TILE_SIZE / giViewWorldScaleFloat;
    for (i32 i = 0; i < giViewWorldScale; i++)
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

    // Center the map across all 608 pixels. Drawing clips to [8,600).
    // For a small map at the middle zoom, all 36 columns fit.
    //
    //   0     8       106                 502       600   608
    //   |     |        +-------------------+         |     |
    //   |     | margin | 36 * 11 = 396 px  | margin  |     |
    iVWXPixelOffset = (gScreen.MapUpdateWidth() - viewable_width * giViewWorldScale) >> 1;
    iVWYPixelOffset = (gScreen.MapViewHeight() - viewable_height * giViewWorldScale) >> 1;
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

void TViewWorldWindow::draw_window()
{
    gpAdvManager->VWCompleteDraw(origin.x, origin.y, origin.z,
                                viewable_width, viewable_height);
}

void advManager::VWCompleteDraw(i32 startX, i32 startY, i32 z, i32 drawwidth,
                                i32 drawheight)
{
    i32 x;
    i32 y;

    gpWindowManager->screenBitmap->FillRect(
        ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
        gScreen.MapViewWidth(), gScreen.MapViewHeight(), 0);
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawGround(startX + x, startY + y, z, x, y);
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawRiver(startX + x, startY + y, z, x, y);
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawRoad(startX + x, startY + y, z, x, y);
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawUnderlay(startX + x, startY + y, z, x, y);
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawAdvObjShadow(startX + x, startY + y, z, x, y);
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawAdvObj(startX + x, startY + y, z, x, y);
    }
    if (!iVWTerrains) {
        for (y = -1; y <= drawheight; y++) {
            for (x = -1; x <= drawwidth; x++)
                VWDrawShroud(startX + x, startY + y, z, x, y);
        }
    }
    for (y = -1; y <= drawheight; y++) {
        for (x = -1; x <= drawwidth; x++)
            VWDrawSymbols(startX + x, startY + y, z, x, y);
    }
    DrawAdventureMapGems();
}

void TViewWorldWindow::update_view_world(message& msg)
{
    message msg2;
    i32 i;

    for (i = 0; i < MAGNIFY_FULL_ID - MAGNIFY_FAR_ID + 1; i++) {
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
    DrawWindow(true);
    gpWindowManager->UpdateScreen();
}

void TViewWorldWindow::update_radar(i32 mrx, i32 mry, float fRadarDivisor)
{
    i32 rx = gpAdvManager->advWindow->RadarWidget->x;
    i32 ry = gpAdvManager->advWindow->RadarWidget->y;
    i32 rw = gpAdvManager->advWindow->RadarWidget->width;
    i32 rh = gpAdvManager->advWindow->RadarWidget->height;

    if (Era::plugins()) {
        origin.x = Era::radarOrigin(mrx, rx, rw, fRadarDivisor, MAP_WIDTH, viewable_width);
        origin.y = Era::radarOrigin(mry, ry, rh, fRadarDivisor, MAP_HEIGHT, viewable_height);
    } else {
        // Retail bug: the upper limits assume two radar pixels per tile, as on
        // a 72 by 72 map. Larger maps are limited again below. On a 36 by 36
        // map at the closest zoom, dragging past the bottom of the radar shows
        // the top of the map instead of the bottom.
        // The HD edition's radar has limits past the largest map's.
        const bool exactRadar = HasHDRadar();
        const i32 limitX = exactRadar ? ADVENTURE_RADAR_SIZE : MAP_WIDTH;
        const i32 limitY = exactRadar ? ADVENTURE_RADAR_SIZE : MAP_HEIGHT;
        if (mrx < rx)
            mrx = rx;
        if (mrx >= rx + rw)
            mrx = rx + limitX * 2 - 1;
        if (mry < ry)
            mry = ry;
        if (mry >= ry + rh)
            mry = ry + limitY * 2 - 1;

        i32 mapX = static_cast<i32>((mrx - rx) / fRadarDivisor);
        i32 mapY = static_cast<i32>((mry - ry) / fRadarDivisor);
        origin.x = mapX - iVWCenterOffsetW;
        origin.y = mapY - iVWCenterOffsetH;
        origin.x = max(origin.x, 0);
        origin.y = max(origin.y, 0);
        origin.x = min(origin.x, MAP_WIDTH - viewable_width);
        origin.y = min(origin.y, MAP_HEIGHT - viewable_height);
    }

    gpAdvManager->UpdateRadar(origin, true, true, iVWMines, iVWHeroes,
                              iVWTowns);
    draw_window();
    gpWindowManager->UpdateScreen(
        ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
        gScreen.MapViewWidth(), gScreen.MapViewHeight());
}

// While dragging the radar, use the last mouse position received on
// each pass through the input queue.
i32 TViewWorldWindow::WindowHandler(message& msg)
{
    i32 handled = CAdvPopup::WindowHandler(msg);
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
                float radarDivisor = RadarPixelsPerTile();
                if (Era::hugeMap())
                    radarDivisor = Era::radarDivisor(gpAdvManager->advWindow->RadarWidget->width, MAP_HEIGHT);
                i32 mouseX = msg.mouseX;
                i32 mouseY = msg.mouseY;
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
                gpWindowManager->FadeScreen(
                    FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                if (gScreen.highResolutionLayout) {
                    // The puzzle dialog covers only part of the screen.
                    // Put View World back as it was round it.
                    Bitmap16Bit saved(gScreen.width, gScreen.height);
                    saved.Grab(gpWindowManager->screenBitmap, 0, 0);
                    gpAdvManager->ViewPuzzle();
                    saved.Draw(0, 0, gScreen.width, gScreen.height,
                               gpWindowManager->screenBitmap, 0, 0, false);
                    gpWindowManager->UpdateScreen();
                } else {
                    gpAdvManager->ViewPuzzle();
                }
                gpWindowManager->FadeScreen(
                    FADE_TO_BLACK, DEFAULT_FADE_SPEED, false);
                gpAdvManager->RedrawAdvScreen(false);
                DrawWindow(false);
                init(type_point(origin.x + iVWCenterOffsetW,
                                origin.y + iVWCenterOffsetH, origin.z),
                     false);
                draw_window();
                gpWindowManager->UpdateScreen();
                break;
            case DIALOG_RETURN_OK:
                gpWindowManager->dialogReturn = msg.codeY;
                msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;
        }
    }
    return MESSAGE_DISPATCH_CONSUME;
}
