// The terrain placement operation the map editor and the random-map
// generator share.
#ifndef HOMM3_TERRAINPLACEMENT_H
#define HOMM3_TERRAINPLACEMENT_H

#include <memory>

#include "homm3_int.h"
#include "Point.h"

struct TRmgTerrainTile;
class TRmgTerrainPainter;

class TTerrainPlacementOp {
public:
    // The map a placement paints. Their deleting destructors store those
    // different tables, so matching operation slots do not establish one
    // base identity. The painting coordinates are the unsigned grid type.
    class TAbstractMap {
    public:
        virtual ~TAbstractMap() {}
        virtual void setTile(
            const TTilePoint& point, const TRmgTerrainTile& tile) = 0;
        virtual void setFrame(const TTilePoint& point, int value) = 0;
        // Slot 3 returns its explicit output reference. The adapters consume
        // that returned reference, which distinguishes this from a hidden
        // value result.
        virtual TTilePoint& getSize(TTilePoint& output) = 0;
        virtual TRmgTerrainTile getTile(const TTilePoint& point) = 0;
        virtual int getTerrain(const TTilePoint& point) = 0;
        virtual int getFrame(const TTilePoint& point) = 0;
    };

    std::auto_ptr<TRmgTerrainPainter> m_painter;

    TTerrainPlacementOp(TAbstractMap* map, s32 terrain, s32 strength);
    ~TTerrainPlacementOp();
    void changeTerrain(s32 terrain, s32 strength);
    void paintRectangle(
        u32 x, u32 y,
        u32 rectangleWidth, u32 rectangleHeight);

    // The map editor's Tools menu repaint.
    static void repaintMap(TAbstractMap* map, u32 specialTileFrequency);
};

#endif
