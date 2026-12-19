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
DATA(0x00641140)
static const TLineShape g_rmgRiverPatterns[13] = {
    LINE_SE, LINE_SE, LINE_SE, LINE_SE,
    LINE_CROSS, LINE_ESW, LINE_ESW, LINE_NES,
    LINE_NES, LINE_NS, LINE_NS, LINE_EW,
    LINE_EW
};
// Evidence: The name is fitted to the .bss order. Loki keeps this table
// private.
DATA(0x0069E5D0)
TLineTilesetTraits g_rmgRiverLineTileTraits(13, g_rmgRiverPatterns);

VA_COMPGEN(0x0055ED70, 0x1D, STATIC_CTOR, g_rmgRiverLineTileTraits)

VA_COMPGEN(0x0055ED90, 0x0A, STATIC_DTOR, g_rmgRiverLineTileTraits)

TRiverOp::TRiverOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

VA(0x0055eda0, 0x07)
TRiverOp::~TRiverOp()
{
}

// All river types use the same pattern table, so the argument is ignored.
VA(0x0055edb0, 0x08)
MAC_ADDRESS(0x253ad8, 0x8)
VA_AT(h3maped, 0x004b3bb5, 0x08)
const TLineTilesetTraits& TRiverOp::getTilesetTraits(unsigned int) const
{
    return g_rmgRiverLineTileTraits;
}

VA(0x0055edc0, 0x36)
MAC_ADDRESS(0x253ae0, 0x54)
void TRiverOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    assert(cellInfo.m_type >= 0 && cellInfo.m_type < kNumRiverTypes);
    m_adapter->setTileRiverInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRiverType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

MAC_ADDRESS(0x253b34, 0x30)
void TRiverOp::_setCellType(const TTilePoint& point, unsigned int type)
{
    assert(type >= 0 && type < kNumRiverTypes);
    m_adapter->setTileRiverType(point, static_cast<TRiverType>(type));
}

// Roads and rivers cannot be painted over water or rock terrain.
VA(0x0055ee00, 0x28)
MAC_ADDRESS(0x253b64, 0x44)
bool TRiverOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

MAC_ADDRESS(0x253ba8, 0x88)
void TRiverOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    assert(pCellInfo != NULL);
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRiverInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

VA(0x0055ee30, 0x13)
MAC_ADDRESS(0x253c30, 0x30)
unsigned int TRiverOp::_getCellType(const TTilePoint& point) const
{
    return m_adapter->getTileRiverType(point);
}

VA(0x0055ee50, 0x76)
MAC_ADDRESS(0x253c60, 0x6c)
VA_AT(h3maped, 0x004b3c4e, 0x61)
TRiverPlacementOp::TRiverPlacementOp(
    TRiverOp::TAbstractMap* newAdapter,
    TRiverType newRiverType,
    const TTilePoint& newStart)
    : TRiverOp(newAdapter),
      m_walker(this, newRiverType, newStart)
{
}

VA_COMPGEN(0x0055eed0, 0x21, SCALAR_DELETING_DTOR, TRiverPlacementOp)

MAC_ADDRESS(0x253ccc, 0x60)
VA_AT(h3maped, 0x004b3ccb, 0x07)
TRiverPlacementOp::~TRiverPlacementOp()
{
}

VA_AT(h3maped, 0x004b3cd2, 0x63)
void TRiverEraseOp::onTerrainTypeChanged(TRiverOp::TAbstractMap* map, const TTilePoint& point)
{
    TRiverType riverType = map->getTileRiverType(point);
    TTerrainType terrain = map->getTileTerrainType(point);
    if (riverType != eRiverNone && (terrain == eTerrainWater || terrain == eTerrainRock)) {
        TRiverEraseOp eraseOp(map);
        eraseOp(point.x(), point.y(), 1, 1);
    }
}

VA_AT(h3maped, 0x004b3d3c, 0x5b)
TRiverEraseOp::TRiverEraseOp(TRiverOp::TAbstractMap* newAdapter)
    : TRiverOp(newAdapter),
      m_eraser(this)
{
}
