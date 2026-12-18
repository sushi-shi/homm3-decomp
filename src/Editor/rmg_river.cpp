// rmg_river.cpp - the random-map generator's river placement operation,
// and the map editor's river erase operation (h3maped RiverPlacement.cpp,
// 0x4b3b8e..0x4b3dcf), which the game links unreferenced.
//
// Retail keeps the river pattern table's initializer and cleanup and the
// river operation together at 0x55ed70..0x55eef1, after resourcemanager's
// code: one object of its own in the original link order. The original file
// name is unknown. The pattern table's shared constructor and destructor stay
// out of line in rmg_support.cpp, so the cleanup keeps its destructor call.
#include "va.h"

#include "lineplacement.h"
#include "homm3_int.h"
#include "terrain.h"
#include "terrain_type.h"

// Complete-only pattern globals: retail cinit 0x55ed70/0x55f2f0 passes the
// array and count to the shared support constructor, then registers cleanup
// at 0x55ed90/0x55f310. Both cleanups retain the support destructor. Defining
// these beside that destructor instead expands delete into the callbacks;
// keep the ordinary library boundary, with no inline controls or new helpers.
DATA(0x00641140)
static const TLineShape g_rmgRiverPatterns[13] = {
    LINE_SE, LINE_SE, LINE_SE, LINE_SE,
    LINE_CROSS, LINE_ESW, LINE_ESW, LINE_NES,
    LINE_NES, LINE_NS, LINE_NS, LINE_EW,
    LINE_EW
};
// Name chosen for its .bss bucket (the game's walk puts it between the
// Snow and Rough masks); no native spelling (Loki keeps the
// object private).
DATA(0x0069E5D0)
TLineTilesetTraits g_rmgRiverLineTileTraits(13, g_rmgRiverPatterns);

VA_COMPGEN(0x0055ED70, 0x1D, STATIC_CTOR, g_rmgRiverLineTileTraits)

VA_COMPGEN(0x0055ED90, 0x0A, STATIC_DTOR, g_rmgRiverLineTileTraits)

TRiverOp::TRiverOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

// The base constructor emits the first table (0x641174), the painter
// the second (0x641190).
// ~TRiverPlacementOp behind the constructor has the same seven bytes; the
// game keeps this copy, the map editor that one (0x4b3ccb).
VA(0x0055eda0, 0x07)
TRiverOp::~TRiverOp()
{
}

// All river types use the same pattern table, so the argument is ignored.
VA(0x0055edb0, 0x08)
MAC_ADDRESS(0x253ad8, 0x8)  // vtables 0x641174/0x641190; Complete-only
VA_AT(h3maped, 0x004b3bb5, 0x08)
const TLineTilesetTraits& TRiverOp::getTilesetTraits(u32) const
{
    return g_rmgRiverLineTileTraits;
}

VA(0x0055edc0, 0x36)
MAC_ADDRESS(0x253ae0, 0x54) // anchor-vtable 0x641174/0x641190/0x6411f0/0x64120c +4
void TRiverOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    m_adapter->setTileRiverInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRiverType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

MAC_ADDRESS(0x253b34, 0x30)
void TRiverOp::_setCellType(const TTilePoint& point, u32 type)
{
    m_adapter->setTileRiverType(point, static_cast<TRiverType>(type));
}

// Roads and rivers cannot be painted over water or rock terrain.
VA(0x0055ee00, 0x28)
MAC_ADDRESS(0x253b64, 0x44)  // vtables 0x641174/0x641190/0x6411f0/0x64120c
bool TRiverOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

MAC_ADDRESS(0x253ba8, 0x88)
void TRiverOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRiverInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

VA(0x0055ee30, 0x13)
MAC_ADDRESS(0x253c30, 0x30)
u32 TRiverOp::_getCellType(const TTilePoint& point) const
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
    if (riverType != 0 && (terrain == eTerrainWater || terrain == eTerrainRock)) {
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
