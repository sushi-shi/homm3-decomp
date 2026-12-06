// rmg_road.cpp - the random-map generator's road placement operation, and
// the map editor's road erase operation, which the game links unreferenced.

#include "rmg.h"
#include "rmg_terrain.h"
#include "lineplacement.h"
#include "tiles.h"

static const TLineShape g_rmgRoadPatterns[17] = {
    LINE_SE, LINE_SE, LINE_SE_VARIANT, LINE_SE_VARIANT,
    LINE_SE_VARIANT, LINE_SE_VARIANT, LINE_NES, LINE_NES,
    LINE_ESW, LINE_ESW, LINE_NS, LINE_NS,
    LINE_EW, LINE_EW, LINE_END_S, eLS_e,
    LINE_CROSS
};
TLineTilesetTraits g_rmgRoadPatternTable(17, g_rmgRoadPatterns);

// The road painter's first virtual slot returns that table.
const TLineTilesetTraits& TRoadOp::getTilesetTraits(u32) const
{
    return g_rmgRoadPatternTable;
}

void TRoadOp::setTile(const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgTerrainTile snapshot(tile.m_terrain, tile.m_frame);
    snapshot.m_flipX = tile.m_flipX;
    snapshot.m_flipY = tile.m_flipY;
    m_adapter->setTile(point, snapshot);
}

s32 TRoadOp::isBlocked(const TTilePoint& point)
{
    s32 terrain = m_adapter->getTerrain(point);
    if (terrain == eTerrainWater || terrain == eTerrainRock)
        return 1;
    return 0;
}

void TRoadOp::setLineType(const TTilePoint& point, s32 value)
{
    m_adapter->setLineType(point, value);
}

void TRoadOp::getTile(const TTilePoint& point, TRmgTerrainTile& tile)
{
    TRmgTerrainTile snapshot = m_adapter->getTile(point);
    tile = snapshot;
}

s32 TRoadOp::getLineType(const TTilePoint& point)
{
    return m_adapter->getLineType(point);
}

TRoadPlacementOp::TRoadPlacementOp(
    TRoadOp::TAbstractMap* newAdapter,
    s32 newRoadType,
    const TTilePoint& newStart)
    : TRoadOp(newAdapter),
      m_walker(this, newRoadType, newStart)
{
}

// Its 33 bytes call the destructor, test the deleting flag, conditionally
// release this, and return the original object pointer.

// The road builder constructs this parallel hierarchy.
TRoadPlacementOp::~TRoadPlacementOp()
{
}

void TRoadEraseOp::onTerrainTypeChanged(TRoadOp::TAbstractMap* map, const TTilePoint& point)
{
    s32 roadType = map->getLineType(point);
    s32 terrain = map->getTerrain(point);
    if (roadType != 0 && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRoadEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

TRoadEraseOp::TRoadEraseOp(TRoadOp::TAbstractMap* newAdapter)
    : TRoadOp(newAdapter),
      m_eraser(this)
{
}
