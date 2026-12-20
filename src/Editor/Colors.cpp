// The terrain and player colours of the mini map and the palettes.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "csprite.h"
#include "palette.h"
#include "resourcemanager.h"
#include "terrain_type.h"
#include "Editor/Colors.h"
#include "Editor/Tile.h"

// Palette entries: each ground tileset's sprite keeps its mini-map colours
// of open ground and of obstacles at 8 and 9; game.pal keeps the player
// colours from 63 on.
const unsigned char kGroundColorIndex = 8;
const unsigned char kObstacleColorIndex = 9;
const unsigned char kFirstPlayerColorIndex = 63;
const char kPlayerPaletteName[] = "game.pal";

namespace {
TTerrainColors aTerrainColorsImp[kNumTerrainTypes];
unsigned short aPlayerColorImp[kNumPlayerColors];
}

const TTerrainColors* akTerrainColors = aTerrainColorsImp;
const unsigned short* akPlayerColor = aPlayerColorImp;

void initColors()
{
    for (unsigned int tilesetNum = 0; tilesetNum < kNumTerrainTypes; tilesetNum++) {
        assert(akGroundTilesetTraits[tilesetNum].m_pSprite != NULL);
        const unsigned short* aColors = akGroundTilesetTraits[tilesetNum].m_pSprite->GetPalette();
        assert(aColors != NULL);
        aTerrainColorsImp[tilesetNum].m_color = aColors[kGroundColorIndex];
        aTerrainColorsImp[tilesetNum].m_obstacleColor = aColors[kObstacleColorIndex];
    }
    TPalette16* pPalette = ResourceManager::GetPalette(kPlayerPaletteName);
    if (!pPalette)
        throw TRuntimeError();
    for (unsigned int i = 0; i < kNumPlayerColors; i++)
        aPlayerColorImp[i] = pPalette->Palette[i + kFirstPlayerColorIndex];
    ResourceManager::Dispose(pPalette);
}
