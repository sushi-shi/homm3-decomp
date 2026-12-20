// Road tiles and the operations that paint and erase them.
#include "va.h"

#include "lineplacement.h"
#include <assert.h>
#include "terrain.h"
#include "terrain_type.h"

// The shape of each of a road tileset's seventeen frames:
//
//   frame   0 1   2 3 4 5      6 7   8 9   10 11  12 13  14     15     16
//   shape   SE    SE_VARIANT   NES   ESW   NS     EW     END_S  END_E  CROSS
static const TLineShape g_rmgRoadPatterns[17] = {
    LINE_SE, LINE_SE, LINE_SE_VARIANT, LINE_SE_VARIANT,
    LINE_SE_VARIANT, LINE_SE_VARIANT, LINE_NES, LINE_NES,
    LINE_ESW, LINE_ESW, LINE_NS, LINE_NS,
    LINE_EW, LINE_EW, LINE_END_S, eLS_e,
    LINE_CROSS
};
TLineTilesetTraits g_rmgRoadLineTileTraits(17, g_rmgRoadPatterns);

TRoadOp::TRoadOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

TRoadOp::~TRoadOp()
{
}

// All road types share one tileset.
const TLineTilesetTraits& TRoadOp::getTilesetTraits(unsigned int) const
{
    return g_rmgRoadLineTileTraits;
}

void TRoadOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    assert(cellInfo.m_type >= 0 && cellInfo.m_type < kNumRoadTypes);
    m_adapter->setTileRoadInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRoadType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

void TRoadOp::_setCellType(const TTilePoint& point, unsigned int type)
{
    assert(type >= 0 && type < kNumRoadTypes);
    m_adapter->setTileRoadType(point, static_cast<TRoadType>(type));
}

// Roads and rivers cannot be painted over water or rock.
bool TRoadOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

void TRoadOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    assert(pCellInfo != NULL);
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRoadInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

unsigned int TRoadOp::_getCellType(const TTilePoint& point) const
{
    return m_adapter->getTileRoadType(point);
}

TRoadPlacementOp::TRoadPlacementOp(
    TRoadOp::TAbstractMap* newAdapter,
    TRoadType newRoadType,
    const TTilePoint& newStart)
    : TRoadOp(newAdapter),
      m_walker(this, newRoadType, newStart)
{
}

TRoadPlacementOp::~TRoadPlacementOp()
{
}

void TRoadEraseOp::onTerrainTypeChanged(TRoadOp::TAbstractMap* map, const TTilePoint& point)
{
    TRoadType roadType = map->getTileRoadType(point);
    TTerrainType terrain = map->getTileTerrainType(point);
    if (roadType != eRoadNone && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRoadEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

TRoadEraseOp::TRoadEraseOp(TRoadOp::TAbstractMap* newAdapter)
    : TRoadOp(newAdapter),
      m_eraser(this)
{
}
