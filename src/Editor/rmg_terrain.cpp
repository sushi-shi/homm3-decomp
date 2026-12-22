// Terrain painting shared by the map editor and the random-map generator.
//
// A brush paints one terrain. Each painted cell gets a full tile of the
// terrain at once; the shape of the painted area is then kept drawable,
// because the tilesets have no tile for some shapes:
//
//   a strip one cell wide between two other terrains: one neighbour is
//   painted too (_validateTile)
//
//     . . .        . T .        T the painted terrain
//     . T .   ->   . T .
//     . . .        . . .
//
//   for a terrain whose groups must touch (water and rock, the two
//   without separated neighbours), a ring of eight round a cell with two
//   or more runs of the terrain: the smallest gaps are painted, a side
//   weighing two and a corner one
//
//     T . T        T T T
//     . T .   ->   . T .
//     . . .        . . .
//
// Cells of other terrains next to the painted area that became such
// shapes are painted in turn. When the brush is finished (reset or
// destroyed) the edges between terrains get their transition tiles
// (_processTransitions; see docs/reference/rmg-terrain-shapes.md).

#include "va.h"

// The generator supplies the brush strength. The painter only needs the
// terrain types and the map interface.
#include <vector>
#include <limits>
#include "terrainplacement.h"
#include "terrain.h"
#pragma hdrstop

#include <set>
#include <stdlib.h>
#include <assert.h>

#include "exceptions.h"
#include "terrain_type.h"
#include "TilePoint.h"

// Evidence: Loki places TGroundShape, TTransType, TFlippedState and the two
// transition queries in the anonymous namespace of TerrainPlacement.cpp.
namespace {

// Mirroring these shapes covers all four corners. Id 1 is unused.
// N_W marks two sides and SE marks just the diagonal. DIAG follows
// a 45-degree edge.
// North is up. C is the centre tile, e an edge, . no edge, ? either.
//   N_W    W      N      SE
//   ? e ?  ? . .  ? e ?  . . ?
//   e C ?  e C ?  . C .  . C .
//   ? ? .  ? . .  . ? .  ? . e
enum TGroundShape {
    eGS_full = 0,
    SHAPE_N_W_BLEND = 2,
    SHAPE_W_BLEND = 3,
    SHAPE_N_BLEND = 4,
    SHAPE_SE_BLEND = 5,
    SHAPE_N_W_DIAG_BLEND = 6,
    SHAPE_SE_DIAG_BLEND = 7,
    SHAPE_N_W_HARD = 8,
    SHAPE_W_HARD = 9,
    SHAPE_N_HARD = 10,
    SHAPE_SE_HARD = 11,
    SHAPE_N_W_DIAG_HARD = 12,
    SHAPE_SE_DIAG_HARD = 13,
    SHAPE_NW_SE_BLEND = 14,
    SHAPE_NW_BLEND_SE_HARD = 15,
    SHAPE_NW_SE_HARD = 16,
    SHAPE_E_BLEND_SW_HARD = 17,
    SHAPE_S_BLEND_NE_HARD = 18,
    SHAPE_E_BLEND_SE_HARD = 19,
    SHAPE_S_BLEND_SE_HARD = 20,
    SHAPE_E_HARD_SW_BLEND = 21,
    SHAPE_S_HARD_NE_BLEND = 22,
    SHAPE_N_W_SE_BLEND = 23,
    SHAPE_N_W_SE_HARD = 24,
    SHAPE_N_W_BLEND_SE_HARD = 25,
    SHAPE_N_W_HARD_SE_BLEND = 26,
    SHAPE_E_S_BLEND_SE_HARD = 27,
    SHAPE_E_S_BLEND_NE_SW_HARD = 28,
    kNumGroundShapes = 29
};

// Sand has no transitions. Dirt omits the blended edges on its side.
enum TTransType {
    RMG_NEIGHBOUR_NO_EDGE = 0,
    RMG_NEIGHBOUR_BLEND_EDGE = 1,
    RMG_NEIGHBOUR_HARD_EDGE = 2
};

struct TRmgTerrainTransitionEntry {
    TGroundShape m_groundShape;
    bool m_flipX;
    bool m_flipY;
};

struct TFlippedState {
    bool m_flipX;
    bool m_flipY;

    TFlippedState() {}
    TFlippedState(bool x, bool y) : m_flipX(x), m_flipY(y) {}
    // Rotate by half a turn.
    TFlippedState operator!() const { return TFlippedState(!m_flipX, !m_flipY); }
};

} // namespace

// The diagonal probes use this clamp. The order of the upper-bound
// comparison differs from t_limit in both Mac and Windows.
//
// Evidence: SoD 3.1 0x6c4a50 returns one of the three references.
template <class T>
inline const T& clamp(const T& minimum, const T& value, const T& maximum)
{
    return value < minimum ? minimum : value > maximum ? maximum : value;
}

// Up to four disjoint gaps can surround a tile in an eight-cell ring.
struct TRmgTerrainGap {
    unsigned int m_weight;
    unsigned int m_start;
    unsigned int m_length;
};

// Evidence: SoD 3.1 constructs the TUncopyable base at 0x6bcb44. The two work
// sets precede the tile cache in the 0x44-byte implementation.
class TTerrainPlacementOp::_TImpl : private TUncopyable {
public:
    // A cache entry has no tile data until the first read.
    // Only the low fourteen bits are used.
    struct _TTileCache {
        unsigned short m_initialized : 1;
        unsigned short m_terrain : 4;
        unsigned short m_frame : 7;
        unsigned short m_flipX : 1;
        unsigned short m_flipY : 1;

        _TTileCache() : m_initialized(0) {}
    };
    SIZE(_TTileCache, 0x02);

private:
    TTerrainPlacementOp::TAbstractMap* m_adapter; // +0x00
    TTerrainType _m_terrainType; // +0x04
    unsigned int m_transitionStrength; // +0x08
    TTilePoint m_size; // +0x0c
    // Cells of the painted terrain that may need gap repair.
    std::set<TTilePoint> _m_invalidSet; // +0x14
    // Adjacent cells of another terrain, checked after repair.
    std::set<TTilePoint> m_otherTerrainPoints; // +0x24
    // Reading a tile fills the cache without changing the map.
    mutable std::vector<_TTileCache> m_packedCells; // +0x34

public:
    _TImpl(
        TTerrainPlacementOp::TAbstractMap* newAdapter,
        TTerrainType terrain,
        unsigned int strength);
    ~_TImpl();

    void finish();
    void reset(TTerrainType terrain, unsigned int strength);
    void operator()(
        unsigned int left, unsigned int top,
        unsigned int rectangleWidth, unsigned int rectangleHeight);

private:
    void _loadTileCache(const TTilePoint& point, unsigned int index) const;
    const _TTileCache& _getTileCache(const TTilePoint& point) const;
    TTerrainType _getTileTerrainType(const TTilePoint& point) const;
    unsigned int _getTileNum(const TTilePoint& point) const;
    void _processTransitions();
    TAbstractMap::TTileInfo _getTileInfo(const TTilePoint& point) const;
    unsigned int _pickFullTile(const TTilePoint& point, TTerrainType terrain) const;
    unsigned int _pickFullTile(const TTilePoint& point, TTerrainType terrain, unsigned int oldFrame) const;
    void _setTileInfo(const TTilePoint& point, const TAbstractMap::TTileInfo& tile);

    void _placeTile(const TTilePoint& point);
    void _validTilePlaced(const TTilePoint& point);
    void _validateTile(const TTilePoint& point);
    // A gap cell C has other terrain x on both sides along one axis.
    //   horizontal  vertical
    //                   x
    //     x C x         C
    //                   x
    // Check the current terrain or test a proposed change without painting.
    // Loki passes a layer and two coordinates. SoD 3.1 methods on _TImpl
    // take a point and, for the hypothetical checks, a terrain type.
    bool _wouldBeInvalidHoriz(const TTilePoint& point, TTerrainType terrain) const;
    bool _wouldBeInvalidVert(const TTilePoint& point, TTerrainType terrain) const;
    bool _isInvalidHoriz(const TTilePoint& point) const;
    bool _isInvalidVert(const TTilePoint& point) const;
    bool _isInvalid(const TTilePoint& point) const;
    bool _hasMultipleAdjSimilarSpans(const TTilePoint& point) const;
    void _computeAdjacentDirs(const TTilePoint& point, bool (&available)[kNumDirs]) const;
    void _computeAdjacentSimilar(
        const TTilePoint& point, bool (&matches)[kNumDirs]) const;

    void _getTransitions(const TTilePoint& point, TTransType (&neighbours)[kNumDirs]) const;
    static TGroundShape _computeGroundShape(
        const TTransType (&neighbours)[kNumDirs], TFlippedState* flip);
    bool _isOutsideDiag(
        const TTilePoint& point, const TFlippedState& flip) const;
    bool _isInsideDiag(
        const TTilePoint& point, const TFlippedState& flip) const;
    unsigned int _computeEffectiveFrequency(const TTilePoint& point, TTerrainType terrainType) const;

public:
    static void repaintMap(TTerrainPlacementOp::TAbstractMap* map, unsigned int specialTileFrequency);

private:
    static unsigned int _computeEffectiveFrequency(unsigned int specialTileFrequency,
        const TTerrainPlacementOp::TAbstractMap& mapLayer, const TTilePoint& point, TTerrainType terrainType);
};

SIZE(TTerrainPlacementOp::TAbstractMap::TTileInfo, 0x0c);
SIZE(TFlippedState, 0x02);
// Frames in the fixed (rock) transition table.
enum ERmgFixedTransitionTableLimits {
    RMG_FIXED_TRANSITION_FRAME_COUNT = 48
};

// The normal and rock tilesets implement the same five queries.
// The default frame number requests a fresh choice.
//
// Evidence: The editor names both classes in TerrainPlacement.cpp. The
// six-slot base at 0x642c80 starts with the pure virtual destructor.
namespace {

class TTerrainTypeTraits {
public:
    bool m_blendsWithOtherTerrain; // +0x04
    // _isInvalid and _validateTile consult this byte before joining
    // separated neighbour regions.
    bool m_allowsSeparatedNeighbours; // +0x05

    TTerrainTypeTraits(bool blendsWithOtherTerrain = false,
        bool allowsSeparatedNeighbours = false)
        : m_blendsWithOtherTerrain(blendsWithOtherTerrain),
          m_allowsSeparatedNeighbours(allowsSeparatedNeighbours)
    {
    }
    virtual ~TTerrainTypeTraits() = 0;
    virtual bool hasSpecialTiles() const = 0;
    virtual bool isTileSpecial(unsigned int tileNum) const = 0;
    virtual TGroundShape getTileGroundShape(unsigned int tileNum) const = 0;
    virtual unsigned int pickFullTile(
        unsigned int specialFrequency, unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const = 0;
    virtual unsigned int pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const = 0;
};

// Each shape has separate runs of ordinary and special frames.
class TNormalTerrainTypeTraits : public TTerrainTypeTraits {
public:
    struct TTileProps {
        TGroundShape m_groundShape;
        bool m_special;
    };

    TNormalTerrainTypeTraits(bool blendsWithOtherTerrain,
        bool allowsSeparatedNeighbours, unsigned int specialFrameChance,
        unsigned int entryCount, const TTileProps* entries);
    // Both derived destructors store their own vtable before calling the
    // base in SoD 3.1 (0x6ba8f0 and 0x6badd0).
    virtual ~TNormalTerrainTypeTraits() {}

    VA(0x005b3840, 0x0c)
    MAC_ADDRESS(0x259dac, 0x14)  // Complete-only pattern terrain rule
    virtual bool hasSpecialTiles() const
    {
        return 0 < m_ranges[eGS_full][1].m_numTiles;
    }

    virtual bool isTileSpecial(unsigned int tileNum) const;
    virtual TGroundShape getTileGroundShape(unsigned int tileNum) const;
    virtual unsigned int pickFullTile(
        unsigned int specialFrequency, unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const;
    virtual unsigned int pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const;

private:
    // Evidence: Loki TNormalTerrainTypeTraits::_TGroundShapeProps: the first
    // frame and frame count of one shape's plain or special run of
    // _m_akTileProps.
    struct _TGroundShapeProps {
        unsigned int m_firstFrame;
        unsigned int m_numTiles;

        // The constructor clears each range before the body's scan.
        _TGroundShapeProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    unsigned int _m_specialPercent;                 // +0x08: percentage at full strength
    unsigned int _m_numTiles;                         // +0x0c
    const TTileProps* _m_akTileProps; // +0x10
    _TGroundShapeProps m_ranges[kNumGroundShapes][2]; // +0x14, [shape][special]

    TGroundShape _getGroundShape(unsigned int tileNum) const
    {
        assert(tileNum < _m_numTiles);
        return _m_akTileProps[tileNum].m_groundShape;
    }
};

// Rock frames include the reflection in the artwork. Each combination
// of shape and reflection has its own range of frames.
class TRockTraits : public TTerrainTypeTraits {
public:
    // The first frame and frame count of one shape/flip subset of
    // _s_akTileProps.
    struct _TTileSubsetProps {
        unsigned int m_firstFrame;
        unsigned int m_numTiles;

        _TTileSubsetProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    class _TGroundShapeMap {
    public:
        _TTileSubsetProps m_ranges[kNumGroundShapes][2][2];  // [shape][flipX][flipY]

        _TGroundShapeMap();
        const _TTileSubsetProps& getSubsetProps(TGroundShape groundShape, TFlippedState flip) const
        {
            assert(groundShape >= 0 && groundShape < kNumGroundShapes);
            return m_ranges[groundShape][flip.m_flipX][flip.m_flipY];
        }
    };

    TRockTraits();
    virtual ~TRockTraits() {}
    VA(0x005b3a40, 0x03)
    MAC_ADDRESS(0x254f6c, 0x8)
    virtual bool hasSpecialTiles() const { return false; }
    virtual bool isTileSpecial(unsigned int tileNum) const;
    virtual TGroundShape getTileGroundShape(unsigned int tileNum) const;
    virtual unsigned int pickFullTile(
        unsigned int specialFrequency, unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const;
    virtual unsigned int pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        unsigned int requestedTileNum = (std::numeric_limits<unsigned int>::max)()) const;

    // VC6 needs public access from the nested _TGroundShapeMap constructor.
    static const TRmgTerrainTransitionEntry _s_akTileProps[RMG_FIXED_TRANSITION_FRAME_COUNT];

private:
    // Evidence: The editor places this private static between kDirtTraits and
    // kRoughTraits.
    static const _TGroundShapeMap _s_kGroundShapeMap;
};

} // namespace

extern TTerrainTypeTraits* const g_rmgTerrainRules[];

SIZE(TTerrainTypeTraits, 0x08);

VA(0x005b3850, 0x07)
MAC_ADDRESS(0x254b98, 0x48)
TTerrainTypeTraits::~TTerrainTypeTraits()
{
}

// Indexes the frames: each run of frames with the same shape and
// decoration becomes one range of m_ranges, its first frame and count.
VA(0x005b3780, 0xb3)
MAC_ADDRESS(0x254be0, 0xf4)
TNormalTerrainTypeTraits::TNormalTerrainTypeTraits(
    bool blendsWithOtherTerrain, bool allowsSeparatedNeighbours,
    unsigned int specialFrameChance, unsigned int entryCount, const TTileProps* entries)
    : TTerrainTypeTraits(blendsWithOtherTerrain, allowsSeparatedNeighbours),
      _m_specialPercent(specialFrameChance), _m_numTiles(entryCount), _m_akTileProps(entries)
{
    assert(_m_specialPercent <= 100);
    assert(_m_numTiles > 0);
    assert(_m_akTileProps != NULL);

    unsigned int index = 0;
    TGroundShape groundShape = _m_akTileProps[0].m_groundShape;
    bool special = _m_akTileProps[0].m_special;
    for (;;) {
        assert(groundShape >= 0 && groundShape < kNumGroundShapes);
        ++m_ranges[groundShape][special].m_numTiles;
        if (++index >= _m_numTiles)
            break;
        if (_m_akTileProps[index].m_groundShape != groundShape || _m_akTileProps[index].m_special != special) {
            groundShape = _m_akTileProps[index].m_groundShape;
            special = _m_akTileProps[index].m_special;
            m_ranges[groundShape][special].m_firstFrame = index;
        }
    }
}

VA(0x005b3860, 0x11)
MAC_ADDRESS(0x254ce4, 0x14)
bool TNormalTerrainTypeTraits::isTileSpecial(unsigned int tileNum) const
{
    assert(tileNum < _m_numTiles);
    return _m_akTileProps[tileNum].m_special;
}

VA(0x005b3880, 0x10)
MAC_ADDRESS(0x254cf8, 0x10)
TGroundShape TNormalTerrainTypeTraits::getTileGroundShape(unsigned int tileNum) const
{
    assert(tileNum < _m_numTiles);
    return _m_akTileProps[tileNum].m_groundShape;
}

// Keep a full tile if possible. Otherwise the brush strength scales
// the chance of drawing a frame from the special range.
VA(0x005b3890, 0x58)
MAC_ADDRESS(0x254d08, 0xc8)
unsigned int TNormalTerrainTypeTraits::pickFullTile(unsigned int specialFrequency, unsigned int requestedTileNum) const
{
    assert(specialFrequency <= TTerrainPlacementOp::s_kMaxSpecialTileFrequency);
    assert(requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || requestedTileNum < _m_numTiles);

    unsigned int tileNum;
    if (requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || _getGroundShape(requestedTileNum) != eGS_full) {
        const _TGroundShapeProps* pShapeProps;
        if (m_ranges[eGS_full][1].m_numTiles > 0) {
            unsigned int chance = _m_specialPercent * specialFrequency
                       / TTerrainPlacementOp::s_kMaxSpecialTileFrequency;
            if (static_cast<unsigned int>(rand() % 100) < chance)
                pShapeProps = &m_ranges[eGS_full][1];
            else
                pShapeProps = &m_ranges[eGS_full][0];
        } else {
            pShapeProps = &m_ranges[eGS_full][0];
        }
        assert(pShapeProps->m_numTiles != 0);
        tileNum = pShapeProps->m_firstFrame + rand() % pShapeProps->m_numTiles;
    } else
        tileNum = requestedTileNum;
    return tileNum;
}

// A change of reflection alone can reuse the same transition frame.
VA(0x005b38f0, 0x41)
MAC_ADDRESS(0x254dd0, 0x88)
unsigned int TNormalTerrainTypeTraits::pickTransitionTile(
    TGroundShape groundShape,
    TFlippedState requestedFlip,
    TFlippedState* pActualFlippedState,
    unsigned int requestedTileNum) const
{
    assert(groundShape >= 0 && groundShape < kNumGroundShapes);
    assert(groundShape != eGS_full);
    assert(pActualFlippedState != NULL);
    assert(requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || requestedTileNum < _m_numTiles);

    unsigned int frame;
    if (requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || _getGroundShape(requestedTileNum) != groundShape) {
        const _TGroundShapeProps& shapeProps = m_ranges[groundShape][0];
        assert(shapeProps.m_numTiles != 0);
        frame = shapeProps.m_firstFrame + rand() % shapeProps.m_numTiles;
    } else
        frame = requestedTileNum;
    *pActualFlippedState = requestedFlip;
    return frame;
}

// Indexes the rock frames the same way, by shape and both reflections.
VA(0x005b3940, 0xc5)
MAC_ADDRESS(0x254e58, 0xe4)
TRockTraits::_TGroundShapeMap::_TGroundShapeMap()
{
    unsigned int index = 0;
    TGroundShape groundShape = _s_akTileProps[0].m_groundShape;
    bool flipX = _s_akTileProps[0].m_flipX;
    bool flipY = _s_akTileProps[0].m_flipY;
    for (;;) {
        assert(groundShape >= 0 && groundShape < kNumGroundShapes);
        ++m_ranges[groundShape][flipX][flipY].m_numTiles;
        if (++index >= RMG_FIXED_TRANSITION_FRAME_COUNT)
            break;
        if (_s_akTileProps[index].m_groundShape != groundShape || _s_akTileProps[index].m_flipX != flipX
            || _s_akTileProps[index].m_flipY != flipY) {
            groundShape = _s_akTileProps[index].m_groundShape;
            flipX = _s_akTileProps[index].m_flipX;
            flipY = _s_akTileProps[index].m_flipY;
            m_ranges[groundShape][flipX][flipY].m_firstFrame = index;
        }
    }
}

DATA(0x006a4158)
const TRockTraits::_TGroundShapeMap TRockTraits::_s_kGroundShapeMap;

VA(0x005b3a20, 0x11)
MAC_ADDRESS(0x254f4c, 0x20)
TRockTraits::TRockTraits()
{
}

VA_COMPGEN(0x005b3a50, 0x21, SCALAR_DELETING_DTOR, TRockTraits)

// Rock has no decorated frames.
MAC_ADDRESS(0x259d44, 0x8)
bool TRockTraits::isTileSpecial(unsigned int tileNum) const
{
    assert(tileNum < sizeof(_s_akTileProps) / sizeof(_s_akTileProps[0]));
    return false;
}

VA(0x005b3a80, 0x11)
MAC_ADDRESS(0x254f74, 0x10)
TGroundShape TRockTraits::getTileGroundShape(unsigned int tileNum) const
{
    assert(tileNum < sizeof(_s_akTileProps) / sizeof(_s_akTileProps[0]));
    return _s_akTileProps[tileNum].m_groundShape;
}

// Keep a full rock frame if possible, else draw one of the eight.
VA(0x005b3aa0, 0x31)
MAC_ADDRESS(0x254f84, 0x94)
unsigned int TRockTraits::pickFullTile(unsigned int, unsigned int requestedTileNum) const
{
    assert(requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || requestedTileNum < sizeof(_s_akTileProps) / sizeof(_s_akTileProps[0]));

    unsigned int tileNum;
    if (requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || _s_akTileProps[requestedTileNum].m_groundShape != eGS_full) {
        const _TTileSubsetProps& subsetProps =
            _s_kGroundShapeMap.getSubsetProps(eGS_full, TFlippedState(false, false));
        assert(subsetProps.m_numTiles > 0);
        tileNum = subsetProps.m_firstFrame + rand() % subsetProps.m_numTiles;
    } else
        tileNum = requestedTileNum;
    return tileNum;
}

// A rock frame is drawn for the requested reflection and shown unflipped,
// because its artwork holds the reflection.
VA(0x005b3ae0, 0x74)
MAC_ADDRESS(0x255018, 0xd8)
unsigned int TRockTraits::pickTransitionTile(
    TGroundShape groundShape, TFlippedState requestedFlip,
    TFlippedState* pActualFlippedState, unsigned int requestedTileNum) const
{
    assert(groundShape >= 0 && groundShape < kNumGroundShapes);
    assert(groundShape != eGS_full);
    assert(pActualFlippedState != NULL);
    assert(requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || requestedTileNum < sizeof(_s_akTileProps) / sizeof(_s_akTileProps[0]));

    unsigned int tileNum;
    if (requestedTileNum == (std::numeric_limits<unsigned int>::max)()
        || _s_akTileProps[requestedTileNum].m_groundShape != groundShape
        || _s_akTileProps[requestedTileNum].m_flipX != requestedFlip.m_flipX
        || _s_akTileProps[requestedTileNum].m_flipY != requestedFlip.m_flipY) {
        const _TTileSubsetProps& subsetProps =
            _s_kGroundShapeMap.getSubsetProps(groundShape, requestedFlip);
        assert(subsetProps.m_numTiles > 0);
        tileNum = subsetProps.m_firstFrame + rand() % subsetProps.m_numTiles;
    } else
        tileNum = requestedTileNum;
    *pActualFlippedState = TFlippedState(false, false);
    return tileNum;
}

// Each rock frame records its shape and both reflections. For a north-west
// corner the two edges e move as shown. North is up.
//   none   flipX  flipY  both
//   . e .  . e .  . . .  . . .
//   e C .  . C e  e C .  . C e
//   . . .  . . .  . e .  . e .
// The first eight frames are full tiles. The rest are paired hard edges,
// with horizontal or vertical reflections omitted for symmetrical shapes.
DATA(0x006424a8)
const TRmgTerrainTransitionEntry TRockTraits::_s_akTileProps[RMG_FIXED_TRANSITION_FRAME_COUNT] = {
    {eGS_full, false, false}, {eGS_full, false, false}, {eGS_full, false, false},
    {eGS_full, false, false}, {eGS_full, false, false}, {eGS_full, false, false},
    {eGS_full, false, false}, {eGS_full, false, false},
    {SHAPE_N_W_HARD, false, false}, {SHAPE_N_W_HARD, false, false}, {SHAPE_N_W_HARD, true, false},
    {SHAPE_N_W_HARD, true, false}, {SHAPE_N_W_HARD, false, true}, {SHAPE_N_W_HARD, false, true},
    {SHAPE_N_W_HARD, true, true}, {SHAPE_N_W_HARD, true, true},
    {SHAPE_W_HARD, false, false}, {SHAPE_W_HARD, false, false}, {SHAPE_W_HARD, true, false},
    {SHAPE_W_HARD, true, false},
    {SHAPE_N_HARD, false, false}, {SHAPE_N_HARD, false, false}, {SHAPE_N_HARD, false, true},
    {SHAPE_N_HARD, false, true},
    {SHAPE_SE_HARD, false, false}, {SHAPE_SE_HARD, false, false}, {SHAPE_SE_HARD, true, false},
    {SHAPE_SE_HARD, true, false}, {SHAPE_SE_HARD, false, true}, {SHAPE_SE_HARD, false, true},
    {SHAPE_SE_HARD, true, true}, {SHAPE_SE_HARD, true, true},
    {SHAPE_N_W_DIAG_HARD, false, false}, {SHAPE_N_W_DIAG_HARD, false, false},
    {SHAPE_N_W_DIAG_HARD, true, false}, {SHAPE_N_W_DIAG_HARD, true, false},
    {SHAPE_N_W_DIAG_HARD, false, true}, {SHAPE_N_W_DIAG_HARD, false, true},
    {SHAPE_N_W_DIAG_HARD, true, true}, {SHAPE_N_W_DIAG_HARD, true, true},
    {SHAPE_SE_DIAG_HARD, false, false}, {SHAPE_SE_DIAG_HARD, false, false},
    {SHAPE_SE_DIAG_HARD, true, false}, {SHAPE_SE_DIAG_HARD, true, false},
    {SHAPE_SE_DIAG_HARD, false, true}, {SHAPE_SE_DIAG_HARD, false, true},
    {SHAPE_SE_DIAG_HARD, true, true}, {SHAPE_SE_DIAG_HARD, true, true},
};

// Each tileset's frames in order: the shape a frame draws and whether it is
// a special (decorated) full tile. The six land terrains other than dirt
// and sand share the first table.
DATA(0x00642628)
static const TNormalTerrainTypeTraits::TTileProps g_rmgLandPatternEntries[79] = {
    {SHAPE_N_W_BLEND, false}, {SHAPE_N_W_BLEND, false}, {SHAPE_N_W_BLEND, false},
    {SHAPE_N_W_BLEND, false},
    {SHAPE_W_BLEND, false}, {SHAPE_W_BLEND, false}, {SHAPE_W_BLEND, false}, {SHAPE_W_BLEND, false},
    {SHAPE_N_BLEND, false}, {SHAPE_N_BLEND, false}, {SHAPE_N_BLEND, false}, {SHAPE_N_BLEND, false},
    {SHAPE_SE_BLEND, false}, {SHAPE_SE_BLEND, false}, {SHAPE_SE_BLEND, false},
    {SHAPE_SE_BLEND, false}, {SHAPE_N_W_DIAG_BLEND, false}, {SHAPE_N_W_DIAG_BLEND, false},
    {SHAPE_SE_DIAG_BLEND, false}, {SHAPE_SE_DIAG_BLEND, false},
    {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false},
    {SHAPE_N_W_HARD, false},
    {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false},
    {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false},
    {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false},
    {SHAPE_N_W_DIAG_HARD, false}, {SHAPE_N_W_DIAG_HARD, false},
    {SHAPE_SE_DIAG_HARD, false}, {SHAPE_SE_DIAG_HARD, false}, {SHAPE_NW_SE_BLEND, false},
    {SHAPE_NW_BLEND_SE_HARD, false}, {SHAPE_NW_SE_HARD, false}, {SHAPE_E_BLEND_SW_HARD, false},
    {SHAPE_S_BLEND_NE_HARD, false}, {SHAPE_E_BLEND_SE_HARD, false}, {SHAPE_S_BLEND_SE_HARD, false},
    {SHAPE_E_HARD_SW_BLEND, false}, {SHAPE_S_HARD_NE_BLEND, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {SHAPE_N_W_SE_BLEND, false}, {SHAPE_N_W_SE_HARD, false}, {SHAPE_N_W_BLEND_SE_HARD, false},
    {SHAPE_N_W_HARD_SE_BLEND, false}, {SHAPE_E_S_BLEND_NE_SW_HARD, false},
    {SHAPE_E_S_BLEND_SE_HARD, false},
};

DATA(0x006428a0)
static const TNormalTerrainTypeTraits::TTileProps g_rmgDirtPatternEntries[46] = {
    {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false},
    {SHAPE_N_W_HARD, false},
    {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false},
    {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false},
    {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false},
    {SHAPE_N_W_DIAG_HARD, false}, {SHAPE_N_W_DIAG_HARD, false},
    {SHAPE_SE_DIAG_HARD, false}, {SHAPE_SE_DIAG_HARD, false}, {SHAPE_NW_SE_HARD, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {SHAPE_N_W_SE_HARD, false},
};

DATA(0x00642a10)
static const TNormalTerrainTypeTraits::TTileProps g_rmgSandPatternEntries[24] = {
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
    {eGS_full, true}, {eGS_full, true}, {eGS_full, true}, {eGS_full, true},
};

DATA(0x00642ad0)
static const TNormalTerrainTypeTraits::TTileProps g_rmgWaterPatternEntries[33] = {
    {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false}, {SHAPE_N_W_HARD, false},
    {SHAPE_N_W_HARD, false},
    {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false}, {SHAPE_W_HARD, false},
    {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false}, {SHAPE_N_HARD, false},
    {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false}, {SHAPE_SE_HARD, false},
    {SHAPE_N_W_DIAG_HARD, false}, {SHAPE_N_W_DIAG_HARD, false},
    {SHAPE_SE_DIAG_HARD, false}, {SHAPE_SE_DIAG_HARD, false}, {SHAPE_NW_SE_HARD, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
    {eGS_full, false}, {eGS_full, false}, {eGS_full, false}, {eGS_full, false},
};

// One rule object per terrain: whether it blends into its neighbours (see
// getTransType), whether its groups may stand apart, the chance of a
// decorated full tile at full brush strength, and its frames.
//
//                 blends  separated  special  frames
//   dirt          yes     yes        50 %     46, its own
//   sand          no      yes        70 %     24, its own (full tiles only)
//   grass         yes     yes        50 %     79, the land table
//   snow          yes     yes        80 %     79
//   swamp         yes     yes        80 %     79
//   rough         yes     yes        80 %     79
//   subterranean  yes     yes        60 %     79
//   lava          yes     yes        80 %     79
//   water         no      no          0 %     33, its own
//   rock          no      no          -       the fixed rock frames
//                                             (TRockTraits)
//
// Evidence: The names follow their common order in the game and editor
// (docs/vc6/data-layout.md).
namespace {

DATA(0x006a48d0)
TNormalTerrainTypeTraits kDirtTraits(true, true, 50, 46, g_rmgDirtPatternEntries);

VA_COMPGEN(0x005b3b60, 0x23, STATIC_CTOR, kDirtTraits)

VA_COMPGEN(0x005b3b90, 0x0a, STATIC_DTOR, kDirtTraits)
DATA(0x006a44f8)
TNormalTerrainTypeTraits kSandTraits(false, true, 70, 24, g_rmgSandPatternEntries);

VA_COMPGEN(0x005b3ba0, 0x23, STATIC_CTOR, kSandTraits)

VA_COMPGEN(0x005b3bd0, 0x0a, STATIC_DTOR, kSandTraits)
DATA(0x006a3d88)
TNormalTerrainTypeTraits kGrassTraits(true, true, 50, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3be0, 0x23, STATIC_CTOR, kGrassTraits)

VA_COMPGEN(0x005b3c10, 0x0a, STATIC_DTOR, kGrassTraits)
DATA(0x006a3f70)
TNormalTerrainTypeTraits kSnowTraits(true, true, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3c20, 0x23, STATIC_CTOR, kSnowTraits)

VA_COMPGEN(0x005b3c50, 0x0a, STATIC_DTOR, kSnowTraits)
DATA(0x006a46e0)
TNormalTerrainTypeTraits kSwampTraits(true, true, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3c60, 0x23, STATIC_CTOR, kSwampTraits)

VA_COMPGEN(0x005b3c90, 0x0a, STATIC_DTOR, kSwampTraits)
DATA(0x006a4ab8)
TNormalTerrainTypeTraits kRoughTraits(true, true, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3ca0, 0x23, STATIC_CTOR, kRoughTraits)

VA_COMPGEN(0x005b3cd0, 0x0a, STATIC_DTOR, kRoughTraits)
DATA(0x006a5070)
TNormalTerrainTypeTraits kSubterraneanTraits(true, true, 60, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3ce0, 0x23, STATIC_CTOR, kSubterraneanTraits)

VA_COMPGEN(0x005b3d10, 0x0a, STATIC_DTOR, kSubterraneanTraits)
DATA(0x006a4e88)
TNormalTerrainTypeTraits kLavaTraits(true, true, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3d20, 0x23, STATIC_CTOR, kLavaTraits)

VA_COMPGEN(0x005b3d50, 0x0a, STATIC_DTOR, kLavaTraits)
DATA(0x006a4ca0)
TNormalTerrainTypeTraits kWaterTraits(false, false, 0, 33, g_rmgWaterPatternEntries);

VA_COMPGEN(0x005b3d60, 0x23, STATIC_CTOR, kWaterTraits)
VA_COMPGEN_AT(h3maped, 0x004bacce, 0x17, STATIC_CTOR, kWaterTraits)

VA_COMPGEN(0x005b3d90, 0x0a, STATIC_DTOR, kWaterTraits)
DATA(0x006a48c8)
TRockTraits kRockTraits;

VA_COMPGEN(0x005b3da0, 0x16, STATIC_CTOR, kRockTraits)

VA_COMPGEN(0x005b3dc0, 0x0a, STATIC_DTOR, kRockTraits)

} // namespace

DATA(0x00642bd8)
TTerrainTypeTraits* const g_rmgTerrainRules[kNumTerrainTypes] = {
    &kDirtTraits, &kSandTraits, &kGrassTraits, &kSnowTraits,
    &kSwampTraits, &kRoughTraits, &kSubterraneanTraits,
    &kLavaTraits, &kWaterTraits, &kRockTraits
};

// Read the eight neighbours in the order selected by the two flips.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
DATA(0x00642c00)
const ETileDirection g_rmgReflectedNeighbours[2][2][kNumDirs] = {
    {
        {TILE_DIR_NORTH, TILE_DIR_NORTHEAST, TILE_DIR_EAST, TILE_DIR_SOUTHEAST,
         TILE_DIR_SOUTH, TILE_DIR_SOUTHWEST, TILE_DIR_WEST, TILE_DIR_NORTHWEST}, // none
        {TILE_DIR_SOUTH, TILE_DIR_SOUTHEAST, TILE_DIR_EAST, TILE_DIR_NORTHEAST,
         TILE_DIR_NORTH, TILE_DIR_NORTHWEST, TILE_DIR_WEST, TILE_DIR_SOUTHWEST} // flipY
    },
    {
        {TILE_DIR_NORTH, TILE_DIR_NORTHWEST, TILE_DIR_WEST, TILE_DIR_SOUTHWEST,
         TILE_DIR_SOUTH, TILE_DIR_SOUTHEAST, TILE_DIR_EAST, TILE_DIR_NORTHEAST}, // flipX
        {TILE_DIR_SOUTH, TILE_DIR_SOUTHWEST, TILE_DIR_WEST, TILE_DIR_NORTHWEST,
         TILE_DIR_NORTH, TILE_DIR_NORTHEAST, TILE_DIR_EAST, TILE_DIR_SOUTHEAST} // both
    }
};

// Painting changes both the map and its cached copy.
MAC_ADDRESS(0x2550f0, 0xc4)
void TTerrainPlacementOp::_TImpl::_setTileInfo(
    const TTilePoint& point, const TAbstractMap::TTileInfo& tile)
{
    m_adapter->setTileInfo(point, tile);
    _TTileCache& packed = m_packedCells[point.y() * m_size.x() + point.x()];
    packed.m_initialized = 1;
    packed.m_terrain = tile.m_terrain;
    packed.m_frame = tile.m_frame;
    packed.m_flipX = tile.m_flipX;
    packed.m_flipY = tile.m_flipY;
}

// A cache miss reads the map once and leaves the map untouched.
VA(0x005b3dd0, 0x6f)
MAC_ADDRESS(0x2551b4, 0xd0)
void TTerrainPlacementOp::_TImpl::_loadTileCache(
    const TTilePoint& point, unsigned int index) const
{
    TAbstractMap::TTileInfo tile = m_adapter->getTileInfo(point);
    _TTileCache& packed = m_packedCells[index];
    packed.m_initialized = 1;
    packed.m_terrain = tile.m_terrain;
    packed.m_frame = tile.m_frame;
    packed.m_flipX = tile.m_flipX;
    packed.m_flipY = tile.m_flipY;
}

// The map editor can reroll full tiles without disturbing any edges.
VA_AT(h3maped, 0x004bae0d, 0xe4)
void TTerrainPlacementOp::_TImpl::repaintMap(TTerrainPlacementOp::TAbstractMap* map, unsigned int specialTileFrequency)
{
    assert(map != NULL);

    TTilePoint size = map->getDimensions();
    for (unsigned int y = 0; y < size.y(); ++y)
        for (unsigned int x = 0; x < size.x(); ++x) {
            TTerrainType terrain = map->getTileTerrainType(TTilePoint(x, y));
            TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
            if (rule->hasSpecialTiles() && rule->getTileGroundShape(map->getTileNum(TTilePoint(x, y))) == eGS_full) {
                unsigned int frequency = _computeEffectiveFrequency(
                    specialTileFrequency, *map, TTilePoint(x, y), terrain);
                unsigned int frame = rule->pickFullTile(frequency);
                map->setTileNum(TTilePoint(x, y), frame);
            }
        }
}

// Halve the frequency for each special neighbour of the same terrain.
VA_AT(h3maped, 0x004baef1, 0x148)
unsigned int TTerrainPlacementOp::_TImpl::_computeEffectiveFrequency(unsigned int specialTileFrequency,
    const TTerrainPlacementOp::TAbstractMap& mapLayer, const TTilePoint& point, TTerrainType terrainType)
{
    TTilePoint size = mapLayer.getDimensions();
    assert(terrainType >= 0 && terrainType < kNumTerrainTypes);
    assert(point.x() < size.x());
    assert(point.y() < size.y());
    TTerrainTypeTraits* rule = g_rmgTerrainRules[terrainType];
    if (point.x() > 0) {
        TAbstractMap::TTileInfo tile = mapLayer.getTileInfo(TTilePoint(point.x() - 1, point.y()));
        if (tile.m_terrain == terrainType && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    if (point.y() > 0) {
        TAbstractMap::TTileInfo tile = mapLayer.getTileInfo(TTilePoint(point.x(), point.y() - 1));
        if (tile.m_terrain == terrainType && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    // Retail bug: the east neighbour uses the point's x for its row (0x4bafbd).
    if (point.x() < size.x() - 1) {
        TAbstractMap::TTileInfo tile = mapLayer.getTileInfo(TTilePoint(point.x() + 1, point.x()));
        if (tile.m_terrain == terrainType && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    if (point.y() < size.y() - 1) {
        TAbstractMap::TTileInfo tile = mapLayer.getTileInfo(TTilePoint(point.x(), point.y() + 1));
        if (tile.m_terrain == terrainType && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    return specialTileFrequency;
}

namespace {
// The kind of edge a cell draws towards a neighbour of another terrain:
//
//   cell \ neighbour   same   sand, water, rock   other land
//   sand               -      -                   -
//   dirt               -      hard                -
//   other land         -      hard                blend
//   water, rock        -      hard                hard
//
// A dirt cell draws no edge towards land that blends: that land draws the
// blend over the dirt.
//
// Evidence: Loki TerrainPlacement.cpp lines 900 and 901 check both terrain
// types before the rule table is read.
VA(0x005b3e40, 0x38)
MAC_ADDRESS(0x255284, 0x64)
TTransType getTransType(TTerrainType terr1, TTerrainType terr2)
{
    assert(terr1 >= 0 && terr1 < kNumTerrainTypes);
    assert(terr2 >= 0 && terr2 < kNumTerrainTypes);
    if (terr1 == terr2 || terr1 == eTerrainSand)
        return RMG_NEIGHBOUR_NO_EDGE;
    if (!g_rmgTerrainRules[terr1]->m_blendsWithOtherTerrain
        || !g_rmgTerrainRules[terr2]->m_blendsWithOtherTerrain)
        return RMG_NEIGHBOUR_HARD_EDGE;
    return terr1 == eTerrainDirt ? RMG_NEIGHBOUR_NO_EDGE : RMG_NEIGHBOUR_BLEND_EDGE;
}

} // namespace

// Try all four reflections of the most specific shape before trying the
// next shape. Ordinary edges and isolated corners come last.
VA_AT(h3maped, 0x004bb075, 0x558)
VA(0x005b3e80, 0x75f)
MAC_ADDRESS(0x2552e8, 0x980)
TGroundShape TTerrainPlacementOp::_TImpl::_computeGroundShape(
    const TTransType (&neighbours)[kNumDirs], TFlippedState* flip)
{
    DATA_COMPGEN_GUARD(0x006a52a1, akFlippedGuard, akFlipped)

    VA_COMPGEN(0x005b45e0, 0x1, STATIC_DTOR, akFlipped)
    DATA(0x006A52B8)
    static const TFlippedState akFlipped[TILE_REFLECTION_COUNT] = {
        TFlippedState(false, false), TFlippedState(false, true),
        TFlippedState(true, false), TFlippedState(true, true)
    };
    unsigned int i;
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
                neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = akFlipped[i];
                return SHAPE_E_S_BLEND_NE_SW_HARD;
            }
            if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = akFlipped[i];
                return SHAPE_E_S_BLEND_SE_HARD;
            }
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHEAST]] != RMG_NEIGHBOUR_NO_EDGE) {
                *flip = akFlipped[i];
                return neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE ? SHAPE_N_W_SE_BLEND : SHAPE_N_W_BLEND_SE_HARD;
            }
        } else if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
                   neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHEAST]] != RMG_NEIGHBOUR_NO_EDGE) {
                *flip = akFlipped[i];
                return neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE ? SHAPE_N_W_SE_HARD : SHAPE_N_W_HARD_SE_BLEND;
            }
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHWEST]] != RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = akFlipped[i];
                return SHAPE_E_HARD_SW_BLEND;
            } else {
                *flip = !akFlipped[i];
                return SHAPE_N_W_HARD;
            }
        }
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_HARD_EDGE) {
            if (neighbours[order[TILE_DIR_NORTHEAST]] != RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = akFlipped[i];
                return SHAPE_S_HARD_NE_BLEND;
            } else {
                *flip = !akFlipped[i];
                return SHAPE_N_W_HARD;
            }
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            if (neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_E_BLEND_SW_HARD;
            if (neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_S_BLEND_NE_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_N_W_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_N_W_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_E_BLEND_SW_HARD;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_S_BLEND_NE_HARD;
        }
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_E_HARD_SW_BLEND;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_S_HARD_NE_BLEND;
        }
        if ((neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
             neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) ||
            (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
             neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE)) {
            *flip = akFlipped[i];
            return SHAPE_N_W_BLEND;
        }
        if ((neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE &&
             neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) ||
            (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
             neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE)) {
            *flip = akFlipped[i];
            return SHAPE_N_W_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_E_BLEND_SE_HARD;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_S_BLEND_SE_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_N_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_N_HARD;
        }
        if (neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_W_BLEND;
        }
        if (neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_W_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_NW_SE_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_NW_BLEND_SE_HARD;
        }
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_NW_SE_HARD;
        }
    }
    for (i = 0; i < TILE_REFLECTION_COUNT; ++i) {
        const ETileDirection* const order =
            g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_SE_BLEND;
        }
        if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = akFlipped[i];
            return SHAPE_SE_HARD;
        }
    }
    *flip = TFlippedState(false, false);
    return eGS_full;
}

// Evidence: SoD 3.1 0x6bcbb2 and Mac 0x255c68 both query the map directly. The
// returned size is assigned after the two sets have been constructed. SoD
// calls TPoint::y at 0x6bcbe2 and TPoint::x at 0x6bcbef on that size.
VA(0x005b45f0, 0x26d)
MAC_ADDRESS(0x255c68, 0xbc)
TTerrainPlacementOp::_TImpl::_TImpl(
    TTerrainPlacementOp::TAbstractMap* newAdapter, TTerrainType terrain, unsigned int strength)
    : m_adapter(newAdapter), _m_terrainType(terrain), m_transitionStrength(strength)
{
    assert(m_adapter != NULL);
    assert(_m_terrainType >= 0 && _m_terrainType < kNumTerrainTypes);
    assert(m_transitionStrength <= s_kMaxSpecialTileFrequency);

    m_size = m_adapter->getDimensions();
    m_packedCells.resize(m_size.y() * m_size.x(), _TTileCache());
}

inline TTerrainType TTerrainPlacementOp::_TImpl::_getTileTerrainType(const TTilePoint& point) const
{
    return static_cast<TTerrainType>(_getTileCache(point).m_terrain);
}

VA(0x005b48d0, 0x8d)
inline const TTerrainPlacementOp::_TImpl::_TTileCache& TTerrainPlacementOp::_TImpl::_getTileCache(
    const TTilePoint& point) const
{
    unsigned int index = point.y() * m_size.x() + point.x();
    if (!m_packedCells[index].m_initialized)
        _loadTileCache(point, index);
    return m_packedCells[index];
}

// Finish the old brush before changing its terrain or frequency.
//
// Evidence: Loki checks the map, terrain and frequency when creating the
// brush. Repeating those checks on reset is inferred. Omitting the map check
// makes VC6 expand _Distance in reset at 0x5b7520.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the three asserts are copied
// from the constructor for inline cost; nothing native shows them in reset.
MAC_ADDRESS(0x255ea4, 0x4c)
void TTerrainPlacementOp::_TImpl::reset(TTerrainType terrain, unsigned int strength)
{
    assert(m_adapter != NULL);
    assert(terrain >= 0 && terrain < kNumTerrainTypes);
    assert(strength <= s_kMaxSpecialTileFrequency);
    finish();
    _m_terrainType = terrain;
    m_transitionStrength = strength;
}

// Repainting the same terrain picks a new unflipped frame without
// putting the cell through the gap repair pass.
VA(0x005b4960, 0x1b2)
MAC_ADDRESS(0x255ef0, 0x11c)
void TTerrainPlacementOp::_TImpl::operator()(
    unsigned int left, unsigned int top,
    unsigned int rectangleWidth, unsigned int rectangleHeight)
{
    assert(left < m_size.x());
    assert(top < m_size.y());

    unsigned int right = left + rectangleWidth;
    unsigned int bottom = top + rectangleHeight;
    assert(right <= m_size.x());
    assert(bottom <= m_size.y());
    TTilePoint point;
    for (point.y(top); point.y() < bottom; point.y(point.y() + 1)) {
        for (point.x(left); point.x() < right; point.x(point.x() + 1)) {
            if (_m_terrainType != _getTileTerrainType(point)) {
                _placeTile(point);
            } else {
                _setTileInfo(point, TAbstractMap::TTileInfo(_m_terrainType, _pickFullTile(point, _m_terrainType)));
            }
        }
    }
}

inline bool TTerrainPlacementOp::_TImpl::_isInvalidHoriz(const TTilePoint& point) const
{
    return _wouldBeInvalidHoriz(point, _getTileTerrainType(point));
}

inline bool TTerrainPlacementOp::_TImpl::_isInvalidVert(const TTilePoint& point) const
{
    return _wouldBeInvalidVert(point, _getTileTerrainType(point));
}

// A new tile can close a gap or divide its neighbours. Recheck the
// neighbours first so every pending gap still needs a repair.
VA_AT(h3maped, 0x004bb74b, 0x2c8)
VA(0x005b4b20, 0x5cb)
MAC_ADDRESS(0x256014, 0x580)
void TTerrainPlacementOp::_TImpl::_placeTile(const TTilePoint& point)
{
    _setTileInfo(point, TAbstractMap::TTileInfo(_m_terrainType, _pickFullTile(point, _m_terrainType)));

    if (m_otherTerrainPoints.find(point) != m_otherTerrainPoints.end())
        m_otherTerrainPoints.erase(point);

    if (g_rmgTerrainRules[_m_terrainType]->m_allowsSeparatedNeighbours) {
        if (point.y() > 0) {
            TTilePoint nearby(point.x(), point.y() - 1);
            if (_m_invalidSet.find(nearby) != _m_invalidSet.end()
                && !_isInvalidHoriz(nearby)) {
                _m_invalidSet.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.y() < m_size.y() - 1) {
            TTilePoint nearby(point.x(), point.y() + 1);
            if (_m_invalidSet.find(nearby) != _m_invalidSet.end()
                && !_isInvalidHoriz(nearby)) {
                _m_invalidSet.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.x() > 0) {
            TTilePoint nearby(point.x() - 1, point.y());
            if (_m_invalidSet.find(nearby) != _m_invalidSet.end()
                && !_isInvalidVert(nearby)) {
                _m_invalidSet.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.x() < m_size.x() - 1) {
            TTilePoint nearby(point.x() + 1, point.y());
            if (_m_invalidSet.find(nearby) != _m_invalidSet.end()
                && !_isInvalidVert(nearby)) {
                _m_invalidSet.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
    } else {
        bool neighbourExists[kNumDirs];
        _computeAdjacentDirs(point, neighbourExists);
        for (unsigned int direction = 0; direction < kNumDirs; ++direction) {
            if (!neighbourExists[direction])
                continue;
            TTilePoint nearby = TPoint<int>(point) + akAdjOffset[direction];
            if (_getTileTerrainType(nearby) == _m_terrainType)
                if (_m_invalidSet.find(nearby) != _m_invalidSet.end()) {
                    if (!_isInvalid(nearby)) {
                        _m_invalidSet.erase(nearby);
                        _validTilePlaced(nearby);
                    }
                } else if (_isInvalid(nearby))
                    _m_invalidSet.insert(nearby);
        }
    }
    if (_isInvalid(point)) {
        assert(_m_invalidSet.find(point) == _m_invalidSet.end());
        _m_invalidSet.insert(point);
    } else
        _validTilePlaced(point);
}

// A painted cell that needs no repair queues cells of other terrains round
// it for a check: the cell above, or else the one below; the cell to the
// left, or else the one to the right; and each diagonal cell of a terrain
// whose groups must touch (water or rock).
VA(0x005b50f0, 0x34e)
MAC_ADDRESS(0x2565ac, 0x638)
void TTerrainPlacementOp::_TImpl::_validTilePlaced(const TTilePoint& point)
{
    assert(_getTileTerrainType(point) == _m_terrainType);

    if (point.y() > 0
        && _getTileTerrainType(TTilePoint(point.x(), point.y() - 1)) != _m_terrainType) {
        m_otherTerrainPoints.insert(TTilePoint(point.x(), point.y() - 1));
    } else if (point.y() < m_size.y() - 1
        && _getTileTerrainType(TTilePoint(point.x(), point.y() + 1)) != _m_terrainType) {
        m_otherTerrainPoints.insert(TTilePoint(point.x(), point.y() + 1));
    }
    if (point.x() > 0
        && _getTileTerrainType(TTilePoint(point.x() - 1, point.y())) != _m_terrainType) {
        m_otherTerrainPoints.insert(TTilePoint(point.x() - 1, point.y()));
    } else if (point.x() < m_size.x() - 1
        && _getTileTerrainType(TTilePoint(point.x() + 1, point.y())) != _m_terrainType) {
        m_otherTerrainPoints.insert(TTilePoint(point.x() + 1, point.y()));
    }
    if (point.x() > 0 && point.y() > 0) {
        TTilePoint nearby(point.x() - 1, point.y() - 1);
        TTerrainType terrain = _getTileTerrainType(nearby);
        if (terrain != _m_terrainType
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() < m_size.x() - 1 && point.y() > 0) {
        TTilePoint nearby(point.x() + 1, point.y() - 1);
        TTerrainType terrain = _getTileTerrainType(nearby);
        if (terrain != _m_terrainType
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() > 0 && point.y() < m_size.y() - 1) {
        TTilePoint nearby(point.x() - 1, point.y() + 1);
        TTerrainType terrain = _getTileTerrainType(nearby);
        if (terrain != _m_terrainType
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() < m_size.x() - 1 && point.y() < m_size.y() - 1) {
        TTilePoint nearby(point.x() + 1, point.y() + 1);
        TTerrainType terrain = _getTileTerrainType(nearby);
        if (terrain != _m_terrainType
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
}

// Repair one-cell gaps first. When neighbouring groups must touch, fill
// the smallest gap until only one remains. A side weighs twice as much
// as a corner, so diagonal gaps cost less to fill.
//
//   . N .     Prefer a neighbour that already needs repair. Otherwise
//   W @ E     avoid creating a gap across the other axis. Ties go to
//   . S .     north for a vertical gap and west for a horizontal gap.
VA_AT(h3maped, 0x004bbd01, 0x2cb)
VA(0x005b5440, 0x628)
MAC_ADDRESS(0x256be4, 0x630)
void TTerrainPlacementOp::_TImpl::_validateTile(const TTilePoint& point)
{
    assert(_getTileTerrainType(point) == _m_terrainType);

    if (_isInvalidVert(point)) {
        assert(point.y() > 0);
        assert(point.y() < m_size.y() - 1);
        if (_isInvalid(TTilePoint(point.x(), point.y() - 1))
            || (!_isInvalid(TTilePoint(point.x(), point.y() + 1))
                && (!_wouldBeInvalidHoriz(TTilePoint(point.x(), point.y() - 1), _m_terrainType)
                    || _wouldBeInvalidHoriz(TTilePoint(point.x(), point.y() + 1), _m_terrainType))))
            _placeTile(TTilePoint(point.x(), point.y() - 1));
        else
            _placeTile(TTilePoint(point.x(), point.y() + 1));
    }
    if (_isInvalidHoriz(point)) {
        assert(point.x() > 0);
        assert(point.x() < m_size.x() - 1);
        if (_isInvalid(TTilePoint(point.x() - 1, point.y()))
            || (!_isInvalid(TTilePoint(point.x() + 1, point.y()))
                && (!_wouldBeInvalidVert(TTilePoint(point.x() - 1, point.y()), _m_terrainType)
                    || _wouldBeInvalidVert(TTilePoint(point.x() + 1, point.y()), _m_terrainType))))
            _placeTile(TTilePoint(point.x() - 1, point.y()));
        else
            _placeTile(TTilePoint(point.x() + 1, point.y()));
    }

    if (!g_rmgTerrainRules[_m_terrainType]->m_allowsSeparatedNeighbours &&
        _hasMultipleAdjSimilarSpans(point)) {
        bool matches[kNumDirs];
        _computeAdjacentSimilar(point, matches);
        TRmgTerrainGap aAdjDifferentSpan[kNumDirs / 2];
        unsigned int numAdjDifferentSpans = 0;
        unsigned int startDir = 0;
        while (!matches[startDir]) {
            ++startDir;
            assert(startDir < kNumDirs);
        }

        unsigned int direction = startDir;
        for (;;) {
            do {
                direction = (direction + 1) & TILE_DIRECTION_MASK;
                if (direction == startDir)
                    goto gapsBuilt;
            } while (matches[direction]);
            unsigned int currentGap = numAdjDifferentSpans++;
            aAdjDifferentSpan[currentGap].m_weight = 0;
            aAdjDifferentSpan[currentGap].m_start = direction;
            aAdjDifferentSpan[currentGap].m_length = 0;
            do {
                aAdjDifferentSpan[currentGap].m_weight += (direction & 1) ? 1 : 2;
                ++aAdjDifferentSpan[currentGap].m_length;
                direction = (direction + 1) & TILE_DIRECTION_MASK;
                if (direction == startDir)
                    goto gapsBuilt;
            } while (!matches[direction]);
        }

    gapsBuilt:
        assert(numAdjDifferentSpans > 1
                    && numAdjDifferentSpans <= sizeof(aAdjDifferentSpan) / sizeof(aAdjDifferentSpan[0]));
        bool neighbourExists[kNumDirs];
        _computeAdjacentDirs(point, neighbourExists);
        do {
            unsigned int smallest = 0;
            unsigned int smallestWeight = aAdjDifferentSpan[0].m_weight;
            unsigned int gap;
            for (gap = 1; gap < numAdjDifferentSpans; ++gap) {
                if (aAdjDifferentSpan[gap].m_weight < smallestWeight) {
                    smallest = gap;
                    smallestWeight = aAdjDifferentSpan[gap].m_weight;
                }
            }
            for (direction = aAdjDifferentSpan[smallest].m_start;
                 direction != ((aAdjDifferentSpan[smallest].m_start
                              + aAdjDifferentSpan[smallest].m_length) & TILE_DIRECTION_MASK);
                 direction = (direction + 1) & TILE_DIRECTION_MASK) {
                if (neighbourExists[direction]) {
                    TTilePoint neighbour = TPoint<int>(point) + akAdjOffset[direction];
                    _placeTile(neighbour);
                }
            }
            --numAdjDifferentSpans;
            while (smallest < numAdjDifferentSpans) {
                aAdjDifferentSpan[smallest] = aAdjDifferentSpan[smallest + 1];
                ++smallest;
            }
        } while (numAdjDifferentSpans > 1);
    }
}

// Each cell counts its boundaries toward the neighbours that follow it
// in scan order (E, SE, S and SW), so every boundary is counted once.
// North is up; C counts its boundary with each o.
//   . . .
//   . C o
//   o o o
VA(0x005b5a70, 0x8a7)
MAC_ADDRESS(0x257214, 0xd54)
void TTerrainPlacementOp::_TImpl::_processTransitions()
{
    std::vector<unsigned char> edgeCounts(m_size.x() * m_size.y());
    TTerrainType terrain;
    TTilePoint point;

    for (point.y(0); point.y() < m_size.y() - 1; point.y(point.y() + 1)) {
        terrain = _getTileTerrainType(TTilePoint(0, point.y()));

        if (_getTileTerrainType(TTilePoint(1, point.y())) != terrain) {
            ++edgeCounts[point.y() * m_size.x()];
            ++edgeCounts[point.y() * m_size.x() + 1];
        }
        if (_getTileTerrainType(TTilePoint(1, point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * m_size.x()];
            ++edgeCounts[(point.y() + 1) * m_size.x() + 1];
        }
        if (_getTileTerrainType(TTilePoint(0, point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * m_size.x()];
            ++edgeCounts[(point.y() + 1) * m_size.x()];
        }

        for (point.x(1); point.x() < m_size.x() - 1; point.x(point.x() + 1)) {
            terrain = _getTileTerrainType(point);

            if (_getTileTerrainType(TTilePoint(point.x() + 1, point.y())) != terrain) {
                ++edgeCounts[point.y() * m_size.x() + point.x()];
                ++edgeCounts[point.y() * m_size.x() + point.x() + 1];
            }
            if (_getTileTerrainType(TTilePoint(point.x() + 1, point.y() + 1)) != terrain) {
                ++edgeCounts[point.y() * m_size.x() + point.x()];
                ++edgeCounts[(point.y() + 1) * m_size.x() + point.x() + 1];
            }
            if (_getTileTerrainType(TTilePoint(point.x(), point.y() + 1)) != terrain) {
                ++edgeCounts[point.y() * m_size.x() + point.x()];
                ++edgeCounts[(point.y() + 1) * m_size.x() + point.x()];
            }
            if (_getTileTerrainType(TTilePoint(point.x() - 1, point.y() + 1)) != terrain) {
                ++edgeCounts[point.y() * m_size.x() + point.x()];
                ++edgeCounts[(point.y() + 1) * m_size.x() + point.x() - 1];
            }
        }

        assert(point.x() == m_size.x() - 1);
        terrain = _getTileTerrainType(point);
        if (_getTileTerrainType(TTilePoint(point.x(), point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * m_size.x() + point.x()];
            ++edgeCounts[(point.y() + 1) * m_size.x() + point.x()];
        }
        if (_getTileTerrainType(TTilePoint(point.x() - 1, point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * m_size.x() + point.x()];
            ++edgeCounts[(point.y() + 1) * m_size.x() + point.x() - 1];
        }
    }

    assert(point.y() == m_size.y() - 1);
    for (point.x(0); point.x() < m_size.x() - 1; point.x(point.x() + 1)) {
        terrain = _getTileTerrainType(point);
        if (_getTileTerrainType(TTilePoint(point.x() + 1, point.y())) != terrain) {
            ++edgeCounts[point.y() * m_size.x() + point.x()];
            ++edgeCounts[point.y() * m_size.x() + point.x() + 1];
        }
    }

    for (point.y(0); point.y() < m_size.y(); point.y(point.y() + 1)) {
        for (point.x(0); point.x() < m_size.x(); point.x(point.x() + 1)) {
            if (edgeCounts[point.y() * m_size.x() + point.x()] > 0) {
                TTransType neighbours[kNumDirs];
                _getTransitions(point, neighbours);

                TFlippedState flip;
                TGroundShape groundShape = _computeGroundShape(neighbours, &flip);
                if (groundShape == SHAPE_N_W_BLEND) {
                    if (_isOutsideDiag(point, flip))
                        groundShape = SHAPE_N_W_DIAG_BLEND;
                } else if (groundShape == SHAPE_N_W_HARD) {
                    if (_isOutsideDiag(point, flip))
                        groundShape = SHAPE_N_W_DIAG_HARD;
                } else if (groundShape == SHAPE_SE_BLEND) {
                    if (_isInsideDiag(point, flip))
                        groundShape = SHAPE_SE_DIAG_BLEND;
                } else if (groundShape == SHAPE_SE_HARD) {
                    if (_isInsideDiag(point, flip))
                        groundShape = SHAPE_SE_DIAG_HARD;
                }

                TAbstractMap::TTileInfo tile = _getTileInfo(point);

                unsigned int newFrame;
                if (groundShape) {
                    newFrame = g_rmgTerrainRules[tile.m_terrain]
                        ->pickTransitionTile(
                            groundShape, flip, &flip, tile.m_frame);
                } else {
                    newFrame = _pickFullTile(point, tile.m_terrain, tile.m_frame);
                }

                if (tile.m_frame != newFrame || tile.m_flipX != flip.m_flipX
                    || tile.m_flipY != flip.m_flipY) {
                    tile.m_frame = newFrame;
                    tile.m_flipX = flip.m_flipX;
                    tile.m_flipY = flip.m_flipY;
                    _setTileInfo(point, tile);
                }
            } else {
                TAbstractMap::TTileInfo tile = _getTileInfo(point);

                unsigned int newFrame = _pickFullTile(point, tile.m_terrain, tile.m_frame);
                if (tile.m_frame != newFrame || tile.m_flipX || tile.m_flipY) {
                    tile.m_frame = newFrame;
                    tile.m_flipX = false;
                    tile.m_flipY = false;
                    _setTileInfo(point, tile);
                }
            }
        }
    }
}

// Convert the packed terrain and flip bits back into a map tile.
VA_AT(h3maped, 0x004bc5a3, 0x4d)
inline TTerrainPlacementOp::TAbstractMap::TTileInfo TTerrainPlacementOp::_TImpl::_getTileInfo(const TTilePoint& point) const
{
    const _TTileCache& cell = _getTileCache(point);
    return TAbstractMap::TTileInfo(static_cast<TTerrainType>(cell.m_terrain), cell.m_frame,
                           cell.m_flipX != 0, cell.m_flipY != 0);
}

// Finish the pending repairs before changing the brush or destroying it.
//
// Evidence: Loki checks both sets during destruction at lines 1592 and 1602.
// Mac 0x257f68 shares this operation with reset.
MAC_ADDRESS(0x257f68, 0xd4)
void TTerrainPlacementOp::_TImpl::finish()
{
    do {
        while (!_m_invalidSet.empty()) {
            TTilePoint invalidPt = *_m_invalidSet.begin();
            assert(_isInvalid(invalidPt));
            _validateTile(invalidPt);
        }
        while (!m_otherTerrainPoints.empty()) {
            TTilePoint testPt = *m_otherTerrainPoints.begin();
            m_otherTerrainPoints.erase(testPt);
            assert(_getTileTerrainType(testPt) != _m_terrainType);
            if (_isInvalid(testPt))
                _placeTile(testPt);
        }
    } while (!_m_invalidSet.empty());
    _processTransitions();
}

// Whether a cell of the terrain here would be a one-cell gap along the
// row: neither cell beside it on the row has that terrain.
//
//     o T o        T the cell, o other terrain
VA(0x005b6320, 0x107)
MAC_ADDRESS(0x25803c, 0x160)
bool TTerrainPlacementOp::_TImpl::_wouldBeInvalidHoriz(
    const TTilePoint& point, TTerrainType terrain) const
{
    return point.x() > 0 && point.x() < m_size.x() - 1
        && _getTileTerrainType(TTilePoint(point.x() - 1, point.y())) != terrain
        && _getTileTerrainType(TTilePoint(point.x() + 1, point.y())) != terrain;
}

// The same along the column.
VA(0x005b6430, 0x106)
MAC_ADDRESS(0x25819c, 0x160)
bool TTerrainPlacementOp::_TImpl::_wouldBeInvalidVert(
    const TTilePoint& point, TTerrainType terrain) const
{
    return point.y() > 0 && point.y() < m_size.y() - 1
        && _getTileTerrainType(TTilePoint(point.x(), point.y() - 1)) != terrain
        && _getTileTerrainType(TTilePoint(point.x(), point.y() + 1)) != terrain;
}

// Cardinal neighbours use coordinates clamped to the map edge. A diagonal
// contributes only when at least one adjoining cardinal cell also matches.
VA(0x005b6540, 0x2ca)
MAC_ADDRESS(0x2582fc, 0x4f8)
void TTerrainPlacementOp::_TImpl::_computeAdjacentSimilar(
    const TTilePoint& point, bool (&matches)[kNumDirs]) const
{
    assert(point.x() < m_size.x());
    assert(point.y() < m_size.y());

    TTerrainType terrain = _getTileTerrainType(point);
    unsigned int north = point.y() > 0 ? point.y() - 1 : point.y();
    unsigned int south = point.y() < m_size.y() - 1 ? point.y() + 1 : point.y();
    unsigned int west = point.x() > 0 ? point.x() - 1 : point.x();
    unsigned int east = point.x() < m_size.x() - 1 ? point.x() + 1 : point.x();
    matches[TILE_DIR_NORTH] = _getTileTerrainType(TTilePoint(point.x(), north)) == terrain;
    matches[TILE_DIR_SOUTH] = _getTileTerrainType(TTilePoint(point.x(), south)) == terrain;
    matches[TILE_DIR_WEST] = _getTileTerrainType(TTilePoint(west, point.y())) == terrain;
    matches[TILE_DIR_EAST] = _getTileTerrainType(TTilePoint(east, point.y())) == terrain;
    matches[TILE_DIR_NORTHWEST] =
        (matches[TILE_DIR_NORTH] || matches[TILE_DIR_WEST])
        && _getTileTerrainType(TTilePoint(west, north)) == terrain;
    matches[TILE_DIR_NORTHEAST] =
        (matches[TILE_DIR_NORTH] || matches[TILE_DIR_EAST])
        && _getTileTerrainType(TTilePoint(east, north)) == terrain;
    matches[TILE_DIR_SOUTHWEST] =
        (matches[TILE_DIR_SOUTH] || matches[TILE_DIR_WEST])
        && _getTileTerrainType(TTilePoint(west, south)) == terrain;
    matches[TILE_DIR_SOUTHEAST] =
        (matches[TILE_DIR_SOUTH] || matches[TILE_DIR_EAST])
        && _getTileTerrainType(TTilePoint(east, south)) == terrain;
}

// Starting in a gap, a matching run, another gap and another match before
// returning to the start prove that the centre's neighbours are separated.
// For example, North is up; # matches the centre C's terrain, . does not.
//   . # .
//   . C .
//   . # .
VA(0x005b6810, 0x84)
MAC_ADDRESS(0x2587f4, 0xd0)
bool TTerrainPlacementOp::_TImpl::_hasMultipleAdjSimilarSpans(const TTilePoint& point) const
{
    bool matches[kNumDirs];
    _computeAdjacentSimilar(point, matches);
    unsigned int first = 0;
    unsigned int direction;
    while (matches[first]) {
        first = (first + 1) & TILE_DIRECTION_MASK;
        if (first == 0)
            return false;
    }
    direction = first;
    do {
        direction = (direction + 1) & TILE_DIRECTION_MASK;
        if (direction == first)
            return false;
    } while (!matches[direction]);
    do {
        direction = (direction + 1) & TILE_DIRECTION_MASK;
        if (direction == first)
            return false;
    } while (matches[direction]);
    do {
        if (matches[direction])
            return true;
        direction = (direction + 1) & TILE_DIRECTION_MASK;
    } while (direction != first);
    return false;
}

// All terrain types reject a one-cell gap. Water and rock also reject
// separate groups of matching neighbours.
MAC_ADDRESS(0x2588c4, 0x1a0)
bool TTerrainPlacementOp::_TImpl::_isInvalid(const TTilePoint& point) const
{
    if (_isInvalidHoriz(point) || _isInvalidVert(point))
        return true;
    if (g_rmgTerrainRules[_getTileTerrainType(point)]->m_allowsSeparatedNeighbours)
        return false;
    return _hasMultipleAdjSimilarSpans(point);
}

MAC_ADDRESS(0x258a64, 0x3c)
inline void TTerrainPlacementOp::_TImpl::_computeAdjacentDirs(
    const TTilePoint& point, bool (&available)[kNumDirs]) const
{
    ::computeAdjacentDirs(m_size.x(), m_size.y(), point.x(), point.y(), available);
}

// The edge a cell draws towards each of its eight neighbours
// (getTransType). Past the map's edge the row or column is clamped, so the
// cell itself or its neighbour along the edge stands in.
VA(0x005b68a0, 0x2ff)
MAC_ADDRESS(0x258aa0, 0x478)
void TTerrainPlacementOp::_TImpl::_getTransitions(
    const TTilePoint& point, TTransType (&neighbours)[kNumDirs]) const
{
    TTerrainType terrain = _getTileTerrainType(point);
    unsigned int north = point.y() > 0 ? point.y() - 1 : point.y();
    unsigned int south = point.y() < m_size.y() - 1 ? point.y() + 1 : point.y();
    unsigned int west = point.x() > 0 ? point.x() - 1 : point.x();
    unsigned int east = point.x() < m_size.x() - 1 ? point.x() + 1 : point.x();

    neighbours[TILE_DIR_NORTH] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(point.x(), north)));
    neighbours[TILE_DIR_SOUTH] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(point.x(), south)));
    neighbours[TILE_DIR_WEST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(west, point.y())));
    neighbours[TILE_DIR_EAST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(east, point.y())));
    neighbours[TILE_DIR_NORTHWEST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(west, north)));
    neighbours[TILE_DIR_NORTHEAST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(east, north)));
    neighbours[TILE_DIR_SOUTHWEST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(west, south)));
    neighbours[TILE_DIR_SOUTHEAST] = getTransType(
        terrain, _getTileTerrainType(TTilePoint(east, south)));
}

// An outer corner lies on a 45-degree edge when either diagonal beside it
// (NE or SW of the canonical NW corner) has the cell's own terrain.
// North is up; C is the cell, e an edge, o a probe, ? not tested.
//   ? e o
//   e C ?
//   o ? ?
VA(0x005b6ba0, 0x24c)
MAC_ADDRESS(0x258f18, 0x360)
VA_AT(h3maped, 0x004bcb91, 0x1b1)
bool TTerrainPlacementOp::_TImpl::_isOutsideDiag(
    const TTilePoint& point, const TFlippedState& flip) const
{
    assert(m_adapter != NULL);
    assert(point.x() < m_size.x());
    assert(point.y() < m_size.y());

    DATA_COMPGEN_GUARD(0x006a52a0, aakDiagOffsetGuard, aakDiagOffset)

    VA_COMPGEN(0x005b6df0, 0x1, STATIC_DTOR, aakDiagOffset)
    VA_COMPGEN_AT(h3maped, 0x004bcd42, 0x1, STATIC_DTOR, aakDiagOffset)
    DATA(0x006A5260)
    static const TPoint<int> aakDiagOffset[4][2] = {
        { TPoint<int>(-1, 1), TPoint<int>(1, -1) },
        { TPoint<int>(1, 1), TPoint<int>(-1, -1) },
        { TPoint<int>(-1, -1), TPoint<int>(1, 1) },
        { TPoint<int>(1, -1), TPoint<int>(-1, 1) }
    };
    TTerrainType terrain = _getTileTerrainType(point);
    int index = (flip.m_flipY << 1) | flip.m_flipX;
    const TPoint<int>* pair = aakDiagOffset[index];
    TTilePoint nearby(
        clamp(
            0, static_cast<int>(point.x()) + pair[0].x(), static_cast<int>(m_size.x()) - 1),
        clamp(
            0, static_cast<int>(point.y()) + pair[0].y(), static_cast<int>(m_size.y()) - 1));
    if (_getTileTerrainType(nearby) == terrain)
        return true;
    nearby.x(clamp(
        0, static_cast<int>(point.x()) + pair[1].x(), static_cast<int>(m_size.x()) - 1));
    nearby.y(clamp(
        0, static_cast<int>(point.y()) + pair[1].y(), static_cast<int>(m_size.y()) - 1));
    return _getTileTerrainType(nearby) == terrain;
}

// An inner corner lies on a 45-degree edge when the cell two steps along
// either side (E or S of the canonical SE corner) has another terrain.
// North is up; C is the cell, e its edge, . none, o a probe, ? not tested.
//   C . o
//   . e ?
//   o ? ?
VA(0x005b6e00, 0x1b3)
MAC_ADDRESS(0x259278, 0x288)
bool TTerrainPlacementOp::_TImpl::_isInsideDiag(
    const TTilePoint& point, const TFlippedState& flip) const
{
    assert(m_adapter != NULL);
    assert(point.x() < m_size.x());
    assert(point.y() < m_size.y());

    DATA_COMPGEN_GUARD(0x006a3d64, akDiagOffsetGuard, akDiagOffset)

    VA_COMPGEN(0x005b6fc0, 0x1, STATIC_DTOR, akDiagOffset)
    DATA(0x006A3D68)
    static const TPoint<int> akDiagOffset[4] = {
        TPoint<int>(2, 2), TPoint<int>(-2, 2), TPoint<int>(2, -2), TPoint<int>(-2, -2)
    };
    TTerrainType terrain = _getTileTerrainType(point);
    int index = (flip.m_flipY << 1) | flip.m_flipX;
    const TPoint<int>& offset = akDiagOffset[index];
    TTilePoint nearby(
        clamp(0, static_cast<int>(point.x()) + offset.x(), static_cast<int>(m_size.x()) - 1), point.y());
    if (_getTileTerrainType(nearby) != terrain)
        return true;
    nearby.x(point.x());
    nearby.y(clamp(0, static_cast<int>(point.y()) + offset.y(), static_cast<int>(m_size.y()) - 1));
    return _getTileTerrainType(nearby) != terrain;
}

// Avoid clusters of special tiles. Each matching special neighbour along
// an edge halves the brush strength.
VA(0x005b6fd0, 0x271)
MAC_ADDRESS(0x259500, 0x444)
VA_AT(h3maped, 0x004bce6d, 0x156)
unsigned int TTerrainPlacementOp::_TImpl::_computeEffectiveFrequency(
    const TTilePoint& point, TTerrainType terrainType) const
{
    assert(terrainType >= 0 && terrainType < kNumTerrainTypes);
    assert(point.x() < m_size.x());
    assert(point.y() < m_size.y());

    unsigned int strength = m_transitionStrength;
    TTerrainTypeTraits* rule = g_rmgTerrainRules[terrainType];
    if (point.x() > 0) {
        TTilePoint nearby(point.x() - 1, point.y());
        if (_getTileTerrainType(nearby) == terrainType
            && rule->isTileSpecial(_getTileNum(nearby)))
            strength >>= 1;
    }
    if (point.y() > 0) {
        TTilePoint nearby(point.x(), point.y() - 1);
        if (_getTileTerrainType(nearby) == terrainType
            && rule->isTileSpecial(_getTileNum(nearby)))
            strength >>= 1;
    }
    if (point.x() < m_size.x() - 1) {
        TTilePoint nearby(point.x() + 1, point.y());
        if (_getTileTerrainType(nearby) == terrainType
            && rule->isTileSpecial(_getTileNum(nearby)))
            strength >>= 1;
    }
    if (point.y() < m_size.y() - 1) {
        TTilePoint nearby(point.x(), point.y() + 1);
        if (_getTileTerrainType(nearby) == terrainType
            && rule->isTileSpecial(_getTileNum(nearby)))
            strength >>= 1;
    }
    return strength;
}

inline unsigned int TTerrainPlacementOp::_TImpl::_getTileNum(const TTilePoint& point) const
{
    return _getTileCache(point).m_frame;
}

// Painting requests a new frame. Transition updates can reuse one.
MAC_ADDRESS(0x259944, 0x54)
VA_AT(h3maped, 0x004bcfc3, 0x22)
unsigned int TTerrainPlacementOp::_TImpl::_pickFullTile(const TTilePoint& point, TTerrainType terrain) const
{
    unsigned int strength = _computeEffectiveFrequency(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength);
}

MAC_ADDRESS(0x259998, 0x60)
unsigned int TTerrainPlacementOp::_TImpl::_pickFullTile(
    const TTilePoint& point, TTerrainType terrain, unsigned int oldFrame) const
{
    unsigned int strength = _computeEffectiveFrequency(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, oldFrame);
}

VA_AT(h3maped, 0x004bcfe5, 0x10)
void TTerrainPlacementOp::repaintMap(TAbstractMap* pMap, unsigned int specialTileFrequency)
{
    assert(pMap != NULL);
    assert(specialTileFrequency <= s_kMaxSpecialTileFrequency);

    _TImpl::repaintMap(pMap, specialTileFrequency);
}

VA(0x005b76f0, 0x209)
MAC_ADDRESS(0x259be4, 0xb8)
inline TTerrainPlacementOp::_TImpl::~_TImpl()
{
    finish();
}

VA(0x005b7250, 0x9a)
MAC_ADDRESS(0x2599f8, 0xac)
OD_ADDRESS(0x6c0cb0, 0xc2)
TTerrainPlacementOp::TTerrainPlacementOp(
    TTerrainPlacementOp::TAbstractMap* pMap, TTerrainType terrainType, unsigned int specialTileFrequency)
    : m_painter(new _TImpl(pMap, terrainType, specialTileFrequency))
{
    SIZE(_TImpl, 0x44);
    if (!m_painter.get())
        throw TAllocationFailure();
}

VA(0x005b72f0, 0x225)
MAC_ADDRESS(0x259aa4, 0xc8)
TTerrainPlacementOp::~TTerrainPlacementOp()
{
}

VA(0x005b7520, 0x16a)
MAC_ADDRESS(0x259c9c, 0x24)
OD_ADDRESS(0x6c0de0, 0x2c)
void TTerrainPlacementOp::reset(TTerrainType terrain, unsigned int strength)
{
    m_painter->reset(terrain, strength);
}

VA(0x005b7690, 0x1f)
MAC_ADDRESS(0x259cc0, 0x24)
void TTerrainPlacementOp::operator()(
    unsigned int left, unsigned int top,
    unsigned int rectangleWidth, unsigned int rectangleHeight)
{
    (*m_painter)(left, top, rectangleWidth, rectangleHeight);
}

VA_COMPGEN(0x005b76d0, 0x20, IMPLICIT_DTOR, rmgTerrainPainter_auto_ptr)

// Both work sets share the point tree and its nil node at 0x6a52c4.
VA_COMPGEN(0x005b7cd0, 0x156, TREE_INSERT, TPoint_unsigned_int)

VA_COMPGEN(0x005b8670, 0xa8, TREE_INIT, TPoint_unsigned_int)

VA_COMPGEN(0x005b8720, 0x2fe, TREE_NODE_INSERT, TPoint_unsigned_int)

VA_COMPGEN(0x005b8aa0, 0xb3, TREE_CONST_ITERATOR_DEC, TPoint_unsigned_int)

VA_COMPGEN(0x005b7f60, 0x59, TREE_ERASE_KEY, TPoint_unsigned_int)

VA_COMPGEN(0x005b7e30, 0x121, TREE_ERASE_RANGE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8090, 0x50f, TREE_ERASE_ITERATOR, TPoint_unsigned_int)

VA_COMPGEN(0x005b85f0, 0x7e, TREE_ERASE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8bc0, 0xa3, TREE_CONST_ITERATOR_INC, TPoint_unsigned_int)

VA_COMPGEN(0x005b7fc0, 0x57, TREE_FIND, TPoint_unsigned_int)

VA_COMPGEN(0x005b8020, 0x35, VECTOR_ERASE, _TTileCache)

// The edge counts use a byte vector independent of the tile cache.
VA_COMPGEN(0x005b8060, 0x24, VECTOR_UFILL, unsigned_char)

VA_COMPGEN(0x005b85a0, 0x17, TREE_LOWER_BOUND, TPoint_unsigned_int)

VA_COMPGEN(0x005b85c0, 0x2c, TREE_EQUAL_RANGE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8a20, 0x17, TREE_UPPER_BOUND, TPoint_unsigned_int)

VA_COMPGEN(0x005b8a40, 0x59, TREE_LBOUND, TPoint_unsigned_int)

VA_COMPGEN(0x005b8b60, 0x59, TREE_UBOUND, TPoint_unsigned_int)

// Both work-set members unwind through this retained editor wrapper.
VA_COMPGEN(0x005b4860, 0x6e, IMPLICIT_DTOR, set)
VA_COMPGEN_AT(h3maped, 0x004bb67c, 0x5, IMPLICIT_DTOR, set)

VA_COMPGEN(0x005b8c70, 0x2b, STD_DISTANCE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8cd0, 0x28, STD_DISTANCE_TAGGED, TPoint_unsigned_int)
