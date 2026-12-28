// The tileset sprites, their traits tables and palette animation, and the
// per-zoom drawing functions.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "csprite.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "terrain_type.h"
#include "Editor/Tile.h"

namespace {
void DrawTile(const CSprite* pSprite, u32 frameNum, i32 x, i32 y,
              uword* pBuffer, u32 width, u32 height,
              u32 pitch, bool bHFlip, bool bVFlip)
{
    assert(pSprite != NULL);
    u32 tileSize = akZoomTraits[eZoom100].m_tileSize;
    pSprite->DrawTile(frameNum, 0, 0, tileSize, tileSize, pBuffer, x, y,
                      width, height, pitch, bHFlip, bVFlip);
}

void DrawAdvObj(const CSprite* pSprite, u32 frameNum, i32 srcX, i32 srcY,
                u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                uword* pBuffer, u32 width, u32 height,
                u32 pitch, u16 flagColor)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjWithFlag(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                                x, y, width, height, pitch, flagColor, false);
}

void DrawAdvObjShadow(const CSprite* pSprite, u32 frameNum, i32 srcX, i32 srcY,
                      u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                      uword* pBuffer, u32 width, u32 height,
                      u32 pitch)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjShadow(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                              x, y, width, height, pitch, false);
}

void DrawTileScaled50(const CSprite* pSprite, u32 frameNum, i32 x, i32 y,
                      uword* pBuffer, u32 width, u32 height,
                      u32 pitch, bool bHFlip, bool bVFlip)
{
    assert(pSprite != NULL);
    u32 tileSize = akZoomTraits[eZoom50].m_tileSize;
    pSprite->DrawTileScaled50(frameNum, 0, 0, tileSize, tileSize, pBuffer, x, y,
                              width, height, pitch, bHFlip, bVFlip);
}

void DrawAdvObjScaled50(const CSprite* pSprite, u32 frameNum, i32 srcX, i32 srcY,
                        u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                        uword* pBuffer, u32 width, u32 height,
                        u32 pitch, u16 flagColor)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjWithFlagScaled50(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                                        x, y, width, height, pitch, flagColor);
}

void DrawAdvObjShadowScaled50(const CSprite* pSprite, u32 frameNum,
                              i32 srcX, i32 srcY,
                              u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                              uword* pBuffer, u32 width,
                              u32 height, u32 pitch)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjShadowScaled50(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                                      x, y, width, height, pitch);
}

void DrawTileScaled25(const CSprite* pSprite, u32 frameNum, i32 x, i32 y,
                      uword* pBuffer, u32 width, u32 height,
                      u32 pitch, bool bHFlip, bool bVFlip)
{
    assert(pSprite != NULL);
    u32 tileSize = akZoomTraits[eZoom25].m_tileSize;
    pSprite->DrawTileScaled25(frameNum, 0, 0, tileSize, tileSize, pBuffer, x, y,
                              width, height, pitch, bHFlip, bVFlip);
}

void DrawAdvObjScaled25(const CSprite* pSprite, u32 frameNum, i32 srcX, i32 srcY,
                        u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                        uword* pBuffer, u32 width, u32 height,
                        u32 pitch, u16 flagColor)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjWithFlagScaled25(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                                        x, y, width, height, pitch, flagColor);
}

void DrawAdvObjShadowScaled25(const CSprite* pSprite, u32 frameNum,
                              i32 srcX, i32 srcY,
                              u32 srcWidth, u32 srcHeight, i32 x, i32 y,
                              uword* pBuffer, u32 width,
                              u32 height, u32 pitch)
{
    assert(pSprite != NULL);
    pSprite->DrawAdvObjShadowScaled25(frameNum, srcX, srcY, srcWidth, srcHeight, pBuffer,
                                      x, y, width, height, pitch);
}

const char* const akGroundTilesetName[kNumTerrainTypes] = {
    "dirttl.def",
    "sandtl.def",
    "grastl.def",
    "snowtl.def",
    "swmptl.def",
    "rougtl.def",
    "subbtl.def",
    "lavatl.def",
    "watrtl.def",
    "rocktl.def",
};

// Type zero means no river or road. Sprite index zero draws type one.
const char* const akRiverTilesetName[kNumRiverTypes - 1] = {
    "clrrvr.def",
    "icyrvr.def",
    "mudrvr.def",
    "lavrvr.def",
};

const char* const akRoadTilesetName[kNumRoadTypes - 1] = {
    "dirtrd.def",
    "gravrd.def",
    "cobbrd.def",
};

// Per-tile traits: only lava tiles 65-70 and every water tile animate.
const TGroundTilesetTraits::TTileTraits akDirtTileTraits[46] = {
    { false }
};
const TGroundTilesetTraits::TTileTraits akSandTileTraits[24] = {
    { false }
};
const TGroundTilesetTraits::TTileTraits akGenericTileTraits[79] = {
    { false }
};
const TGroundTilesetTraits::TTileTraits akLavaTileTraits[79] = {
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false }, { false },
    { false }, { true }, { true }, { true }, { true }, { true }, { true }, { false },
    { false }, { false }, { false }, { false }, { false }, { false }, { false },
};
const TGroundTilesetTraits::TTileTraits akWaterTileTraits[33] = {
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },
    { true },
};
const TGroundTilesetTraits::TTileTraits akRockTileTraits[48] = {
    { false }
};

TGroundTilesetTraits aGroundTilesetTraitsImp[kNumTerrainTypes] = {
    TGroundTilesetTraits(false, 46, akDirtTileTraits),
    TGroundTilesetTraits(false, 24, akSandTileTraits),
    TGroundTilesetTraits(false, 79, akGenericTileTraits),
    TGroundTilesetTraits(false, 79, akGenericTileTraits),
    TGroundTilesetTraits(false, 79, akGenericTileTraits),
    TGroundTilesetTraits(false, 79, akGenericTileTraits),
    TGroundTilesetTraits(false, 79, akGenericTileTraits),
    TGroundTilesetTraits(true, 79, akLavaTileTraits),
    TGroundTilesetTraits(true, 33, akWaterTileTraits),
    TGroundTilesetTraits(false, 48, akRockTileTraits),
};

TRiverTilesetTraits aRiverTilesetTraitsImp[kNumRiverTypes - 1] = {
    { NULL, true },
    { NULL, false },
    { NULL, true },
    { NULL, true },
};

TRoadTilesetTraits aRoadTilesetTraitsImp[kNumRoadTypes - 1] = {
    { NULL },
    { NULL },
    { NULL },
};
}  // namespace

const TZoomTraits akZoomTraits[kNumZooms] = {
    { 32, 1, 0, DrawTile, DrawAdvObj, DrawAdvObjShadow },
    { 16, 2, 1, DrawTileScaled50, DrawAdvObjScaled50, DrawAdvObjShadowScaled50 },
    { 8, 4, 2, DrawTileScaled25, DrawAdvObjScaled25, DrawAdvObjShadowScaled25 },
};

const TGroundTilesetTraits* akGroundTilesetTraits = aGroundTilesetTraitsImp;
const TRiverTilesetTraits* akRiverTilesetTraits = aRiverTilesetTraitsImp;
const TRoadTilesetTraits* akRoadTilesetTraits = aRoadTilesetTraitsImp;

void loadTilesets()
{
    u32 tilesetNum;

    // One guard byte holds the three arrays' bits.

    static TResourcePtr<CSprite> apAutoGroundTilesetSprite[kNumTerrainTypes];
    for (tilesetNum = 0; tilesetNum < kNumTerrainTypes; tilesetNum++) {
        apAutoGroundTilesetSprite[tilesetNum] =
            TResourcePtr<CSprite>(ResourceManager::GetSprite(akGroundTilesetName[tilesetNum]));
        if (!apAutoGroundTilesetSprite[tilesetNum].get())
            throw TRuntimeError();
        assert(apAutoGroundTilesetSprite[tilesetNum]->GetNumFrames()
               == aGroundTilesetTraitsImp[tilesetNum].m_numTiles);
        aGroundTilesetTraitsImp[tilesetNum].m_pSprite = apAutoGroundTilesetSprite[tilesetNum].get();
    }

    static TResourcePtr<CSprite> apAutoRiverTilesetSprite[kNumRiverTypes - 1];
    for (tilesetNum = 0; tilesetNum < kNumRiverTypes - 1; tilesetNum++) {
        apAutoRiverTilesetSprite[tilesetNum] =
            TResourcePtr<CSprite>(ResourceManager::GetSprite(akRiverTilesetName[tilesetNum]));
        if (!apAutoRiverTilesetSprite[tilesetNum].get())
            throw TRuntimeError();
        aRiverTilesetTraitsImp[tilesetNum].m_pSprite = apAutoRiverTilesetSprite[tilesetNum].get();
    }

    static TResourcePtr<CSprite> apAutoRoadTilesetSprite[kNumRoadTypes - 1];
    for (tilesetNum = 0; tilesetNum < kNumRoadTypes - 1; tilesetNum++) {
        apAutoRoadTilesetSprite[tilesetNum] =
            TResourcePtr<CSprite>(ResourceManager::GetSprite(akRoadTilesetName[tilesetNum]));
        if (!apAutoRoadTilesetSprite[tilesetNum].get())
            throw TRuntimeError();
        aRoadTilesetTraitsImp[tilesetNum].m_pSprite = apAutoRoadTilesetSprite[tilesetNum].get();
    }
}

void animateTilesets(u32 frameNum)
{
    const i32 kWaterCycle1Begin = 229;
    const i32 kWaterCycle1End = 241;
    const i32 kWaterCycle2Begin = 242;
    const i32 kWaterCycle2End = 254;
    i32 waterCycle1Step = -(frameNum % (kWaterCycle1End - kWaterCycle1Begin));
    i32 waterCycle2Step = -(frameNum % (kWaterCycle2End - kWaterCycle2Begin));
    CSprite* pWaterSprite = aGroundTilesetTraitsImp[eTerrainWater].m_pSprite;
    pWaterSprite->ColorCycle(kWaterCycle1Begin, kWaterCycle1End - 1, waterCycle1Step);
    pWaterSprite->ColorCycle(kWaterCycle2Begin, kWaterCycle2End - 1, waterCycle2Step);

    const i32 kLavaCycleBegin = 246;
    const i32 kLavaCycleEnd = 255;
    i32 lavaCycleStep = -(frameNum % (kLavaCycleEnd - kLavaCycleBegin));
    CSprite* pLavaSprite = aGroundTilesetTraitsImp[eTerrainLava].m_pSprite;
    pLavaSprite->ColorCycle(kLavaCycleBegin, kLavaCycleEnd - 1, lavaCycleStep);

    const i32 kClearRiverCycle1Begin = 183;
    const i32 kClearRiverCycle1End = 195;
    const i32 kClearRiverCycle2Begin = 195;
    const i32 kClearRiverCycle2End = 201;
    i32 clearRiverCycle1Step = -(frameNum % (kClearRiverCycle1End - kClearRiverCycle1Begin));
    i32 clearRiverCycle2Step = -(frameNum % (kClearRiverCycle2End - kClearRiverCycle2Begin));
    CSprite* pClearRiverSprite = aRiverTilesetTraitsImp[eRiverClear - 1].m_pSprite;
    pClearRiverSprite->ColorCycle(kClearRiverCycle1Begin, kClearRiverCycle1End - 1, clearRiverCycle1Step);
    pClearRiverSprite->ColorCycle(kClearRiverCycle2Begin, kClearRiverCycle2End - 1, clearRiverCycle2Step);

    const i32 kMudRiverCycle1Begin = 228;
    const i32 kMudRiverCycle1End = 240;
    const i32 kMudRiverCycle2Begin = 183;
    const i32 kMudRiverCycle2End = 189;
    const i32 kMudRiverCycle3Begin = 240;
    const i32 kMudRiverCycle3End = 246;
    i32 mudRiverCycle1Step = -(frameNum % (kMudRiverCycle1End - kMudRiverCycle1Begin));
    i32 mudRiverCycle2Step = -(frameNum % (kMudRiverCycle2End - kMudRiverCycle2Begin));
    i32 mudRiverCycle3Step = -(frameNum % (kMudRiverCycle3End - kMudRiverCycle3Begin));
    CSprite* pMudRiverSprite = aRiverTilesetTraitsImp[eRiverMuddy - 1].m_pSprite;
    pMudRiverSprite->ColorCycle(kMudRiverCycle1Begin, kMudRiverCycle1End - 1, mudRiverCycle1Step);
    pMudRiverSprite->ColorCycle(kMudRiverCycle2Begin, kMudRiverCycle2End - 1, mudRiverCycle2Step);
    pMudRiverSprite->ColorCycle(kMudRiverCycle3Begin, kMudRiverCycle3End - 1, mudRiverCycle3Step);

    const i32 kLavaRiverCycleBegin = 240;
    const i32 kLavaRiverCycleEnd = 249;
    i32 lavaRiverCycleStep = -(frameNum % (kLavaRiverCycleEnd - kLavaRiverCycleBegin));
    CSprite* pLavaRiverSprite = aRiverTilesetTraitsImp[eRiverLava - 1].m_pSprite;
    pLavaRiverSprite->ColorCycle(kLavaRiverCycleBegin, kLavaRiverCycleEnd - 1, lavaRiverCycleStep);
}
