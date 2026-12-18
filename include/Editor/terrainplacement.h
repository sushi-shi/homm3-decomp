// The terrain placement operation the map editor and the random-map
// generator share (the original's TerrainPlacement.h; Loki h3maped object
// 31 has its RoE form).
//
// h3maped proves the names. Its MapDoc.cpp (0x45e326) builds its own
// `_TTerrainPlacementOp` adapter over `TTerrainPlacementOp::TAbstractMap`
// (RTTI vtables 0x53974c, then 0x53972c), allocates eight bytes and passes
// the adapter to the constructor the game spells at 0x5b7250, exactly where
// Loki's MapDoc.cpp news a TTerrainPlacementOp; MapSpecsGeneralPage and the
// generator call the same constructor and its rectangle painter. The
// painter it owns is its private _TImpl (rmg_terrain.cpp).
#ifndef HOMM3_TERRAINPLACEMENT_H
#define HOMM3_TERRAINPLACEMENT_H

#include "va.h"

#include <memory>

#include "homm3_int.h"
#include "Point.h"
#include "Uncopyable.h"
#include "terrain_type.h"

// Provisional member names. The ctor at 0x5b7250 initializes the exact VC6
// auto_ptr ownership byte/pointer pair; 0x5b72f0 conditionally deletes it.
class TTerrainPlacementOp : private TUncopyable {
public:
    // Loki checks specialFrequency against this member. The editor slider
    // ends at eight and pickFullTile divides the scaled percentage by eight.
    enum { s_kMaxSpecialTileFrequency = 8 };

    // The map a placement paints. Retail has distinct seven-slot abstract
    // tables at 0x6409e8 (this map) and 0x640a58 (the river adapter). Their
    // deleting destructors at 0x5361b0/0x537910 store those different
    // tables, so matching operation slots do not establish one base
    // identity. The painting coordinates are the unsigned grid type.
    class TAbstractMap {
    public:
        // Terrain placement passes a kind and a frame followed by two independent
        // flip bytes. The two bytes after them are alignment padding. SoD 3.1's
        // terrain adapter (0x5f86f0) passes all four fields to 0x5ff110.
        struct TTileInfo {
            TTerrainType m_terrain;
            unsigned int m_frame;
            bool m_flipX;
            bool m_flipY;

            TTileInfo(TTerrainType terrain, unsigned int frame,
                      bool flipX = false, bool flipY = false)
                : m_terrain(terrain), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
        };

        // Inline: h3maped's map document inlines it in its adapters'
        // destructors; the game keeps one copy for its unwind actions.
        VA(0x005361A0, 0x07)
        MAC_ADDRESS(0x22d34c, 0x48)
        virtual ~TAbstractMap() {}
        virtual void setTileInfo(
            const TTilePoint& point, const TTileInfo& tile) = 0;
        virtual void setTileNum(const TTilePoint& point, unsigned int value) = 0;
        virtual TTilePoint getDimensions() const = 0;
        virtual TTileInfo getTileInfo(const TTilePoint& point) const = 0;
        virtual TTerrainType getTileTerrainType(const TTilePoint& point) const = 0;
        virtual unsigned int getTileNum(const TTilePoint& point) const = 0;
    };

private:
    class _TImpl;
    std::auto_ptr<_TImpl> m_painter;

public:
    TTerrainPlacementOp(TAbstractMap* pMap, TTerrainType terrainType, u32 specialTileFrequency);
    ~TTerrainPlacementOp();
    void reset(TTerrainType terrain, u32 strength);
    // Loki exports __cl__19TTerrainPlacementOpUiUiUiUi. Complete forwards
    // all four coordinates to its painter, as the line operations do.
    void operator()(
        u32 left, u32 top,
        u32 rectangleWidth, u32 rectangleHeight);

    // The map editor's Tools menu repaint (Loki's
    // TTerrainPlacementOp::repaintMap, one map layer here).
    static void repaintMap(TAbstractMap* pMap, u32 specialTileFrequency);
};

#endif  // HOMM3_TERRAINPLACEMENT_H
