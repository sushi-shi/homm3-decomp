// River tiles and the operations that paint and erase them.
#include "va.h"

#include "lineplacement.h"
#include <assert.h>
#include "terrain.h"
#include "terrain_type.h"

// The shape of each of a river tileset's thirteen frames. Rivers have no
// end or variant frames:
//
//   frame   0 1 2 3   4      5 6   7 8   9 10   11 12
//   shape   SE        CROSS  ESW   NES   NS     EW
static const TLineShape g_rmgRiverPatterns[13] = {
    LINE_SE, LINE_SE, LINE_SE, LINE_SE,
    LINE_CROSS, LINE_ESW, LINE_ESW, LINE_NES,
    LINE_NES, LINE_NS, LINE_NS, LINE_EW,
    LINE_EW
};
TLineTilesetTraits g_rmgRiverLineTileTraits(13, g_rmgRiverPatterns);

TRiverOp::TRiverOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

TRiverOp::~TRiverOp()
{
}

// All river types use the same pattern table, so the argument is ignored.
const TLineTilesetTraits& TRiverOp::getTilesetTraits(unsigned int) const
{
    return g_rmgRiverLineTileTraits;
}

void TRiverOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    assert(cellInfo.m_type >= 0 && cellInfo.m_type < kNumRiverTypes);
    m_adapter->setTileRiverInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRiverType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

void TRiverOp::_setCellType(const TTilePoint& point, unsigned int type)
{
    assert(type >= 0 && type < kNumRiverTypes);
    m_adapter->setTileRiverType(point, static_cast<TRiverType>(type));
}

// Roads and rivers cannot be painted over water or rock terrain.
bool TRiverOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

void TRiverOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    assert(pCellInfo != NULL);
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRiverInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

unsigned int TRiverOp::_getCellType(const TTilePoint& point) const
{
    return m_adapter->getTileRiverType(point);
}

TRiverPlacementOp::TRiverPlacementOp(
    TRiverOp::TAbstractMap* newAdapter,
    TRiverType newRiverType,
    const TTilePoint& newStart)
    : TRiverOp(newAdapter),
      m_walker(this, newRiverType, newStart)
{
}

TRiverPlacementOp::~TRiverPlacementOp()
{
}

void TRiverEraseOp::onTerrainTypeChanged(TRiverOp::TAbstractMap* map, const TTilePoint& point)
{
    TRiverType riverType = map->getTileRiverType(point);
    TTerrainType terrain = map->getTileTerrainType(point);
    if (riverType != eRiverNone && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRiverEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

TRiverEraseOp::TRiverEraseOp(TRiverOp::TAbstractMap* newAdapter)
    : TRiverOp(newAdapter),
      m_eraser(this)
{
}
