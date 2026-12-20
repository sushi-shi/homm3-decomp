// A brush paints one map layer. Changing the brush or destroying it
// finishes the previous terrain and repairs the affected edges.
#ifndef HOMM3_TERRAINPLACEMENT_H
#define HOMM3_TERRAINPLACEMENT_H

#include "va.h"

#include <memory>

#include "Point.h"
#include "Uncopyable.h"
#include "terrain_type.h"

// The editor's map document supplies a layer adapter and the generator
// supplies the map being generated.
class TTerrainPlacementOp : private TUncopyable {
public:
    enum { s_kMaxSpecialTileFrequency = 8 };

    class TAbstractMap {
    public:
        struct TTileInfo {
            TTerrainType m_terrain;
            unsigned int m_frame;
            bool m_flipX;
            bool m_flipY;

            TTileInfo(TTerrainType terrain, unsigned int frame,
                      bool flipX = false, bool flipY = false)
                : m_terrain(terrain), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
        };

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
    TTerrainPlacementOp(TAbstractMap* pMap, TTerrainType terrainType, unsigned int specialTileFrequency);
    ~TTerrainPlacementOp();
    // When painting several terrains in one pass, the final brush can
    // update all transition frames together.
    void reset(TTerrainType terrain, unsigned int strength, bool updateTransitions = true);
    void operator()(
        unsigned int left, unsigned int top,
        unsigned int rectangleWidth, unsigned int rectangleHeight);

    // Reroll the full tiles on a layer from the map editor's Tools menu.
    static void repaintMap(TAbstractMap* pMap, unsigned int specialTileFrequency);
};

#endif
