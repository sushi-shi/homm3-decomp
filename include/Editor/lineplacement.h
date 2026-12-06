// The line placement operations the map editor and the random-map
// generator share: the river and road painters, the line walker and the
// tile pattern tables. The editor's MapDoc.cpp builds its own adapters
// over TRiverOp::TAbstractMap and TRoadOp::TAbstractMap.
#ifndef HOMM3_LINEPLACEMENT_H
#define HOMM3_LINEPLACEMENT_H

#include "Point.h"
#include "terrainplacement.h"
#include "Uncopyable.h"

// Unreflected line shapes chosen by computeLineShape; reflections supply the
// other orientations. North is up; # is a line tile.
//   END_S  END_E  NS     EW     SE     NES    ESW    CROSS
//   . . .  . . .  . # .  . . .  . . .  . # .  . . .  . # .
//   . # .  . # #  . # .  # # #  . # #  . # #  # # #  # # #
//   . # .  . . .  . # .  . . .  . # .  . # .  . # .  . # .
// SE_VARIANT is SE with the NE or SW diagonal also a line tile. END_S also
// covers an isolated tile.
enum TLineShape {
    LINE_END_S = 0,
    eLS_e = 1,
    LINE_NS = 2,
    LINE_EW = 3,
    LINE_SE = 4,
    LINE_SE_VARIANT = 5,
    LINE_NES = 6,
    LINE_ESW = 7,
    LINE_CROSS = 8,
    kNumLineShapes = 9
};

// That constructor allocates the copied pattern ids, then records the first index
// and occurrence count for each of the nine pattern values.
struct TRmgLinePatternRange {
    unsigned int m_firstFrame;
    unsigned int m_numTiles;
};

struct TLineTilesetTraits {
    unsigned int _m_numTiles;
    TLineShape* m_framePatterns;
    TRmgLinePatternRange _m_aLineShapeProps[kNumLineShapes];

    TLineTilesetTraits(unsigned int frameCount, const TLineShape* akTileLineShape);
    ~TLineTilesetTraits();
    unsigned int pickRandom(TLineShape lineShape) const;
    TLineShape getLineShape(unsigned int tileNum) const { return m_framePatterns[tileNum]; }
    unsigned int getNumTilesOfLineShape(TLineShape lineShape) const
    {
        return _m_aLineShapeProps[lineShape].m_numTiles;
    }
};

// The generator owns the real globals.
extern TLineTilesetTraits g_rmgRiverPatternTable;
extern TLineTilesetTraits g_rmgRoadPatternTable;

class TMapLineFilter : private TUncopyable {
public:
    TTilePoint m_size;

    TMapLineFilter(const TTilePoint& size)
        : m_size(size)
    {
    }
    unsigned int getWidth() const { return m_size.x(); }
    unsigned int getHeight() const { return m_size.y(); }

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const = 0;
    virtual void setTile(const TTilePoint& point, const TRmgTerrainTile& tile) = 0;
    virtual void setLineType(const TTilePoint& point, int value) = 0;
    virtual int isBlocked(const TTilePoint& point) = 0;
    virtual void getTile(const TTilePoint& point, TRmgTerrainTile& tile) = 0;
    virtual int getLineType(const TTilePoint& point) = 0;

    struct TCellRef;
    TCellRef getCell(const TTilePoint& point);
};

// The value returned holds the painter and a copied coordinate.
struct TMapLineFilter::TCellRef {
    TMapLineFilter* m_painter;
    TTilePoint m_point;

    TCellRef(TMapLineFilter* painter, const TTilePoint& point);
    int getType();
    void getTile(TRmgTerrainTile& tile);
    void setTile(const TRmgTerrainTile& tile);
    unsigned char isBlocked();
    void setType(int value);
};

// The point walker builds a one-cell rectangle.
struct TRmgGridRectangle {
    TTilePoint m_origin;
    TTilePoint m_size;

    TRmgGridRectangle(const TTilePoint& origin, const TTilePoint& size);
};

class TRiverOp : protected TMapLineFilter {
public:
    // The map a river operation paints.
    class TAbstractMap {
    public:
        virtual ~TAbstractMap();
        virtual void setTile(
            const TTilePoint& point, const TRmgTerrainTile& tile) = 0;
        virtual void setLineType(const TTilePoint& point, int value) = 0;
        virtual TTilePoint getSize() = 0;
        virtual TRmgTerrainTile getTile(const TTilePoint& point) = 0;
        virtual int getLineType(const TTilePoint& point) = 0;
        virtual int getTerrain(const TTilePoint& point) = 0;
    };

    TAbstractMap* m_adapter;

    inline TRiverOp(TAbstractMap* newAdapter)
        : TMapLineFilter(newAdapter->getSize()), m_adapter(newAdapter)
    {
    }
    virtual ~TRiverOp() = 0;

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void setTile(
        const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual int isBlocked(const TTilePoint& point);
    // Slot 4's caller pushes output first, then point.
    virtual void getTile(const TTilePoint& point, TRmgTerrainTile& tile);
    virtual int getLineType(const TTilePoint& point);
};

inline TRiverOp::TAbstractMap::~TAbstractMap() {}

inline TRiverOp::~TRiverOp() {}

// The walk builds two three-dword records, selects them by distance, then
// updates their coordinate and step through those pointers. It walks from
// destination back toward the stored position; unsigned bounds establish the
// coordinate/distance types.
struct TRmgLineWalkAxis {
    unsigned int m_position;
    unsigned int m_distance;
    int m_step;

    TRmgLineWalkAxis(const unsigned int& destination, const unsigned int& previous)
        : m_position(destination)
    {
        if (destination <= previous) {
            m_distance = previous - destination;
            m_step = 1;
        } else {
            m_distance = destination - previous;
            m_step = -1;
        }
    }
};

class TRmgLineWalker {
public:
    TMapLineFilter* m_painter;
    int m_lineType;
    TTilePoint m_position;

    TRmgLineWalker(
        TMapLineFilter* newPainter,
        int newLineType,
        const TTilePoint& start);
    void drawTo(const TTilePoint& destination);
    void paintPoint(const TTilePoint& point);
};

// Only the map editor builds the erase operations; the game links their
// bodies unreferenced.
class TLineEraseOp {
public:
    TLineEraseOp(TMapLineFilter* newPainter);
    void operator()(unsigned int left, unsigned int top, unsigned int width,
                    unsigned int height);

    TMapLineFilter* m_painter;
};

class TRiverPlacementOp : public TRiverOp {
public:
    TRiverPlacementOp(
        TRiverOp::TAbstractMap* newAdapter,
        int newRiverType,
        const TTilePoint& start);
    virtual ~TRiverPlacementOp();

    TRmgLineWalker m_walker;
};

class TRiverEraseOp : public TRiverOp {
public:
    // Erases the river of a cell whose terrain became water or rock.
    static void onTerrainTypeChanged(TRiverOp::TAbstractMap* map, const TTilePoint& point);

    TRiverEraseOp(TRiverOp::TAbstractMap* newAdapter);
    virtual ~TRiverEraseOp() {}

    void operator()(unsigned int left, unsigned int top, unsigned int width,
                    unsigned int height)
    {
        m_eraser(left, top, width, height);
    }

    TLineEraseOp m_eraser;
};

// The road-building cluster uses a parallel painter hierarchy.
class TRoadOp : protected TMapLineFilter {
public:
    // The map a road operation paints.
    class TAbstractMap {
    public:
        virtual ~TAbstractMap();
        virtual void setTile(
            const TTilePoint& point, const TRmgTerrainTile& tile) = 0;
        virtual void setLineType(const TTilePoint& point, int value) = 0;
        virtual TTilePoint getSize() = 0;
        virtual TRmgTerrainTile getTile(const TTilePoint& point) = 0;
        virtual int getLineType(const TTilePoint& point) = 0;
        virtual int getTerrain(const TTilePoint& point) = 0;
    };

    TAbstractMap* m_adapter;

    inline TRoadOp(TAbstractMap* newAdapter)
        : TMapLineFilter(newAdapter->getSize()), m_adapter(newAdapter)
    {
    }
    virtual ~TRoadOp() = 0;

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void setTile(
        const TTilePoint& point, const TRmgTerrainTile& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual int isBlocked(const TTilePoint& point);
    virtual void getTile(const TTilePoint& point, TRmgTerrainTile& tile);
    virtual int getLineType(const TTilePoint& point);
};

inline TRoadOp::TAbstractMap::~TAbstractMap() {}

inline TRoadOp::~TRoadOp() {}

class TRoadPlacementOp : public TRoadOp {
public:
    TRoadPlacementOp(
        TRoadOp::TAbstractMap* newAdapter,
        int newRoadType,
        const TTilePoint& start);
    virtual ~TRoadPlacementOp();

    TRmgLineWalker m_walker;
};

class TRoadEraseOp : public TRoadOp {
public:
    // Erases the road of a cell whose terrain became water or rock.
    static void onTerrainTypeChanged(TRoadOp::TAbstractMap* map, const TTilePoint& point);

    TRoadEraseOp(TRoadOp::TAbstractMap* newAdapter);
    virtual ~TRoadEraseOp() {}

    void operator()(unsigned int left, unsigned int top, unsigned int width,
                    unsigned int height)
    {
        m_eraser(left, top, width, height);
    }

    TLineEraseOp m_eraser;
};

#endif
