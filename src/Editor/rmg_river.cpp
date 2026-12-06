// rmg_river.cpp - the random-map generator's river placement operation, and
// the map editor's river erase operation, which the game links unreferenced.

#include "rmg.h"
#include "rmg_terrain.h"
#include "lineplacement.h"
#include "tiles.h"

static const TLineShape g_rmgRiverPatterns[13] = {
    LINE_SE, LINE_SE, LINE_SE, LINE_SE,
    LINE_CROSS, LINE_ESW, LINE_ESW, LINE_NES,
    LINE_NES, LINE_NS, LINE_NS, LINE_EW,
    LINE_EW
};
TLineTilesetTraits g_rmgRiverPatternTable(13, g_rmgRiverPatterns);

TRiverPlacementOp::~TRiverPlacementOp()
{
}

// All river types use the same pattern table, so the argument is ignored.
const TLineTilesetTraits& TRiverOp::getTilesetTraits(u32) const
{
    return g_rmgRiverPatternTable;
}

void TRiverOp::setTile(const TTilePoint& point, const TRmgTerrainTile& tile)
{
    TRmgTerrainTile snapshot(tile.m_terrain, tile.m_frame);
    snapshot.m_flipX = tile.m_flipX;
    snapshot.m_flipY = tile.m_flipY;
    m_adapter->setTile(point, snapshot);
}

void TRiverOp::setLineType(const TTilePoint& point, s32 value)
{
    m_adapter->setLineType(point, value);
}

void TRiverOp::getTile(const TTilePoint& point, TRmgTerrainTile& tile)
{
    TRmgTerrainTile snapshot = m_adapter->getTile(point);
    tile = snapshot;
}

// Roads and rivers cannot be painted over water or rock terrain.
s32 TRiverOp::isBlocked(const TTilePoint& point)
{
    s32 terrain = m_adapter->getTerrain(point);
    if (terrain == eTerrainWater || terrain == eTerrainRock)
        return 1;
    return 0;
}

s32 TRiverOp::getLineType(const TTilePoint& point)
{
    return m_adapter->getLineType(point);
}

TRiverPlacementOp::TRiverPlacementOp(
    TRiverOp::TAbstractMap* newAdapter,
    s32 newRiverType,
    const TTilePoint& newStart)
    : TRiverOp(newAdapter),
      m_walker(this, newRiverType, newStart)
{
}

void TRiverEraseOp::onTerrainTypeChanged(TRiverOp::TAbstractMap* map, const TTilePoint& point)
{
    s32 riverType = map->getLineType(point);
    s32 terrain = map->getTerrain(point);
    if (riverType != 0 && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRiverEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

TRiverEraseOp::TRiverEraseOp(TRiverOp::TAbstractMap* newAdapter)
    : TRiverOp(newAdapter),
      m_eraser(this)
{
}
