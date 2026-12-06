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

float giViewWorldScaleFloat = 11.84f;
int giViewWorldScale = 11;
bool iVWMines;
bool iVWTerrains;
bool iVWResources;
// The half-extents init derives from the two viewable dimensions and the
// three view-world readers below consume.
static int iVWCenterOffsetH;
static int iVWCenterOffsetW;
int scaleLine[32];
bool iVWArtifacts;
TSkillMastery eVWLevel;
bool iVWTowns;
// Complete centers the scaled map in a 608 x 544 viewport.
int g_viewportLeftMargin;
int g_viewportTopMargin;
CSprite* csVWIcons;
Bitmap16Bit* memoryBuffer;
bool iVWHeroes;

// The magic-number float-to-int conversion.
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    double adjusted = d;
    adjusted = *reinterpret_cast<const float*>(&magic) + adjusted;
    return *reinterpret_cast<long*>(&adjusted);
}

// The view-world symbol blit, shared by all five VWDrawSymbols arms.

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

inline void VWClipScaleToScreenBuffer(int destX, int destY)
{
    if (destX + giViewWorldScale < ADVENTURE_VIEW_LEFT
        || destX >= ADVENTURE_VIEW_RIGHT)
        return;
    if (destY + giViewWorldScale < ADVENTURE_VIEW_TOP
        || destY >= ADVENTURE_VIEW_BOTTOM)
        return;

    int Mwidth = memoryBuffer->GetWidth();
    int Swidth = gpWindowManager->screenBitmap->GetWidth();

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
        sourceBufferLineStart = memoryBuffer->GetMap(0, 0);
        sourceBufferLineStart += Mwidth * scaleLine[y];
        screenBufferLineStart += Swidth;
    }
}

inline void VWScaleToScreenBuffer(int destX, int destY)
{
    if (destX < ADVENTURE_VIEW_LEFT
        || destX + giViewWorldScale >= ADVENTURE_VIEW_RIGHT
        || destY < ADVENTURE_VIEW_TOP
        || destY + giViewWorldScale >= ADVENTURE_VIEW_BOTTOM) {
        VWClipScaleToScreenBuffer(destX, destY);
        return;
    }

    int Mwidth = memoryBuffer->GetWidth();
    int Swidth = gpWindowManager->screenBitmap->GetWidth();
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
            memoryBuffer->GetMap(0, 0) + Mwidth * scaleLine[y];
        screenBufferLineStart += Swidth;
    }
}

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

void advManager::VWDrawSymbols(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    if (!thisCell->is_trigger)
        return;

    bool explored =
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

void advManager::VWDrawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    int baseX = destX * giViewWorldScale + g_viewportLeftMargin,
        baseY = destY * giViewWorldScale + g_viewportTopMargin;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero =
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    bool foundBoat =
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
                if (objCell->Height == row) {
                    CObjectType* objType =
                        &map->ObjectTypes[
                            map->Objects[objCell->ObjectIndex].TypeID];
                    CSprite* SprPtr = map->Sprites[
                        map->Objects[objCell->ObjectIndex].TypeID];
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

                        SprPtr->DrawAdvObjWithFlag(
                            (animCtr
                             + map->Objects[objCell->ObjectIndex]
                                   .frameOffset)
                                % SprPtr->GetNumFrames(0),
                            (objType->Width - objCell->CellX - 1) * 32,
                            (objType->Height - objCell->CellY - 1) * 32,
                            32, 32, memoryBuffer, 0, 0,
                            gGamePalette->Palette[64 + owner], false);
                    } else {
                        SprPtr->DrawAdvObj(
                            (animCtr
                             + map->Objects[objCell->ObjectIndex]
                                   .frameOffset)
                                % SprPtr->GetNumFrames(0),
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
// split - the two TDrawParts arrays cleared six entries at a time, the two
// ScanForHeroOrBoat calls, the drawCells/suppressDraw pair, and the `part <=
// 5` bound on both part loops. Like the full-size twins it keeps the
// tilex/tiley/tilew/tileh window (fixed at the scratch tile here) and names
// each part loop's partLow/partHigh bounds. The scale is read through a const
// reference as in VWDrawRoad.
void advManager::VWDrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();

    int explored = GetMapExtra(srcX, srcY, z) & playerBit;

    const int& scale = giViewWorldScale;
    int baseX = destX * scale + g_viewportLeftMargin;
    int baseY = destY * scale + g_viewportTopMargin;

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero =
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    bool foundBoat =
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
            tilex + (objType->Width - objCell->CellX - 1) * 32,
            tiley + (objType->Height - objCell->CellY - 1) * 32,
            tilew, tileh, memoryBuffer, 0, 0, false);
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
        int part;
        int partHigh;
        int partLow;

        partLow = 0;
        partHigh = 5;
        for (part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid) {
                drewSomething = 1;
                VWDrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
            }
        }
    }

    if (foundBoat && explored) {
        int boatPart;
        int boatPartHigh;
        int boatPartLow;

        boatPartLow = 0;
        boatPartHigh = 5;
        for (boatPart = boatPartLow; boatPart <= boatPartHigh; ++boatPart) {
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

// The scaled river layer. The flip fields feed DrawTile directly.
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
// tested bitfield, the tileset array and the two flip bits (4 and 5 instead
// of 2 and 3). The scale is read through a const reference.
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

    const int& scale = giViewWorldScale;
    int baseX = destX * scale + g_viewportLeftMargin;
    int baseY = destY * scale + g_viewportTopMargin;

    memset(memoryBuffer->GetMap(0, 0), 0,
           memoryBuffer->GetHeight() * memoryBuffer->GetPitch());

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, 0, 0, 32, 32, memoryBuffer, 0, 0,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);

    VWScaleToScreenBuffer(baseX, baseY + 8);
}

// Windows uses ZeroMemory.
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

    const int scale = giViewWorldScale;
    int baseX = destX * scale + g_viewportLeftMargin;
    int baseY = destY * scale + g_viewportTopMargin;

    bool drawShroud;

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

void VWClipScaleToScreenBuffer(int destX, int destY);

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
// bodies. The two guard returns (1176, 1186) have one scope each and stay
// unbraced.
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

    // The guard above already returned for every cell outside the map,
    // so this border arm never runs (and its last test bounds srcX by
    // MAP_HEIGHT).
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
    Widgets.push_back(new button(
        612, 538, 66, 32, PUZZLE_ID, "VWPuz.def", 0, 1, false, KEYCODE_P, 2));

    m_undergroundButton = new type_func_button(
        686, 538, 32, 32, -1, "iam010.def",
        viewWorldUndergroundHandler, 0, 1);
    m_surfaceButton = new type_func_button(
        686, 538, 32, 32, -1, "iam003.def",
        viewWorldSurfaceHandler, 0, 1);
    Widgets.push_back(m_undergroundButton);
    Widgets.push_back(m_surfaceButton);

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
void TViewWorldWindow::init(type_point new_center, bool updateFlag)
{
    int i;

    viewable_width = 608 / giViewWorldScale;
    viewable_height = 544 / giViewWorldScale;
    float iSkipLevel = 32.0f / giViewWorldScaleFloat;
    for (i = 0; i < giViewWorldScale; i++)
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

// This ordinary method's only source operation is the five-argument
// adventure repaint.
void TViewWorldWindow::draw_window()
{
    gpAdvManager->VWCompleteDraw(origin.x, origin.y, origin.z,
                                viewable_width, viewable_height);
}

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

void TViewWorldWindow::update_radar(int mrx, int mry, float fRadarDivisor)
{
    const widget* radar = gpAdvManager->advWindow->RadarWidget;
    int rx = radar->x;
    int ry = radar->y;
    int rw = radar->width;
    int rh = radar->height;

    // The upper clamps use two radar pixels per tile, the radar's scale only
    // for a 72x72 map; the origin clamps below absorb it.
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
                gpWindowManager->FadeScreen(1, 4, false);
                gpAdvManager->ViewPuzzle();
                gpWindowManager->FadeScreen(1, 4, false);
                gpAdvManager->RedrawAdvScreen(false, false);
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
