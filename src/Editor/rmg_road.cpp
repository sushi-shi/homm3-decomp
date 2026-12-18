// rmg_road.cpp - the random-map generator's road placement operation,
// and the map editor's road erase operation (h3maped RoadPlacement.cpp,
// 0x4b4020..0x4b43c4), which the game links unreferenced.
//
// Retail keeps the road pattern table's initializer and cleanup and the road
// operation together at 0x55f2f0..0x55f467, the object after the river
// operation's in the original link order. The original file name is unknown.
#include "va.h"

#include "lineplacement.h"
#include "homm3_int.h"
#include "terrain.h"
#include "terrain_type.h"

DATA(0x006411AC)
static const TLineShape g_rmgRoadPatterns[17] = {
    LINE_SE, LINE_SE, LINE_SE_VARIANT, LINE_SE_VARIANT,
    LINE_SE_VARIANT, LINE_SE_VARIANT, LINE_NES, LINE_NES,
    LINE_ESW, LINE_ESW, LINE_NS, LINE_NS,
    LINE_EW, LINE_EW, LINE_END_S, eLS_e,
    LINE_CROSS
};
// Name chosen for its .bss bucket (the game's walk puts it between the
// Swamp and Subterranean masks); no native spelling (Loki keeps the
// object private).
DATA(0x0069E650)
TLineTilesetTraits g_rmgRoadLineTileTraits(17, g_rmgRoadPatterns);

VA_COMPGEN(0x0055F2F0, 0x1D, STATIC_CTOR, g_rmgRoadLineTileTraits)

VA_COMPGEN(0x0055F310, 0x0A, STATIC_DTOR, g_rmgRoadLineTileTraits)

TRoadOp::TRoadOp(TAbstractMap* newAdapter)
    : TMapLineFilter(newAdapter->getDimensions()), m_adapter(newAdapter)
{
}

// The base constructor emits the first table (0x6411f0), the painter
// the second (0x64120c). Both destructors have the same seven bytes.
// The game and editor each keep the derived destructor
// (game 0x55f460, map editor 0x4b42c0).
TRoadOp::~TRoadOp()
{
}

// Cinit 0x55f2f0 builds the seventeen-entry road pattern table from the ids
// at 0x6411ac. The road painter's first virtual slot returns that table.
VA(0x0055f320, 0x08)
MAC_ADDRESS(0x253fc0, 0x8)  // vtables 0x6411f0/0x64120c; Complete-only
VA_AT(h3maped, 0x004b421b, 0x08)
const TLineTilesetTraits& TRoadOp::getTilesetTraits(u32) const
{
    return g_rmgRoadLineTileTraits;
}

MAC_ADDRESS(0x253fc8, 0x54)
void TRoadOp::_setCellInfo(const TTilePoint& point, const TMapLineFilter::TCellInfo& cellInfo)
{
    m_adapter->setTileRoadInfo(point, TAbstractMap::TTileInfo(
        static_cast<TRoadType>(cellInfo.m_type), cellInfo.m_frame, cellInfo.m_flipX, cellInfo.m_flipY));
}

VA(0x0055f330, 0x17)
MAC_ADDRESS(0x25401c, 0x30)  // vtables 0x641174/0x641190/0x6411f0/0x64120c; Complete-only
void TRoadOp::_setCellType(const TTilePoint& point, u32 type)
{
    m_adapter->setTileRoadType(point, static_cast<TRoadType>(type));
}

MAC_ADDRESS(0x25404c, 0x44)
bool TRoadOp::_isCellBlocked(const TTilePoint& point) const
{
    TTerrainType terrain = m_adapter->getTileTerrainType(point);
    return terrain == eTerrainWater || terrain == eTerrainRock;
}

VA(0x0055f350, 0x34)
MAC_ADDRESS(0x254090, 0x88) // anchor-vtable 0x641174/0x641190/0x6411f0/0x64120c +0x10
void TRoadOp::_getCellInfo(const TTilePoint& point, TMapLineFilter::TCellInfo* pCellInfo) const
{
    TAbstractMap::TTileInfo snapshot = m_adapter->getTileRoadInfo(point);
    pCellInfo->m_type = snapshot.m_type;
    pCellInfo->m_frame = snapshot.m_frame;
    pCellInfo->m_flipX = snapshot.m_flipX;
    pCellInfo->m_flipY = snapshot.m_flipY;
}

// The road hierarchy's parallel vtables 0x6411f0/0x64120c use the same
// adapter getLineType forwarding shape in slot 5.
VA(0x0055f390, 0x13)
MAC_ADDRESS(0x254118, 0x30)  // Complete-only road painter
u32 TRoadOp::_getCellType(const TTilePoint& point) const
{
    return m_adapter->getTileRoadType(point);
}

// The road builder constructs adapter vtable 0x640a04 at 0x548120 and passes
// it here at 0x548143. As in the river constructor, the common painter prefix
// is passed unchanged to walker 0x4fa280, whose subobject begins at +0x10.
VA(0x0055f3b0, 0x76)
MAC_ADDRESS(0x254148, 0x6c) // anchor-callee 0x548143; Complete-only, thiscall ret 0xc
VA_AT(h3maped, 0x004b4243, 0x61)
TRoadPlacementOp::TRoadPlacementOp(
    TRoadOp::TAbstractMap* newAdapter,
    TRoadType newRoadType,
    const TTilePoint& newStart)
    : TRoadOp(newAdapter),
      m_walker(this, newRoadType, newStart)
{
}

// Recovering the real constructor emits the final vtable and this wrapper
// naturally. Its 33 bytes call the retained destructor, test the deleting
// flag, conditionally release this, and return the original object pointer.
VA_COMPGEN(0x0055f430, 0x21, SCALAR_DELETING_DTOR, TRoadPlacementOp)

// The road painter's empty derived destructor restores its distinct base
// vtable at 0x6411f0. The road builder at 0x548040 constructs this parallel
// hierarchy; its scalar deleting destructor is retained at 0x55f430.
VA(0x0055f460, 0x07)
MAC_ADDRESS(0x2541b4, 0x60)  // road painter cleanup; Complete-only RMG helper
VA_AT(h3maped, 0x004b42c0, 0x07)
TRoadPlacementOp::~TRoadPlacementOp()
{
}

VA_AT(h3maped, 0x004b42c7, 0x63)
void TRoadEraseOp::onTerrainTypeChanged(TRoadOp::TAbstractMap* map, const TTilePoint& point)
{
    TRoadType roadType = map->getTileRoadType(point);
    TTerrainType terrain = map->getTileTerrainType(point);
    if (roadType != 0 && (terrain == eTerrainWater || terrain == eTerrainRock)) {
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
