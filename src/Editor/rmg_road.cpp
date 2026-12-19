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
DATA(0x006411AC)
static const TLineShape g_rmgRoadPatterns[17] = {
    LINE_SE, LINE_SE, LINE_SE_VARIANT, LINE_SE_VARIANT,
    LINE_SE_VARIANT, LINE_SE_VARIANT, LINE_NES, LINE_NES,
    LINE_ESW, LINE_ESW, LINE_NS, LINE_NS,
    LINE_EW, LINE_EW, LINE_END_S, eLS_e,
    LINE_CROSS
};
// Evidence: The name is fitted to the .bss order. Loki keeps this table
// private.
DATA(0x0069E650)
TLineTilesetTraits g_rmgRoadLineTileTraits(17, g_rmgRoadPatterns);

VA_COMPGEN(0x0055F2F0, 0x1D, STATIC_CTOR, g_rmgRoadLineTileTraits)

VA_COMPGEN(0x0055F310, 0x0A, STATIC_DTOR, g_rmgRoadLineTileTraits)

TRoadOp::TRoadOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

TRoadOp::~TRoadOp()
{
}

// All road types share one tileset.
VA(0x0055f320, 0x08)
MAC_ADDRESS(0x253fc0, 0x8)
VA_AT(h3maped, 0x004b421b, 0x08)
const TLineTilesetTraits& TRoadOp::getTilesetTraits(unsigned int) const
{
    return g_rmgRoadLineTileTraits;
}

MAC_ADDRESS(0x253fc8, 0x54)
void TRoadOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    assert(cellInfo.m_type >= 0 && cellInfo.m_type < kNumRoadTypes);
    m_adapter->setTileRoadInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRoadType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

VA(0x0055f330, 0x17)
MAC_ADDRESS(0x25401c, 0x30)
void TRoadOp::_setCellType(const TTilePoint& point, unsigned int type)
{
    assert(type >= 0 && type < kNumRoadTypes);
    m_adapter->setTileRoadType(point, static_cast<TRoadType>(type));
}

// Roads and rivers cannot be painted over water or rock.
MAC_ADDRESS(0x25404c, 0x44)
bool TRoadOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

VA(0x0055f350, 0x34)
MAC_ADDRESS(0x254090, 0x88)
void TRoadOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    assert(pCellInfo != NULL);
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRoadInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

VA(0x0055f390, 0x13)
MAC_ADDRESS(0x254118, 0x30)
unsigned int TRoadOp::_getCellType(const TTilePoint& point) const
{
    return m_adapter->getTileRoadType(point);
}

VA(0x0055f3b0, 0x76)
MAC_ADDRESS(0x254148, 0x6c)
VA_AT(h3maped, 0x004b4243, 0x61)
TRoadPlacementOp::TRoadPlacementOp(
    TRoadOp::TAbstractMap* newAdapter,
    TRoadType newRoadType,
    const TTilePoint& newStart)
    : TRoadOp(newAdapter),
      m_walker(this, newRoadType, newStart)
{
}

VA_COMPGEN(0x0055f430, 0x21, SCALAR_DELETING_DTOR, TRoadPlacementOp)

VA(0x0055f460, 0x07)
MAC_ADDRESS(0x2541b4, 0x60)
VA_AT(h3maped, 0x004b42c0, 0x07)
TRoadPlacementOp::~TRoadPlacementOp()
{
}

VA_AT(h3maped, 0x004b42c7, 0x63)
void TRoadEraseOp::onTerrainTypeChanged(TRoadOp::TAbstractMap* map, const TTilePoint& point)
{
    TRoadType roadType = map->getTileRoadType(point);
    TTerrainType terrain = map->getTileTerrainType(point);
    if (roadType != eRoadNone && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRoadEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

VA_AT(h3maped, 0x004b4331, 0x5b)
TRoadEraseOp::TRoadEraseOp(TRoadOp::TAbstractMap* newAdapter)
    : TRoadOp(newAdapter),
      m_eraser(this)
{
}
