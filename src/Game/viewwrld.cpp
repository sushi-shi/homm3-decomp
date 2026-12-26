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

DATA(0x0068c6b8) float giViewWorldScaleFloat = VIEW_WORLD_TILE_SCALE_MID;
DATA(0x0068c6bc) int giViewWorldScale = static_cast<int>(VIEW_WORLD_TILE_SCALE_MID);
DATA(0x006aab68)
bool iVWMines;
// Dead in retail (never used; confirmed in Complete):
// Object colors come from the individual owners.
DATA(0x006aab70) int iVWPlayerColor;
DATA(0x006aab78) bool iVWTerrains;
DATA(0x006aab79)
bool iVWResources;
// Half the number of visible tiles at the current scale.
DATA(0x006aab7c)
static int iVWCenterOffsetH;
DATA(0x006aab80)
static int iVWCenterOffsetW;
DATA(0x006aab84) int scaleLine[ADV_TILE_SIZE];
DATA(0x006aac08)
bool iVWArtifacts;
// Dead in retail (never used; confirmed in Complete):
// ViewWorld uses the spell level passed to it.
DATA(0x006aac10) TSkillMastery eVWLevel;
DATA(0x006aac14)
bool iVWTowns;
// Pixel offsets that center the map inside the viewport.
DATA(0x006aac18) int iVWXPixelOffset;
DATA(0x006aac1c) int iVWYPixelOffset;
DATA(0x006aac20) CSprite* csVWIcons;
DATA(0x006aac28) Bitmap16Bit* memoryBuffer;
DATA(0x006aac30)
bool iVWHeroes;
// Suppress adventure map redraws until the world view closes.
DATA(0x006aac3c) int gbInViewWorld = 0;

// Adding 1.5 * 2^52 rounds to an integer in the low word of the double.
DC_ADDRESS(0x192ee8, 0x62)
DC_LOC(100, 5)
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d = *reinterpret_cast<const float*>(&magic) + d;
    return *reinterpret_cast<long*>(&d);
}

// Clip the icon's source rectangle while keeping the original draw origin.
VA(0x005f73b0, 0x14D)
DC_ADDRESS(0x192f4c, 0x140)
MAC_ADDRESS(0x202fa4, 0x1ac)
OD_ADDRESS(0x71e100, 0x199)
DC_LOC(110, 52)
void VWDrawSprite(CSprite* srcIcon, NewmapCell* thisCell, int frame, int x, int y, int z)
{
    int offset = (ADV_TILE_SIZE - giViewWorldScaleFloat) / 2.0f;
    int baseX = x - offset;
    int baseY = y - offset;

    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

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
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > ADVENTURE_VIEW_HEIGHT)
        tileh = ADVENTURE_VIEW_HEIGHT - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    int owner = NO_PLAYER;
    if (thisCell->type == HERO)
        owner = gpGame->GetHero(thisCell->extraInfo)->playerOwner;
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

// Retail bug: Both loops select the next source row using the current
// index. At 16 pixels per tile, an unclipped tile samples like this.
//
//   Destination       0  1  2  3  ...  14 15
//   Source column     0  2  4  6  ...  28 30
//   Source row        0  0  2  4  ...  26 28
VA(0x005f9d90, 0x13C)
DC_ADDRESS(0x1968d0, 0x148)
MAC_ADDRESS(0x204d18, 0x188)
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
    sourceBufferLineStart = memoryBuffer->GetMap();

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
            memoryBuffer->GetMap() + scaleLine[y] * Mwidth;
        screenBufferLineStart += Swidth;
    }
}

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
VA(0x005f7500, 0x3F7)
DC_ADDRESS(0x19308c, 0x34c)
MAC_ADDRESS(0x203150, 0x530)
OD_ADDRESS(0x71e300, 0x36e)
DC_LOC(265, 77)
void advManager::VWDrawHeroPart(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellX = part % HERO_BOAT_COLUMNS;
    int heroCellY = part / HERO_BOAT_COLUMNS;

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

VA(0x005f7900, 0x3F7)
DC_ADDRESS(0x1933d8, 0x34c)
MAC_ADDRESS(0x203680, 0x530)
OD_ADDRESS(0x71e750, 0x36e)
DC_LOC(346, 77)
void advManager::VWDrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellX = part % HERO_BOAT_COLUMNS;
    int heroCellY = part / HERO_BOAT_COLUMNS;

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

VA(0x005f7d00, 0x1E1)
DC_ADDRESS(0x193724, 0x1a8)
MAC_ADDRESS(0x203bb0, 0x298)
OD_ADDRESS(0x71eba0, 0x18a)
DC_LOC(427, 33)
void advManager::VWDrawBoatPart(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellX = part % HERO_BOAT_COLUMNS;
    int boatCellY = part / HERO_BOAT_COLUMNS;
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

VA(0x005f7ef0, 0x1E1)
DC_ADDRESS(0x1938cc, 0x1a8)
MAC_ADDRESS(0x203e48, 0x298)
OD_ADDRESS(0x71ed90, 0x18a)
DC_LOC(464, 34)
void advManager::VWDrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX, int baseY, int tilex, int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellX = part % HERO_BOAT_COLUMNS;
    int boatCellY = part / HERO_BOAT_COLUMNS;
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

        int baseX = destX * giViewWorldScale + iVWXPixelOffset;
        int baseY = destY * giViewWorldScale + iVWYPixelOffset;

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
        }
    }
}

// Draw an object's cells in height order. Hero and boat parts share
// these layers so scenery can cover part of the sprite.
VA(0x005f82e0, 0x8F1)
DC_ADDRESS(0x193c74, 0x778)
MAC_ADDRESS(0x20435c, 0x9bc)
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

    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;

    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
    int drewSomething = 0;

    if (thisCell->ObjectCellList.size() > 0) {
        // View World stops one layer short of the adventure map.
        for (unsigned row = 0; row < OBJECT_DRAW_LAYER_LAST; ++row) {
            for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell =
                    &thisCell->ObjectCellList[numObj];
                if (objCell->Height == row) {
                    CObjectType* objType =
                        &map->ObjectTypes[
                            map->Objects[objCell->ObjectIndex].TypeID];
                    CSprite* SprPtr = map->Sprites[
                        map->Objects[objCell->ObjectIndex].TypeID];
                    // Dead in retail (never read; SoD 3.1 /Od 0x71f300, unconfirmed in Complete):
                    // The sprite and type lookups already use this index.
                    int objectTypeIndex =
                        map->Objects[objCell->ObjectIndex].TypeID;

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
                int partLow;
                int partHigh;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = HERO_BOAT_COLUMNS - 1;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = HERO_BOAT_COLUMNS;
                    partHigh = HERO_BOAT_PARTS - 1;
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
                    boatPartHigh = HERO_BOAT_COLUMNS - 1;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    boatPartLow = HERO_BOAT_COLUMNS;
                    boatPartHigh = HERO_BOAT_PARTS - 1;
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
            int partHigh = HERO_BOAT_PARTS - 1;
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
            int boatPartHigh = HERO_BOAT_PARTS - 1;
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
        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

// Draw all the shadows in one pass before drawing any of the objects.
VA(0x005f8be0, 0x636)
DC_ADDRESS(0x1943ec, 0x462)
MAC_ADDRESS(0x204ea0, 0x5e4)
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

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;

    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    int drewSomething = 0;
    // Retail bug: a shadow only darkens what is already in the buffer. The
    // buffer is empty here and empty pixels are not copied to the screen,
    // so View World never shows the shadows of objects.
    ZeroMemory(memoryBuffer->GetMap(),
               memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    for (int numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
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
        int partLow = 0;
        int partHigh = HERO_BOAT_PARTS - 1;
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
        int boatPartHigh = HERO_BOAT_PARTS - 1;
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
        VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

VA(0x005f9220, 0x38A)
DC_ADDRESS(0x194850, 0x17c)
MAC_ADDRESS(0x205484, 0x2cc)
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

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

VA(0x005f95b0, 0x38B)
DC_ADDRESS(0x1949cc, 0x17c)
MAC_ADDRESS(0x205750, 0x2cc)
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

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
}

VA(0x005f9940, 0x44A)
DC_ADDRESS(0x194b48, 0x284)
MAC_ADDRESS(0x205a1c, 0x4dc)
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

    // Dead in retail (never read; SoD 3.1 /Od 0x720fc0, unconfirmed in Complete):
    // The visibility tests only use the coordinates.
    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    // Retail bug: this leaves for every unexplored tile, so the cloud edges
    // below are never drawn without the terrain spell. The explored part
    // ends in hard black steps.
    if (!(GetMapExtra(srcX, srcY, z) & playerBit)) {
        if (!iVWTerrains) {
            return;
        }
    }

    int lookup = 0;
    bool drawShroud = false;
    bool bCloudFlip = false;

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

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
            ZeroMemory(memoryBuffer->GetMap(),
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
            ZeroMemory(memoryBuffer->GetMap(),
                   memoryBuffer->GetHeight() * memoryBuffer->GetPitch());
            cloudIcons->DrawShroudTile(
                lookup - 1, tilex, tiley, tilew, tileh, memoryBuffer, 0, 0,
                bCloudFlip, false);
            VWScaleToScreenBuffer(baseX, baseY + ADVENTURE_SCREEN_Y);
        }
    }
}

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

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    memset(memoryBuffer->GetMap(), 0,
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

    baseX = destX * giViewWorldScale + iVWXPixelOffset;
    baseY = destY * giViewWorldScale + iVWYPixelOffset;
    int tilex = 0;
    int tiley = 0;
    int tilew = ADV_TILE_SIZE;
    int tileh = ADV_TILE_SIZE;

    // Dead in retail (never reached; SoD 3.1 /Od 0x7216d0, confirmed in Complete):
    // The entry guard rejects off-map cells before the border is drawn.
    // DrawGround shows the frame layout for edg.def.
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

VA(0x005fa600, 0x1726)
DC_ADDRESS(0x1952b8, 0x80c)
MAC_ADDRESS(0x2067dc, 0x2594)
OD_ADDRESS(0x721b10, 0x1a68)
DC_LOC(1307, 86)
TViewWorldWindow::TViewWorldWindow()
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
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

    int firstFrame = gpGame->GetLocalPlayerGamePos() * VW_SYMBOLS_PER_PLAYER;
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

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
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

    // Retail bug: The constructor reads origin.z before init sets it. The
    // Surface button can stay visible on a map without an underground. A
    // click on it brings up the Underground button, and that one draws a
    // level that does not exist.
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
VA(0x005fc240, 0x274)
DC_ADDRESS(0x195d30, 0x2ca)
MAC_ADDRESS(0x20929c, 0x514)
OD_ADDRESS(0x724320, 0x358)
DC_LOC(1496, 51)
void TViewWorldWindow::init(type_point new_center, bool updateFlag)
{
    viewable_width = advManager::ADVENTURE_SCREEN_WIDTH / giViewWorldScale;
    viewable_height = advManager::ADVENTURE_SCREEN_HEIGHT / giViewWorldScale;
    float iSkipLevel = ADV_TILE_SIZE / giViewWorldScaleFloat;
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

    // Center the map across all 608 pixels. Drawing clips to [8,600).
    // For a small map at the middle zoom, all 36 columns fit.
    //
    //   0     8       106                 502       600   608
    //   |     |        +-------------------+         |     |
    //   |     | margin | 36 * 11 = 396 px  | margin  |     |
    iVWXPixelOffset = (advManager::ADVENTURE_SCREEN_WIDTH - viewable_width * giViewWorldScale) >> 1;
    iVWYPixelOffset = (advManager::ADVENTURE_SCREEN_HEIGHT - viewable_height * giViewWorldScale) >> 1;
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
    int x;
    int y;

    gpWindowManager->screenBitmap->FillRect(
        ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
        ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT, 0);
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

VA(0x005fc7a0, 0x147)
DC_ADDRESS(0x196228, 0xd4)
MAC_ADDRESS(0x209ac0, 0x178)
OD_ADDRESS(0x724be0, 0x11a)
DC_LOC(1646, 24)
void TViewWorldWindow::update_view_world(message& msg)
{
    message msg2;
    int i;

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

    // Retail bug: the upper limits assume two radar pixels per tile, as on
    // a 72 by 72 map. Larger maps are limited again below. On a 36 by 36
    // map at the closest zoom, dragging past the bottom of the radar shows
    // the top of the map instead of the bottom.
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
    gpWindowManager->UpdateScreen(
        ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
        ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT);
}

// While dragging the radar, use the last mouse position received on
// each pass through the input queue.
VA(0x005fcb10, 0x37F)
DC_ADDRESS(0x1964dc, 0x3f4)
MAC_ADDRESS(0x209ee0, 0x464)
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
