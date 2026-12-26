#include <string.h>
#include "objnames.h"
#include "includes.h"

#include "viewwrld.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "bitmap16.h"
#include "bitmap816.h"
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
#include "pointerspot.h"
#include "recruit.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "wingraph.h"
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
// The columns of the view with the parts that the frame covers.
static i32 wholeWidth()
{
    return advManager::ADVENTURE_SCREEN_WIDTH + 2 * screenMargin();
}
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

// Cuts the icon at the view's edges. The original took the view's top for 0
// and drew what was left of a cut icon from the place of the whole one, so
// that icons lay on the frame when the map moved under it.
void VWDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, i32 frame, i32 x, i32 y, i32 z)
{
    i32 offset = (ADV_TILE_SIZE - giViewWorldScaleFloat) / 2.0f;
    i32 baseX = x - offset;
    i32 baseY = y - offset;

    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    if (baseX < mapViewLeft()) {
        tilex += -baseX + mapViewLeft();
        tilew -= -baseX + mapViewLeft();
        baseX = mapViewLeft();
    }
    if (baseY < ADVENTURE_VIEW_TOP) {
        tiley += -baseY + ADVENTURE_VIEW_TOP;
        tileh -= -baseY + ADVENTURE_VIEW_TOP;
        baseY = ADVENTURE_VIEW_TOP;
    }
    if (baseX + tilew > mapViewRight())
        tilew = mapViewRight() - baseX;
    if (baseY + tileh > ADVENTURE_VIEW_BOTTOM)
        tileh = ADVENTURE_VIEW_BOTTOM - baseY;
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
                  gpWindowManager->screenBitmap, baseX, baseY, false,
                  true);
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
    u16* screenBuffer;
    u16* screenBufferLineStart;
    u16* sourceBuffer;
    u16* sourceBufferLineStart;
    u16* sourcePixel;

    pos = destX + giViewWorldScale;
    if (pos < mapViewLeft() || destX >= mapViewRight())
        return;
    pos = destY + giViewWorldScale;
    if (pos < ADVENTURE_VIEW_TOP || destY >= ADVENTURE_VIEW_BOTTOM)
        return;

    i32 Mwidth = memoryBuffer->GetWidth();
    i32 Swidth = gpWindowManager->screenBitmap->GetPitch() / Bitmap16Bit::PixelSize;

    i32 screenX = destX;
    i32 screenY = destY;
    i32 y, x;
    if (screenX < mapViewLeft())
        screenX = mapViewLeft();
    else if (screenX > mapViewRight())
        screenX = mapViewRight();
    if (screenY < ADVENTURE_VIEW_TOP)
        screenY = ADVENTURE_VIEW_TOP;
    else if (screenY > ADVENTURE_VIEW_BOTTOM)
        screenY = ADVENTURE_VIEW_BOTTOM;

    screenBufferLineStart =
        gpWindowManager->screenBitmap->GetMap(screenX, screenY);
    sourceBufferLineStart = memoryBuffer->GetMap();

    for (y = 0; y < giViewWorldScale; ++y) {
        pos = destY + y;
        if (pos < ADVENTURE_VIEW_TOP || pos >= ADVENTURE_VIEW_BOTTOM) {
            // The original began a tile cut at the top with its first row,
            // which would shimmer when the map moves by the pixel.
            sourceBufferLineStart = memoryBuffer->GetMap() + scaleLine[y] * Mwidth;
            continue;
        }

        sourceBuffer = sourceBufferLineStart;
        screenBuffer = screenBufferLineStart;
        for (x = 0; x < giViewWorldScale; ++x) {
            pos = destX + x;
            if (pos >= mapViewLeft() && pos < mapViewRight()) {
                sourcePixel = sourceBuffer + scaleLine[x];
                if (*sourcePixel)
                    *screenBuffer = *sourcePixel;
                ++screenBuffer;
            }
        }
        sourceBufferLineStart =
            memoryBuffer->GetMap() + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

inline void VWScaleToScreenBuffer(i32 destX, i32 destY)
{
    u16* screenBuffer;
    u16* screenBufferLineStart;
    u16* sourceBuffer;
    u16* sourceBufferLineStart;
    u16* sourcePixel;

    if (destX < mapViewLeft()
        || destX + giViewWorldScale >= mapViewRight()
        || destY < ADVENTURE_VIEW_TOP
        || destY + giViewWorldScale >= ADVENTURE_VIEW_BOTTOM) {
        VWClipScaleToScreenBuffer(destX, destY);
        return;
    }

    i32 Mwidth = memoryBuffer->GetWidth();
    i32 Swidth = gpWindowManager->screenBitmap->GetPitch() / Bitmap16Bit::PixelSize;
    i32 y, x;
    screenBufferLineStart = gpWindowManager->screenBitmap->GetMap(destX, destY);
    sourceBufferLineStart = memoryBuffer->GetMap();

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
            memoryBuffer->GetMap() + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

// Hero and boat sprites span three columns and two rows.
void advManager::VWDrawHeroPart(i32 part, TDrawParts& heroParts, i32 baseX, i32 baseY, i32 tilex, i32 tiley, i32 tilew, i32 tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.GetHeroId());

    i32 heroCellX = part % HERO_BOAT_COLUMNS;
    i32 heroCellY = part / HERO_BOAT_COLUMNS;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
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

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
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
            if (iVWHeroes || explored)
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
                VWDrawSprite(csVWIcons, thisCell,
                             thisCell->objectIndex + VW_SYMBOL_RESOURCE,
                             baseX, baseY + ADVENTURE_SCREEN_Y, z);
            break;
        case RANDOM_TOWN:
        case TOWN:
            if (iVWTowns || explored)
                VWDrawSprite(csVWIcons, thisCell, VW_SYMBOL_TOWN,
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
                        if (hasFlag(objType->Type)) {
                            CObject& object =
                                map->Objects[objCell->ObjectIndex];
                            i32 triggerX;
                            i32 triggerY;
                            object.FindTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                GetCell(type_point(triggerX, triggerY, z));
                            i32 owner = GetFlaggedObjectOwner(triggerCell);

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
                if (destX == HERO_VIEW_TILE_X - 1)
                    this->DrawCursor(0, 0);
                if (destX == HERO_VIEW_TILE_X)
                    this->DrawCursor(1, 0);
                if (destX == HERO_VIEW_TILE_X + 1)
                    this->DrawCursor(2, 0);
            }
            if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                && destY == CURSOR_DEST_Y1
                && this->cursorVisible && !::gbDrawingPuzzle) {
                if (destX == HERO_VIEW_TILE_X - 1)
                    this->DrawCursor(0, 1);
                if (destX == HERO_VIEW_TILE_X)
                    this->DrawCursor(1, 1);
                if (destX == HERO_VIEW_TILE_X + 1)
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
            if (destX == HERO_VIEW_TILE_X - 1)
                this->DrawCursor(0, 0);
            if (destX == HERO_VIEW_TILE_X)
                this->DrawCursor(1, 0);
            if (destX == HERO_VIEW_TILE_X + 1)
                this->DrawCursor(2, 0);
        }
        if (destY == CURSOR_DEST_Y1 && this->cursorVisible && explored) {
            if (destX == HERO_VIEW_TILE_X - 1)
                this->DrawCursor(0, 1);
            if (destX == HERO_VIEW_TILE_X)
                this->DrawCursor(1, 1);
            if (destX == HERO_VIEW_TILE_X + 1)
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
        if (destX == HERO_VIEW_TILE_X - 1)
            DrawCursorShadow(0, 0);
        if (destX == HERO_VIEW_TILE_X)
            DrawCursorShadow(1, 0);
        if (destX == HERO_VIEW_TILE_X + 1)
            DrawCursorShadow(2, 0);
    }
    if (destY == CURSOR_DEST_Y1 && cursorVisible && explored) {
        if (destX == HERO_VIEW_TILE_X - 1)
            DrawCursorShadow(0, 1);
        if (destX == HERO_VIEW_TILE_X)
            DrawCursorShadow(1, 1);
        if (destX == HERO_VIEW_TILE_X + 1)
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
            // Retail bug: The bottom border uses the map height for the x bound.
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
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, WIDE_MAP)
{
    x = 0;
    y = 0;
    width = SCREEN_WIDTH;
    height = SCREEN_HEIGHT;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(
        607, 195, 190, 381, 14, "VWorld.pcx", widget::BITMAP_BORDER));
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
    if (const i32 key = WorldLevelKey()) {
        m_undergroundButton->set_hotkey(key);
        m_surfaceButton->set_hotkey(key);
    }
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

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it) {
            // The panel stands at the right of the screen, as the adventure
            // map's own, which it covers.
            (*it)->x += screenMargin();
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
    // Surface button can stay visible on a map without an underground.
    if (origin.z == 1 || gpGame->worldMap.GetNumLevels() == 1)
        m_undergroundButton->hide();
    if (origin.z == 0)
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

    giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
    giViewWorldScale = giViewWorldScaleFloat;
    csVWIcons = ResourceManager::GetSprite("VWsymbol.def");
    memoryBuffer = new Bitmap16Bit(64, 64);
    gpAdvManager->DemobilizeCurrHero();
    gpWindowManager->colorCyclingOn = 0;
    giCycleType = COLOR_CYCLE_VIEW_WORLD;
    // The view draws its water once and moves the picture. Water of another
    // phase would show where a part is added.
    const bool oldColorCycling = ColorCyclingEnabled;
    ColorCyclingEnabled = false;
    {
        TViewWorldWindow view_world_window;
        type_point map_center = get_map_center();

        view_world_window.init(map_center, false);
        view_world_window.draw_window();
        gpWindowManager->colorCyclingOn = 1;
        view_world_window.DoModal(false);
    }
    ColorCyclingEnabled = oldColorCycling;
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
    viewable_width = wholeWidth() / giViewWorldScale;
    viewable_height = advManager::ADVENTURE_SCREEN_HEIGHT / giViewWorldScale;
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

    // Center the map across all 608 pixels. Drawing clips to [8,600). A wide
    // display adds its margins on both sides.
    // For a small map at the middle zoom, all 36 columns fit.
    //
    //   0     8       106                 502       600   608
    //   |     |        +-------------------+         |     |
    //   |     | margin | 36 * 11 = 396 px  | margin  |     |
    iVWXPixelOffset = -screenMargin()
        + ((wholeWidth() - viewable_width * giViewWorldScale) >> 1);
    iVWYPixelOffset = (advManager::ADVENTURE_SCREEN_HEIGHT - viewable_height * giViewWorldScale) >> 1;
    m_offsetX = m_offsetY = 0;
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
    draw_all_squares();
    keep_squares();
    draw_signs();
}

void TViewWorldWindow::draw_reference()
{
    draw_all_squares();
    draw_signs();
}

void TViewWorldWindow::draw_all_squares()
{
    gpWindowManager->screenBitmap->FillRect(
        mapViewLeft(), ADVENTURE_VIEW_TOP,
        mapViewWidth(), ADVENTURE_VIEW_HEIGHT, 0);
    // One more on each side, which the view cuts.
    draw_squares(-1, -1, viewable_width, viewable_height);
}

void TViewWorldWindow::draw_signs()
{
    gpAdvManager->VWDrawSigns(origin.x, origin.y, origin.z,
                              viewable_width, viewable_height);
}

void TViewWorldWindow::draw_squares(i32 left, i32 top, i32 right, i32 bottom)
{
    gpAdvManager->VWDrawSquares(origin.x, origin.y, origin.z,
                                left, top, right, bottom);
}

void TViewWorldWindow::keep_squares()
{
    m_squares.resize(mapViewWidth() * ADVENTURE_VIEW_HEIGHT);
    m_squaresAnimation = gpAdvManager->animCtr;
    for (i32 y = 0; y < ADVENTURE_VIEW_HEIGHT; y++)
        memcpy(&m_squares[y * mapViewWidth()],
               gpWindowManager->screenBitmap->GetMap(mapViewLeft(), ADVENTURE_VIEW_TOP + y),
               mapViewWidth() * Bitmap16Bit::PixelSize);
}

// The squares along one axis that the view, moved by way, has to draw anew.
// The rest of the picture is still there and only moves:
//
//     way > 0     |#######|#######|###|...|     . first to last
//                 kept, moved back     new
//
// Positions count from the view's first square; begin and size are the view's.
static void newSquares(i32 way, i32 begin, i32 size, i32 offset, i32 count, i32& first, i32& last)
{
    const i32 scale = giViewWorldScale;
    // One square more keeps the divisions above 0.
    if (way > 0) {
        first = (begin + size - way - offset + scale) / scale - 1;
        last = count;
    } else {
        first = -1;
        last = (begin - way - 1 - offset + scale) / scale - 1;
    }
}

void TViewWorldWindow::move_picture(i32 dx, i32 dy)
{
    if (m_squares.empty() || m_squaresAnimation != gpAdvManager->animCtr
        || abs(dx) >= mapViewWidth() / 2 || abs(dy) >= ADVENTURE_VIEW_HEIGHT / 2) {
        draw_window();
        return;
    }
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const i32 width = mapViewWidth() - abs(dx);
    for (i32 y = max(0, -dy); y < ADVENTURE_VIEW_HEIGHT - max(0, dy); y++)
        memcpy(screen->GetMap(mapViewLeft() + max(0, -dx), ADVENTURE_VIEW_TOP + y),
               &m_squares[(y + dy) * mapViewWidth() + max(0, dx)],
               width * Bitmap16Bit::PixelSize);

    const i32 scale = giViewWorldScale;
    i32 first;
    i32 last;
    if (dx) {
        newSquares(dx, mapViewLeft(), mapViewWidth(), iVWXPixelOffset,
                   viewable_width, first, last);
        const i32 left = max(+mapViewLeft(), first * scale + iVWXPixelOffset);
        const i32 right = min(+mapViewRight(), (last + 1) * scale + iVWXPixelOffset);
        screen->FillRect(left, ADVENTURE_VIEW_TOP, right - left, ADVENTURE_VIEW_HEIGHT, 0);
        draw_squares(first, -1, last, viewable_height);
    }
    if (dy) {
        newSquares(dy, 0, ADVENTURE_VIEW_HEIGHT, iVWYPixelOffset, viewable_height, first, last);
        const i32 top = max(0, first * scale + iVWYPixelOffset);
        const i32 bottom = min(+ADVENTURE_VIEW_HEIGHT, (last + 1) * scale + iVWYPixelOffset);
        screen->FillRect(mapViewLeft(), ADVENTURE_VIEW_TOP + top,
                         mapViewWidth(), bottom - top, 0);
        draw_squares(-1, first, viewable_width, last);
    }
    keep_squares();
    draw_signs();
}

// Each layer keeps to its own square, so a part of the view can be drawn
// alone.
void advManager::VWDrawSquares(i32 startX, i32 startY, i32 z, i32 left, i32 top,
                               i32 right, i32 bottom)
{
    i32 x;
    i32 y;

    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawGround(startX + x, startY + y, z, x, y);
    }
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawRiver(startX + x, startY + y, z, x, y);
    }
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawRoad(startX + x, startY + y, z, x, y);
    }
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawUnderlay(startX + x, startY + y, z, x, y);
    }
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawAdvObjShadow(startX + x, startY + y, z, x, y);
    }
    for (y = top; y <= bottom; y++) {
        for (x = left; x <= right; x++)
            VWDrawAdvObj(startX + x, startY + y, z, x, y);
    }
    if (!iVWTerrains) {
        for (y = top; y <= bottom; y++) {
            for (x = left; x <= right; x++)
                VWDrawShroud(startX + x, startY + y, z, x, y);
        }
    }
}

// The signs are larger than the squares and lie over their neighbours.
void advManager::VWDrawSigns(i32 startX, i32 startY, i32 z, i32 drawwidth,
                             i32 drawheight)
{
    for (i32 y = -1; y <= drawheight; y++) {
        for (i32 x = -1; x <= drawwidth; x++)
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
    i32 rx = gpAdvManager->RadarLeft();
    i32 ry = gpAdvManager->advWindow->RadarWidget->y;
    i32 rw = gpAdvManager->advWindow->RadarWidget->width;
    i32 rh = gpAdvManager->advWindow->RadarWidget->height;

    // Retail bug: The upper limits assume two radar pixels per tile.
    // Only a 72 by 72 map uses that scale.
    if (mrx < rx)
        mrx = rx;
    if (mrx >= rx + rw)
        mrx = rx + MAP_WIDTH * 2 - 1;
    if (mry < ry)
        mry = ry;
    if (mry >= ry + rh)
        mry = ry + MAP_HEIGHT * 2 - 1;

    // The view shows whole squares again.
    iVWXPixelOffset -= m_offsetX;
    iVWYPixelOffset -= m_offsetY;
    m_offsetX = m_offsetY = 0;
    i32 mapX = (mrx - rx) / fRadarDivisor;
    i32 mapY = (mry - ry) / fRadarDivisor;
    origin.x = mapX - iVWCenterOffsetW;
    origin.y = mapY - iVWCenterOffsetH;
    origin.x = max(origin.x, 0);
    origin.y = max(origin.y, 0);
    origin.x = min(origin.x, MAP_WIDTH - viewable_width);
    origin.y = min(origin.y, MAP_HEIGHT - viewable_height);

    gpAdvManager->UpdateRadar(origin, true, true, iVWMines, iVWHeroes,
                              iVWTowns);
    draw_window();
    gpWindowManager->UpdateScreen(
        mapViewLeft(), ADVENTURE_VIEW_TOP,
        mapViewWidth(), ADVENTURE_VIEW_HEIGHT);
}

bool TViewWorldWindow::ShowsMapAt(i32 x, i32 y) const
{
    return x >= mapViewLeft() && x < mapViewRight()
        && y >= ADVENTURE_VIEW_TOP && y < ADVENTURE_VIEW_BOTTOM;
}

i32 viewWorldColumns(bool wide)
{
    const i32 width = wide ? wholeWidth() : +advManager::ADVENTURE_SCREEN_WIDTH;
    return min(width / giViewWorldScale, MAP_WIDTH);
}

i32 TViewWorldWindow::TileSize() const
{
    return giViewWorldScale;
}

type_point TViewWorldWindow::PointAt(i32 x, i32 y) const
{
    return type_point(limit(0, origin.x + (x - iVWXPixelOffset) / giViewWorldScale, MAP_WIDTH - 1),
                      limit(0, origin.y + (y - iVWYPixelOffset) / giViewWorldScale, MAP_HEIGHT - 1),
                      origin.z);
}

bool TViewWorldWindow::ScrollByPixels(i32 dx, i32 dy)
{
    const i32 scale = giViewWorldScale;
    // The view's first pixel on the map becomes the nearest square and the
    // way from there, as on the adventure map.
    const i32 left = limit(0, origin.x * scale - m_offsetX + dx, (MAP_WIDTH - viewable_width) * scale);
    const i32 top = limit(0, origin.y * scale - m_offsetY + dy, (MAP_HEIGHT - viewable_height) * scale);
    const i32 column = (left + scale / 2) / scale;
    const i32 row = (top + scale / 2) / scale;
    const i32 offsetX = column * scale - left;
    const i32 offsetY = row * scale - top;
    const i32 wayX = left - (origin.x * scale - m_offsetX);
    const i32 wayY = top - (origin.y * scale - m_offsetY);
    const bool moved = column != origin.x || row != origin.y;
    if (!wayX && !wayY)
        return false;
    origin.x = column;
    origin.y = row;
    iVWXPixelOffset += offsetX - m_offsetX;
    iVWYPixelOffset += offsetY - m_offsetY;
    m_offsetX = offsetX;
    m_offsetY = offsetY;
    if (moved)
        gpAdvManager->UpdateRadar(origin, true, true, iVWMines, iVWHeroes,
                                  iVWTowns);
    move_picture(wayX, wayY);
    gpWindowManager->UpdateScreen(
        mapViewLeft(), ADVENTURE_VIEW_TOP,
        mapViewWidth(), ADVENTURE_VIEW_HEIGHT);
    return true;
}

bool TViewWorldWindow::Zoom(i32 steps, i32 x, i32 y)
{
    static const float scales[] = {
        VIEW_WORLD_TILE_SCALE_FAR, VIEW_WORLD_TILE_SCALE_MID, VIEW_WORLD_TILE_SCALE_FULL
    };
    i32 now = 0;
    while (now < 2 && giViewWorldScaleFloat != scales[now])
        now++;
    const i32 next = limit(0, now + steps, 2);
    if (next == now)
        return false;

    const type_point kept = PointAt(x, y);
    giViewWorldScaleFloat = scales[next];
    giViewWorldScale = giViewWorldScaleFloat;
    // update_view_world keeps the middle of the view. Have that be the
    // square which leaves the kept one at x and y.
    const i32 columns = min(wholeWidth() / giViewWorldScale, MAP_WIDTH);
    const i32 rows = min(advManager::ADVENTURE_SCREEN_HEIGHT / giViewWorldScale, MAP_HEIGHT);
    const i32 left = -screenMargin() + (wholeWidth() - columns * giViewWorldScale) / 2;
    const i32 top = (advManager::ADVENTURE_SCREEN_HEIGHT - rows * giViewWorldScale) / 2;
    origin.x = kept.x - (x - left) / giViewWorldScale + columns / 2 - iVWCenterOffsetW;
    origin.y = kept.y - (y - top) / giViewWorldScale + rows / 2 - iVWCenterOffsetH;
    message chosen;
    chosen.codeY = MAGNIFY_FAR_ID + next;
    update_view_world(chosen);
    return true;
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
                gpAdvManager->ViewPuzzle();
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
