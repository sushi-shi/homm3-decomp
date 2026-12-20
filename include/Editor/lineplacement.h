// The random map generator and map editor draw roads and rivers through
// the same tile interface. Each map adapter selects a single layer.
#ifndef HOMM3_LINEPLACEMENT_H
#define HOMM3_LINEPLACEMENT_H

#include "va.h"

#include "Point.h"
#include "Uncopyable.h"
#include "terrain_type.h"

// Each picture shows the tile being drawn (@) and its connections (#).
// North is up. Read the four neighbours first. Diagonals only matter
// when choosing between two drawings of a corner.
//
//   END_S  END_E  NS     EW     SE     NES    ESW    CROSS
//   . . .  . . .  . # .  . . .  . . .  . # .  . . .  . # .
//   . @ .  . @ #  . @ .  # @ #  . @ #  . @ #  # @ #  # @ #
//   . # .  . . .  . # .  . . .  . # .  . # .  . # .  . # .
//
// Flip the pattern and the neighbourhood together. For example, a road
// bending to the northwest uses the southeast corner flipped both ways.
//
//      SE       flip X     flip Y     flip X and Y
//    . . a      a . .      b # .         . # b
//    . @ #      # @ .      . @ #         # @ .
//    b # .      . # b      . . a         a . .
//
// A matching road at a or b selects SE_VARIANT. The tile inside the bend has
// no effect. An isolated road uses END_S flipped to point north.
// Rivers lack end and variant frames. They use a straight section at
// an end, NS in isolation, and the same corner for both cases.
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

// All frames for one shape form a run in the tileset. A frame tells
// us its shape directly. The reverse lookup gives a range so each tile
// can pick a different drawing. Here are the first ten road frames.
//
//     frame    0  1    2  3  4  5    6  7    8  9
//     shape   [ SE ]  [SE_VARIANT]  [ NES ] [ ESW ]
//     first    0       2             6       8
//     count    2       4             2       2
//
// Keeping a frame when the shape and both flips still agree also keeps
// the random sequence stable when the next tile is painted.
struct TRmgLinePatternRange {
    unsigned int m_firstFrame;
    unsigned int m_numTiles;
};

// The frames of a road or river tileset sorted by shape.
class TLineTilesetTraits {
public:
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

// One filter sees one layer at a time. A river can cross a road without
// changing the road on the same tile. Painting a different type in the
// same layer first erases the old one and updates its neighbours.
//
// The stroke starts at the new pointer position and walks back to the
// previous one. For a move four columns right and two rows down, these
// are the cells visited in order. P was already painted.
//
//     x   0  1  2  3  4
//     y
//     0   P  6  .  .  .
//     1   .  5  4  3  .
//     2   .  .  .  2  1  <- new pointer
//
// At each rise the walker paints two tiles in one column. The stroke
// stays connected through edges even though the pointer moved diagonally.
// A blocked tile is skipped. The walk continues past it.
//
// Each painter adds a pure virtual destructor after the filter's six slots.
class TMapLineFilter : private TUncopyable {
public:
    struct TCellInfo {
        unsigned int m_type;
        unsigned int m_frame;
        bool m_flipX;
        bool m_flipY;

        TCellInfo() {}
        TCellInfo(unsigned int type, unsigned int frame, bool flipX, bool flipY)
            : m_type(type), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
    };

    TTilePoint m_size;

    TMapLineFilter(const TTilePoint& size)
        : m_size(size)
    {
    }
    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const = 0;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& tile) = 0;
    virtual void _setCellType(const TTilePoint& point, unsigned int value) = 0;
    virtual bool _isCellBlocked(const TTilePoint& point) const = 0;
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* tile) const = 0;
    virtual unsigned int _getCellType(const TTilePoint& point) const = 0;

    class TCellConstRef;
    class TCellRef;
    TCellRef getCell(const TTilePoint& tilePoint);
    TCellConstRef getCell(const TTilePoint& tilePoint) const;
    TCellRef getCell(unsigned int x, unsigned int y);
    TCellConstRef getCell(unsigned int x, unsigned int y) const;
    unsigned int getWidth() const { return m_size.x(); }
    unsigned int getHeight() const { return m_size.y(); }
};

// A cell reference remembers the painter and coordinates. Only references
// obtained from a writable painter can change the cell.
class TMapLineFilter::TCellConstRef {
protected:
    const TMapLineFilter* m_painter;
    TTilePoint m_point;

private:
    friend class TMapLineFilter;
    friend class TCellRef;
    TCellConstRef(const TMapLineFilter& painter, const TTilePoint& point)
        : m_painter(&painter), m_point(point) {}

public:
    unsigned int getType() const { return m_painter->_getCellType(m_point); }
    void getInfo(TCellInfo* tile) const
    {
        m_painter->_getCellInfo(m_point, tile);
    }
    bool isBlocked() const { return m_painter->_isCellBlocked(m_point); }
};

class TMapLineFilter::TCellRef : public TMapLineFilter::TCellConstRef {
    friend class TMapLineFilter;
    TCellRef(TMapLineFilter* painter, const TTilePoint& point)
        : TCellConstRef(*painter, point) {}

public:
    void setInfo(const TCellInfo& tile) const
    {
        const_cast<TMapLineFilter*>(m_painter)->_setCellInfo(m_point, tile);
    }
    void setType(unsigned int value) const
    {
        const_cast<TMapLineFilter*>(m_painter)->_setCellType(m_point, value);
    }
};

// The placement and erase operations pass themselves to the line walker.
class TRiverOp : protected TMapLineFilter {
public:
    // The map a river operation paints.
    class TAbstractMap {
    public:
        // The river map has its own tile.
        struct TTileInfo {
            TRiverType m_type;
            unsigned int m_frame;
            bool m_flipX;
            bool m_flipY;

            TTileInfo() {}
            TTileInfo(TRiverType type, unsigned int frame, bool flipX, bool flipY)
                : m_type(type), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
        };

        virtual ~TAbstractMap();
        virtual void setTileRiverInfo(
            const TTilePoint& point, const TTileInfo& tile) = 0;
        virtual void setTileRiverType(const TTilePoint& point, TRiverType value) = 0;
        virtual TTilePoint getDimensions() const = 0;
        virtual TTileInfo getTileRiverInfo(const TTilePoint& point) const = 0;
        virtual TRiverType getTileRiverType(const TTilePoint& point) const = 0;
        virtual TTerrainType getTileTerrainType(const TTilePoint& point) const = 0;
    };

    TAbstractMap* m_adapter;

private:
    friend class TRiverPlacementOp;
    friend class TRiverEraseOp;
    TRiverOp(TAbstractMap* newAdapter);

public:
    virtual ~TRiverOp() = 0;

private:
    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& cellInfo);
    virtual void _setCellType(const TTilePoint& point, unsigned int type);
    virtual bool _isCellBlocked(const TTilePoint& point) const;
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* pCellInfo) const;
    virtual unsigned int _getCellType(const TTilePoint& point) const;
};

inline TRiverOp::TAbstractMap::~TAbstractMap() {}

// One axis of a walk from the destination back to the last painted cell.
// The distances are unsigned. The step is either +1 or -1.
struct TRmgLineWalkAxis {
    unsigned int m_position;
    unsigned int m_distance;
    int m_step;
};

// The first cell is painted on construction. Each subsequent point
// completes the next segment and becomes the new starting point.
class TLinePlacementOp : private TUncopyable {
public:
    TMapLineFilter* _m_pMapFilter;
    unsigned int _m_lineType;
    TTilePoint m_position;

    TLinePlacementOp(
        TMapLineFilter* newPainter,
        unsigned int newLineType,
        const TTilePoint& start);
    void operator()(const TTilePoint& destination);

private:
    void _placeLine(const TTilePoint& point);
};

// Map editing also needs to erase a rectangle of roads or rivers.
class TLineEraseOp : private TUncopyable {
public:
    TLineEraseOp(TMapLineFilter* newPainter);
    void operator()(unsigned int left, unsigned int top, unsigned int width,
                    unsigned int height);

    TMapLineFilter* _m_pMapFilter;
};

class TRiverPlacementOp : public TRiverOp {
public:
    TRiverPlacementOp(
        TRiverOp::TAbstractMap* newAdapter,
        TRiverType newRiverType,
        const TTilePoint& start);
    virtual ~TRiverPlacementOp();

    void operator()(const TTilePoint& point) { m_walker(point); }

    TLinePlacementOp m_walker;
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

class TRoadOp : protected TMapLineFilter {
public:
    // The map a road operation paints.
    class TAbstractMap {
    public:
        // The road map has its own tile.
        struct TTileInfo {
            TRoadType m_type;
            unsigned int m_frame;
            bool m_flipX;
            bool m_flipY;

            TTileInfo() {}
            TTileInfo(TRoadType type, unsigned int frame, bool flipX, bool flipY)
                : m_type(type), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
        };

        virtual ~TAbstractMap();
        virtual void setTileRoadInfo(
            const TTilePoint& point, const TTileInfo& tile) = 0;
        virtual void setTileRoadType(const TTilePoint& point, TRoadType value) = 0;
        virtual TTilePoint getDimensions() const = 0;
        virtual TTileInfo getTileRoadInfo(const TTilePoint& point) const = 0;
        virtual TRoadType getTileRoadType(const TTilePoint& point) const = 0;
        virtual TTerrainType getTileTerrainType(const TTilePoint& point) const = 0;
    };

    TAbstractMap* m_adapter;

private:
    friend class TRoadPlacementOp;
    friend class TRoadEraseOp;
    TRoadOp(TAbstractMap* newAdapter);

public:
    virtual ~TRoadOp() = 0;

private:
    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& cellInfo);
    virtual void _setCellType(const TTilePoint& point, unsigned int type);
    virtual bool _isCellBlocked(const TTilePoint& point) const;
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* pCellInfo) const;
    virtual unsigned int _getCellType(const TTilePoint& point) const;
};

inline TRoadOp::TAbstractMap::~TAbstractMap() {}

class TRoadPlacementOp : public TRoadOp {
public:
    TRoadPlacementOp(
        TRoadOp::TAbstractMap* newAdapter,
        TRoadType newRoadType,
        const TTilePoint& start);
    virtual ~TRoadPlacementOp();

    void operator()(const TTilePoint& point) { m_walker(point); }

    TLinePlacementOp m_walker;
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
