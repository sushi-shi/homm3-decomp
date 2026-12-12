// The line placement operations the map editor and the random-map
// generator share (the original's LinePlacement.h; Loki h3maped object
// 17 has its RoE form): the river and road painters, the line walker
// and the tile pattern tables. The editor's MapDoc.cpp builds its own
// adapters over TRiverOp::TAbstractMap and TRoadOp::TAbstractMap.
#ifndef HOMM3_LINEPLACEMENT_H
#define HOMM3_LINEPLACEMENT_H

#include "va.h"

#include "Point.h"
#include "Uncopyable.h"

// Unreflected line shapes chosen by computeLineShape; reflections supply
// the other orientations. North is up; # is a line tile.
//   END_S  END_E  NS     EW     SE     NES    ESW    CROSS
//   . . .  . . .  . # .  . . .  . . .  . # .  . . .  . # .
//   . # .  . # #  . # .  # # #  . # #  . # #  # # #  # # #
//   . # .  . . .  . # .  . . .  . # .  . # .  . # .  . # .
// SE_VARIANT is SE with the NE or SW diagonal also a line tile.
// END_S also covers an isolated tile.
// Loki LinePlacement.h names TLineShape and the kNumLineShapes bound.
// Loki computeLineShape checks getNumTilesOfLineShape(eLS_e) with argument 1.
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

// Cinit 0x55ed70/0x55f2f0 passes a frame count and an array of frame pattern IDs to
// the retained constructor at 0x4f9be0. That constructor allocates the copied
// pattern ids, then records the first index and occurrence count for each of
// the nine pattern values.
struct TRmgLinePatternRange {
    // Role-derived names: the constructor writes index/count at an 8-byte
    // stride, not two separate nine-element arrays.
    unsigned int m_firstFrame;
    unsigned int m_numTiles;
};
SIZE(TRmgLinePatternRange, 0x8);

// Loki asserts _m_numTiles > 0 in the constructor at 0x8162ce1,
// and names _m_aLineShapeProps[lineShape].m_numTiles in pickRandom.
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
SIZE(TLineTilesetTraits, 0x50);

// The generator owns the real globals. Their constructor and destructor
// remain ordinary support-library bodies, retained by both init/exit paths.
extern TLineTilesetTraits g_rmgRiverLineTileTraits;
extern TLineTilesetTraits g_rmgRoadLineTileTraits;

// Both painter constructors pass their first base to the same retained walker
// constructor at 0x4fa280. Its helpers dispatch the six slots and read the
// dimensions at +4/+8 (0x4fa45b/0x4fa45f and 0x4fa122/0x4fa16a).
// The class name and its private TUncopyable base are Loki LinePlacement.h's
// (RoE); the map editor's RTTI (river hierarchy 0x5582a0, road 0x558400)
// lists TUncopyable at +4 below this class in both line operations'
// hierarchies. The Complete member layout below (a TTilePoint size rather
// than Loki's two dimensions) is retail-derived. It has no virtual
// destructor slot: the two painters below append slot 6 as a pure destructor.
class TMapLineFilter : private TUncopyable {
public:
    // Loki names the filter's common cell and its (unsigned, unsigned,
    // bool, bool) constructor. The line eraser constructs it with four
    // zeros in SoD 3.1 (0x59d377..0x59d382).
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

    // Both retained final constructors obtain the adapter size before
    // building this base, then store their own adapter at +0xc.
    TMapLineFilter(const TTilePoint& size)
        : m_size(size)
    {
    }
    unsigned int getWidth() const { return m_size.x(); }
    unsigned int getHeight() const { return m_size.y(); }

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const = 0;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& tile) = 0;
    virtual void setLineType(const TTilePoint& point, int value) = 0;
    virtual int isBlocked(const TTilePoint& point) = 0;
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* tile) const = 0;
    virtual int getLineType(const TTilePoint& point) = 0;

    struct TCellRef;
    TCellRef getCell(const TTilePoint& point);
};

// The value returned at 0x4fa050 holds the painter and a copied coordinate.
// Caller 0x4f9f00 then dispatches through those stored members; the same
// twelve-byte record is expanded at its entry and in 0x4fa080/0x4fa3c0.
// It is Loki's TMapLineFilter::TCellRef, which TMapLineFilter::getCell
// returns (Loki h3maped 0x8163078) and whose getType, isBlocked and setType
// read, test and set the line type. Complete has the one reference: Loki
// split off a TCellConstRef for its const getCell. Loki's getInfo
// (0x8366564) takes an output pointer and setInfo (0x83665f8) takes a
// const reference, as do the virtual _getCellInfo and _setCellInfo.
struct TMapLineFilter::TCellRef {
    TMapLineFilter* m_painter;
    TTilePoint m_point;

    TCellRef(TMapLineFilter* painter, const TTilePoint& point);
    int getType();
    void getInfo(TCellInfo* tile) const;
    void setInfo(const TCellInfo& tile) const;
    unsigned char isBlocked();
    void setType(int value);
};
SIZE(TMapLineFilter::TCellRef, 0x0c);

// Retail clear 0x4fa080 reads an unsigned origin and extent, not the signed
// min/max bounds used for zones. The point walker builds a one-cell rectangle.
// This Complete-only role name does not assert an original class spelling.
struct TRmgGridRectangle {
    TTilePoint m_origin;
    TTilePoint m_size;

    TRmgGridRectangle(const TTilePoint& origin, const TTilePoint& size);
};
SIZE(TRmgGridRectangle, 0x10);

// RTTI (h3maped): TMapLineFilter is not a public base (attributes 9);
// protected, as the placement and erase operations hand themselves to
// their walker and eraser as the line filter.
class TRiverOp : protected TMapLineFilter {
public:
    // The river map has its own tile. SoD 3.1 calls 0x6024d0 in
    // getTile and 0x649eb0 when converting the filter's cell for setTile.
    struct TTile {
        int m_type;
        int m_frame;
        bool m_flipX;
        bool m_flipY;

        TTile() {}
        TTile(int type, int frame, bool flipX, bool flipY)
            : m_type(type), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
    };

    // The map a river operation paints (h3maped RTTI
    // `TAbstractMap@TRiverOp`, vtable 0x53952c).
    class TAbstractMap {
    public:
        virtual ~TAbstractMap();
        virtual void setTile(
            const TTilePoint& point, const TTile& tile) = 0;
        virtual void setLineType(const TTilePoint& point, int value) = 0;
        virtual TTilePoint getSize() = 0;
        virtual TTile getTile(const TTilePoint& point) = 0;
        virtual int getLineType(const TTilePoint& point) = 0;
        virtual int getTerrain(const TTilePoint& point) = 0;
    };

    TAbstractMap* m_adapter;

    inline TRiverOp(TAbstractMap* newAdapter)
        : TMapLineFilter(newAdapter->getSize()), m_adapter(newAdapter)
    {
    }
    // Retail's table 0x641174 has seven slots and the seventh is _purecall,
    // where the river painter's 0x641190 has its deleting destructor: the
    // destructor is pure here, as TTerrainTypeTraits's is. Its body is the
    // first definition of rmg_river.cpp (0x55eda0), which is why this table
    // precedes the painter's.
    virtual ~TRiverOp() = 0;

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual int isBlocked(const TTilePoint& point);
    // Slot 4's caller at 0x4f9fdd pushes output first, then point. The
    // retained wrapper 0x55f350 writes through its second explicit argument;
    // unlike the adapter, this interface does not return a tile by value.
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* tile) const;
    virtual int getLineType(const TTilePoint& point);
};

// Inline, like the terrain map's: h3maped's map document inlines it, and
// the game's river and road maps keep their implicit destructors (rmg.cpp).
MAC_ADDRESS(0x22eeec, 0x48)
inline TRiverOp::TAbstractMap::~TAbstractMap() {}

// The retained walk at 0x4fa2b0 builds two three-dword records, selects them
// by distance, then updates their coordinate and step through those pointers.
// It walks from destination back toward the stored position; unsigned bounds
// at 0x4fa2c8/0x4fa2f4 and 0x4fa30c establish the coordinate/distance types.
// The role name is provisional, not a recovered source name. The /Od SoD 3.1
// walk (0x59d900) fills both records in place; they have no constructor.
struct TRmgLineWalkAxis {
    unsigned int m_position;
    unsigned int m_distance;
    int m_step;
};
SIZE(TRmgLineWalkAxis, 0x0c);

// Both the walker and eraser construct TUncopyable, as does the filter.
// SoD 3.1 calls 0x59d8e0 at 0x59d87f, 0x59dd8f and 0x649c02.
class TRmgLineWalker : private TUncopyable {
public:
    TMapLineFilter* m_painter;
    int m_lineType;
    TTilePoint m_position;

    TRmgLineWalker(
        TMapLineFilter* newPainter,
        int newLineType,
        const TTilePoint& start);
    void drawTo(const TTilePoint& destination);
    // Shared by constructor 0x4fa280 and the two-axis walk 0x4fa2b0.
    void paintPoint(const TTilePoint& point);
};

// Loki's TLineEraseOp without its client: clears the lines of a rectangle
// through the painter (the walker's rectangle clear). Only the map editor
// builds the erase operations; the game links their bodies unreferenced.
class TLineEraseOp : private TUncopyable {
public:
    TLineEraseOp(TMapLineFilter* newPainter);
    void operator()(unsigned int left, unsigned int top, unsigned int width,
                    unsigned int height);

    TMapLineFilter* m_painter;
};

// The editor's RTTI lists only TRiverOp's lineage as bases: the line walker
// the constructor builds at +0x10 is a member.
class TRiverPlacementOp : public TRiverOp {
public:
    TRiverPlacementOp(
        TRiverOp::TAbstractMap* newAdapter,
        int newRiverType,
        const TTilePoint& start);
    virtual ~TRiverPlacementOp();

    // Paints the river on to the given cell. The /Od SoD 3.1 game calls
    // this forwarder (0x61d7e0); Loki's TRiverPlacementOp::operator() takes
    // the cell's two coordinates.
    void operator()(const TTilePoint& point) { m_walker.drawTo(point); }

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

// The road-building cluster at 0x548040 uses a parallel painter hierarchy.
// Its base and derived vtables at 0x6411f0/0x64120c differ from the river
// hierarchy's 0x641174/0x641190 tables, while retaining the same line-painting
// interface shape. Original Complete-only class spellings are unavailable.
// RTTI (h3maped): TMapLineFilter is not a public base (attributes 9);
// protected, as the placement and erase operations hand themselves to
// their walker and eraser as the line filter.
class TRoadOp : protected TMapLineFilter {
public:
    // The road map has its own tile. SoD 3.1 calls 0x602570 in
    // getTile and 0x64a960 when converting the filter's cell for setTile.
    struct TTile {
        int m_type;
        int m_frame;
        bool m_flipX;
        bool m_flipY;

        TTile() {}
        TTile(int type, int frame, bool flipX, bool flipY)
            : m_type(type), m_frame(frame), m_flipX(flipX), m_flipY(flipY) {}
    };

    // The map a road operation paints (h3maped RTTI
    // `TAbstractMap@TRoadOp`, vtable 0x53956c).
    class TAbstractMap {
    public:
        virtual ~TAbstractMap();
        virtual void setTile(
            const TTilePoint& point, const TTile& tile) = 0;
        virtual void setLineType(const TTilePoint& point, int value) = 0;
        virtual TTilePoint getSize() = 0;
        virtual TTile getTile(const TTilePoint& point) = 0;
        virtual int getLineType(const TTilePoint& point) = 0;
        virtual int getTerrain(const TTilePoint& point) = 0;
    };

    TAbstractMap* m_adapter;

    inline TRoadOp(TAbstractMap* newAdapter)
        : TMapLineFilter(newAdapter->getSize()), m_adapter(newAdapter)
    {
    }
    // Table 0x6411f0's seventh slot is _purecall as well (0x64120c has
    // ??_GTRoadPlacementOp there); the body opens rmg_road.cpp.
    virtual ~TRoadOp() = 0;

    virtual const TLineTilesetTraits& getTilesetTraits(unsigned int type) const;
    virtual void _setCellInfo(const TTilePoint& point, const TCellInfo& tile);
    virtual void setLineType(const TTilePoint& point, int value);
    virtual int isBlocked(const TTilePoint& point);
    virtual void _getCellInfo(const TTilePoint& point, TCellInfo* tile) const;
    virtual int getLineType(const TTilePoint& point);
};

MAC_ADDRESS(0x22ec98, 0x48)
inline TRoadOp::TAbstractMap::~TAbstractMap() {}

// The editor's RTTI lists only TRoadOp's lineage as bases: the line walker
// the constructor builds at +0x10 is a member.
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

#endif  // HOMM3_LINEPLACEMENT_H
