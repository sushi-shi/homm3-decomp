// Terrain painting shared by the map editor and the random-map generator.

// The Dreamcast build contains no random-map generator compiland. Function
// ownership and layout follow the Windows game and editor. The older Linux
// editor and the unoptimized SoD build retain the terrain trait interfaces.
#include "va.h"

// The painter uses the map adapter directly. The generator alone chooses
// a brush strength through rmg_terrain.h. In SoD the unsigned limit falls
// between finish and _wouldBeInvalidHoriz, and terrain.h's masks appear
// among the point set methods. See docs/reference/header-boundaries.md.
#include <vector>
#include <limits>
#include "terrainplacement.h"
#include "terrain.h"
#pragma hdrstop

#include <set>
#include <stdlib.h>
#include <assert.h>

#include "exceptions.h"
#include "homm3_bool.h"
#include "homm3_int.h"
#include "terrain_type.h"
#include "TilePoint.h"

// Loki places TGroundShape, TTransType, TFlippedState and the two
// transition queries in the anonymous namespace of TerrainPlacement.cpp.
namespace {

// Cell transition shapes, unreflected (flipX/flipY give the rest). Names list
// the other-terrain neighbours, each run followed by its edge kind: N_W = both
// sides (outer corner), SE = that diagonal only, DIAG = corner on a 45-degree
// edge. Id 1 is unused. Diagrams: docs/reference/rmg-terrain-shapes.md
// The basic blend shapes as their main rules find them (hard = blend + 6).
// North is up; C is the cell, e an edge of its kind, . none, ? not fixed.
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

// No edge for equal terrain, a sand centre, or a dirt centre that blends with
// its neighbour; other blending pairs blend, remaining changes are hard edges.
enum TTransType {
    RMG_NEIGHBOUR_NO_EDGE = 0,
    RMG_NEIGHBOUR_BLEND_EDGE = 1,
    RMG_NEIGHBOUR_HARD_EDGE = 2
};

struct TRmgTerrainTransitionEntry {
    TGroundShape m_groundShape;
    b8 m_flipX;
    b8 m_flipY;

    bool matches(TGroundShape groundShape, b8 flipX, b8 flipY) const;
};

struct TFlippedState {
    bool m_flipX;
    bool m_flipY;

    TFlippedState() {}
    TFlippedState(bool x, bool y) : m_flipX(x), m_flipY(y) {}
    // Loki's operator!; Mac and Windows retain the indexed
    // object's address across both inverted member reads in the selector.
    TFlippedState operator!() const { return TFlippedState(!m_flipX, !m_flipY); }
};

} // namespace

// The diagonal-neighbour probes clamp through a reference selector of their
// own. Mac 0x258f18 keeps its operand order: value against minimum, then
// value against maximum (cmpw value,maximum; ble), whereas the shared
// includes.h t_limit (Mac 0x14cecc) tests maximum against value. Retail x86
// shows the same split: cmp value,maximum; jg here, cmp maximum,value; jl
// in t_limit's expansions. The body is one nested conditional expression,
// as the /Od SoD 3.1 game's copy has it (0x6c4a50: each arm's reference in
// its own temporary).
template <class T>
inline const T& clamp(const T& minimum, const T& value,
                             const T& maximum)
{
    return value < minimum ? minimum : value > maximum ? maximum : value;
}

// RepairTerrainPoint ranks up to four disjoint runs in an eight-cell ring.
struct TRmgTerrainGap {
    u32 m_weight;
    u32 m_start;
    u32 m_length;
};

// Reconstructed from the guard and table order of the three shape tests
// in six Windows editors and the game (docs/vc6/anonymous-namespace-names.md).
// Allocation at 0x5b7250 proves the 0x44-byte object.
// The constructor at 0x5b45f0 proves the field order and the two Dinkumware
// point sets followed by the packed-cell vector.
// The two constructors in SoD 3.1 call the same TUncopyable base as
// the line filter (0x6bcb44 and 0x6c0cd4 both call 0x59d8e0).
class TTerrainPlacementOp::_TImpl : private TUncopyable {
public:
    // The SoD constructor (0x6bcc60) and the vector specialization
    // both put _TTileCache inside the painter implementation.
    // The cache word is decoded identically throughout the 0x5b3dd0..0x5b76f0
    // retail cluster. Its constructor clears only the validity bit; the upper
    // two bits survive every fill from the map adapter.
    struct _TTileCache {
        u16 m_initialized : 1;
        u16 m_terrain : 4;
        u16 m_frame : 7;
        u16 m_flipX : 1;
        u16 m_flipY : 1;
        u16 m_unknown14 : 2;

        _TTileCache() : m_initialized(0) {}
    };
    SIZE(_TTileCache, 0x02);

private:
    TTerrainPlacementOp::TAbstractMap* m_adapter; // +0x00
    TTerrainType _m_terrainType; // +0x04
    u32 m_transitionStrength; // +0x08
    TTilePoint m_size; // +0x0c
    // Cells of the painted terrain that may need gap repair.
    std::set<TTilePoint> _m_invalidSet; // +0x14
    // Adjacent cells of another terrain, checked after repair.
    std::set<TTilePoint> m_otherTerrainPoints; // +0x24
    // Reading a tile fills the cache without changing the map.
    mutable std::vector<_TTileCache> m_packedCells; // +0x34

    // Loki splits these operations between TTerrainPlacementOp and
    // anonymous-namespace helpers (h3maped 0x8180490..0x8182ec1).
    // _placeTile, _validTilePlaced (asserts the paint terrain, queues the
    // other-terrain neighbours), _validateTile, _processTransitions (edge
    // counts, getTransitions, _computeGroundShape, then _isOutsideDiag or
    // _isInsideDiag for the 45-degree shapes) and both _pickFullTile forms.
    // Complete passes points and owns the work sets in _TImpl. Loki took
    // (x, y) and names _m_invalidSet in its _placeTile assertion at line 1743.

public:
    _TImpl(
        TTerrainPlacementOp::TAbstractMap* newAdapter,
        TTerrainType terrain,
        u32 strength);
    ~_TImpl();

    void finish();
    void reset(TTerrainType terrain, u32 strength);
    void operator()(
        u32 left, u32 top,
        u32 rectangleWidth, u32 rectangleHeight);

private:
    void _loadTileCache(const TTilePoint& point, u32 index) const;
    const _TTileCache& _getTileCache(const TTilePoint& point) const;
    TTerrainType _getTileTerrainType(const TTilePoint& point) const;
    u32 _getTileNum(const TTilePoint& point) const;
    void _processTransitions();
    TAbstractMap::TTileInfo _getTileInfo(const TTilePoint& point) const;
    u32 _pickFullTile(const TTilePoint& point, TTerrainType terrain) const;
    u32 _pickFullTile(const TTilePoint& point, TTerrainType terrain, u32 oldFrame) const;
    void _setTileInfo(const TTilePoint& point, const TAbstractMap::TTileInfo& tile);

    void _placeTile(const TTilePoint& point);
    void _validTilePlaced(const TTilePoint& point);
    void _validateTile(const TTilePoint& point);
    // A gap cell C has other terrain x on both sides along one axis. North is up:
    //   horizontal  vertical
    //                   x
    //     x C x         C
    //                   x
    // Loki's TerrainPlacement.cpp has the same gap checks as free
    // functions on a layer and coordinates. Its names include
    // wouldBeInvalidHoriz, wouldBeInvalidVert and isInvalid. The SoD
    // jump order supports the leading underscore on the corresponding
    // _TImpl members. The point and optional terrain arguments distinguish
    // checks of the current terrain from checks of a proposed change.
    //
    // Evidence: each body takes `this` in ECX and reads m_adapter, m_size
    // and the cell cache (game _wouldBeInvalidHoriz 0x5b6320: ESI = ECX,
    // [esi+0xc], [esi+0x38], two stack arguments, `ret 8`, no EDX
    // argument). The map editor, __cdecl by default, saves ECX on entry
    // to _isOutsideDiag (0x4bcb91). The selector reads no member, but its
    // statics' decorated names fix their .bss slots: the map editor puts
    // the guard and akFlipped (keys 140, 234) between the diagonal
    // probes' statics (129 .. 542), ahead of the traits (567). As a free
    // function akFlipped's key falls after the traits: 798 in the
    // anonymous namespace, 633 when file-static.
    bool _wouldBeInvalidHoriz(const TTilePoint& point, TTerrainType terrain) const;
    bool _wouldBeInvalidVert(const TTilePoint& point, TTerrainType terrain) const;
    bool _isInvalidHoriz(const TTilePoint& point) const;
    bool _isInvalidVert(const TTilePoint& point) const;
    bool _isInvalid(const TTilePoint& point) const;
    bool _hasMultipleAdjSimilarSpans(const TTilePoint& point) const;
    void _computeAdjacentDirs(const TTilePoint& point, bool (&available)[TILE_DIR_COUNT]) const;
    void _computeAdjacentSimilar(
        const TTilePoint& point, bool (&matches)[TILE_DIR_COUNT]) const;

    // Evidence: the leading underscore and const fit the SoD 3.1 jump.
    void _getTransitions(const TTilePoint& point, TTransType (&neighbours)[TILE_DIR_COUNT]) const;
    static TGroundShape _computeGroundShape(
        const TTransType (&neighbours)[TILE_DIR_COUNT], TFlippedState* flip);
    bool _isOutsideDiag(
        const TTilePoint& point, const TFlippedState& flip) const;
    bool _isInsideDiag(
        const TTilePoint& point, const TFlippedState& flip) const;
    u32 _computeEffectiveFrequency(const TTilePoint& point, TTerrainType terrainType) const;

public:
    static void repaintMap(TTerrainPlacementOp::TAbstractMap* map, u32 specialTileFrequency);

private:
    static u32 _computeEffectiveFrequency(u32 specialTileFrequency,
        const TTerrainPlacementOp::TAbstractMap& mapLayer, const TTilePoint& point, TTerrainType terrainType);
};

SIZE(TTerrainPlacementOp::TAbstractMap::TTileInfo, 0x0c);
SIZE(TFlippedState, 0x02);
// Frames in the fixed (rock) transition table.
enum ERmgFixedTransitionTableLimits {
    RMG_FIXED_TRANSITION_FRAME_COUNT = 48
};

// The terrain-type traits of the map editor's TerrainPlacement.cpp. The map
// editor's RTTI names the three classes TTerrainTypeTraits,
// TNormalTerrainTypeTraits and TRockTraits in that file's anonymous namespace
// (.?AVTRockTraits@?%C:\Dev\Heroes 3 Exp 2\Editor\TerrainPlacement.cpp
// 1837512156@@, vtables 0x543764/0x543780/0x54379c), so they are private to
// this unit; the game image keeps no RTTI for them. Loki h3maped exports
// their constructors and the five virtuals below under these spellings
// (isTileSpecial, getTileGroundShape, pickFullTile, pickTransitionTile,
// hasSpecialTiles). Base vtable 0x642c80 fixes the six slots.
// Loki's pickers default requestedTileNum to numeric_limits<unsigned int>::max().
// SoD 3.1 calls that same limit function (0x6bf5f0) at both fresh-tile
// calls and all four tests of the previous frame.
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
    // Retail's base vtable at 0x642c80 has six _purecall slots. The pure
    // destructor has an out-of-line definition (SoD 0x6ba600).
    virtual ~TTerrainTypeTraits() = 0;
    virtual bool hasSpecialTiles() const = 0;
    virtual bool isTileSpecial(u32 tileNum) const = 0;
    virtual TGroundShape getTileGroundShape(u32 tileNum) const = 0;
    virtual u32 pickFullTile(
        u32 specialFrequency, u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const = 0;
    virtual u32 pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const = 0;
};

// Constructor 0x5b3780 retains the entry-array pointer at +0x10 and builds
// 58 first/count ranges at +0x14. This data-backed traits class supplies
// vtable 0x642c98.
class TNormalTerrainTypeTraits : public TTerrainTypeTraits {
public:
    // Loki 0x817cea8 takes this nested description and checks _m_akTileProps.
    // Its shape reader at 0x8183574 checks tileNum against _m_numTiles.
    struct TTileProps {
        TGroundShape m_groundShape;
        bool m_special;
    };

    TNormalTerrainTypeTraits(bool blendsWithOtherTerrain,
        bool allowsSeparatedNeighbours, u32 specialFrameChance,
        u32 entryCount, const TTileProps* entries);
    // SoD 0x6ba8f0 stores the derived vptr before calling the base,
    // a store the implicit destructor omits. Complete inlines the base
    // and folds the two derived destructors at 0x5b3850.
    virtual ~TNormalTerrainTypeTraits() {}

    // SoD 3.1 emits this test at 0x6ba830 ahead of the destructor
    // (0x6ba8f0). Mac retains it in the inline tail at 0x259dac.
    // The constructor builds the special base-frame range at +0x1c/+0x20.
    VA(0x005b3840, 0x0c)
    MAC_ADDRESS(0x259dac, 0x14)  // Complete-only pattern terrain rule
    virtual bool hasSpecialTiles() const
    {
        return 0 < m_ranges[eGS_full][1].m_numTiles;
    }

    virtual bool isTileSpecial(u32 tileNum) const;
    virtual TGroundShape getTileGroundShape(u32 tileNum) const;
    virtual u32 pickFullTile(
        u32 specialFrequency, u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const;
    virtual u32 pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const;

private:
    // Loki TNormalTerrainTypeTraits::_TGroundShapeProps: the first frame and
    // frame count of one shape's plain or special run of _m_akTileProps.
    struct _TGroundShapeProps {
        u32 m_firstFrame;
        u32 m_numTiles;

        // The constructor clears each range before the body's scan.
        _TGroundShapeProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    u32 _m_specialPercent;                 // +0x08: percentage at full strength
    u32 _m_numTiles;                         // +0x0c
    const TTileProps* _m_akTileProps; // +0x10
    _TGroundShapeProps m_ranges[kNumGroundShapes][2]; // +0x14, [shape][special]

    // Loki TNormalTerrainTypeTraits::_getGroundShape(unsigned int) const
    // (0x08183574), called by pickFullTile and pickTransitionTile.
    TGroundShape _getGroundShape(u32 tileNum) const { return _m_akTileProps[tileNum].m_groundShape; }
};

// Vtable 0x642cb0 is the stateless, table-backed rock traits, whose remaining
// slots read the fixed transition table at 0x6424a8. Loki h3maped names the
// table and its range index as this class's statics _s_akTileProps (384
// bytes of .rodata) and _s_kGroundShapeMap (a _TGroundShapeMap in .bss), and
// nests _TTileSubsetProps and _TGroundShapeMap::getSubsetProps here.
class TRockTraits : public TTerrainTypeTraits {
public:
    // The first frame and frame count of one shape/flip subset of
    // _s_akTileProps.
    struct _TTileSubsetProps {
        u32 m_firstFrame;
        u32 m_numTiles;

        _TTileSubsetProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    // The constructor at 0x5b3940 builds 116 first/count pairs from the
    // fixed table; both pickers read them through getSubsetProps (Loki
    // 0x0836cd70), the constructor indexes the array itself.
    class _TGroundShapeMap {
    public:
        _TTileSubsetProps m_ranges[kNumGroundShapes][2][2];  // [shape][flipX][flipY]

        _TGroundShapeMap();
        const _TTileSubsetProps& getSubsetProps(TGroundShape groundShape, TFlippedState flip) const
        {
            return m_ranges[groundShape][flip.m_flipX][flip.m_flipY];
        }
    };

    TRockTraits();
    // Declared, as TNormalTerrainTypeTraits's: SoD 3.1 0x6badd0 stores the
    // vtable first.
    virtual ~TRockTraits() {}
    // In-class: retail's body (0x5b3a40) stays apart from the out-of-line
    // `return 0` group at 0x484d50, and LINK folds inline bodies only with
    // inline ones.
    VA(0x005b3a40, 0x03)
    MAC_ADDRESS(0x254f6c, 0x8)
    virtual bool hasSpecialTiles() const { return false; }
    virtual bool isTileSpecial(u32 tileNum) const;
    virtual TGroundShape getTileGroundShape(u32 tileNum) const;
    virtual u32 pickFullTile(
        u32 specialFrequency, u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const;
    virtual u32 pickTransitionTile(
        TGroundShape groundShape,
        TFlippedState requestedFlip,
        TFlippedState* pActualFlippedState,
        u32 requestedTileNum = (std::numeric_limits<u32>::max)()) const;

    // Public: VC6 gives the nested _TGroundShapeMap no access to private
    // members, and its constructor reads the table.
    static const TRmgTerrainTransitionEntry _s_akTileProps[RMG_FIXED_TRANSITION_FRAME_COUNT];

private:
    // Private, and its type a class: in the map editor's .bss the decorated
    // name `0V_TGroundShapeMap` falls between kDirtTraits and kRoughTraits,
    // where retail keeps the object; the public or struct spellings do not.
    static const _TGroundShapeMap _s_kGroundShapeMap;
};

} // namespace

// Retail 0x642bd8 is a pointer table in the read-only .rdata section.
extern TTerrainTypeTraits* const g_rmgTerrainRules[];

SIZE(TTerrainTypeTraits, 0x08);

// SoD 0x6ba600 and Mac 0x254b98 put this before the normal terrain
// constructor. Its vptr store emits the base vtable first. Complete
// retains the same store in both derived destructors (0x5b3850).
VA(0x005b3850, 0x07)
MAC_ADDRESS(0x254b98, 0x48)  // terrain-rule deleting destructors; Complete-only
TTerrainTypeTraits::~TTerrainTypeTraits()
{
}

VA(0x005b3780, 0xb3)
MAC_ADDRESS(0x254be0, 0xf4)
TNormalTerrainTypeTraits::TNormalTerrainTypeTraits(
    bool blendsWithOtherTerrain, bool allowsSeparatedNeighbours,
    u32 specialFrameChance, u32 entryCount, const TTileProps* entries)
    : TTerrainTypeTraits(blendsWithOtherTerrain, allowsSeparatedNeighbours),
      _m_specialPercent(specialFrameChance), _m_numTiles(entryCount), _m_akTileProps(entries)
{
    u32 index = 0;
    TGroundShape groundShape = _m_akTileProps[0].m_groundShape;
    bool special = _m_akTileProps[0].m_special;
    for (;;) {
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

// Vtable 0x642c98 slot 2 reads the byte at +4 in an eight-byte source entry.
// Constructor 0x5b3780 retains the entry pointer at +0x10 (0x5b37a2).
VA(0x005b3860, 0x11)
MAC_ADDRESS(0x254ce4, 0x14)  // Complete-only pattern terrain rule
bool TNormalTerrainTypeTraits::isTileSpecial(u32 tileNum) const
{
    return _m_akTileProps[tileNum].m_special;
}

// Each source entry is two dwords. Vtable 0x642c98 slot 3 returns
// the first dword of the requested entry through the pointer at +0x10.
VA(0x005b3880, 0x10)
MAC_ADDRESS(0x254cf8, 0x10)  // Complete-only pattern terrain rule
TGroundShape TNormalTerrainTypeTraits::getTileGroundShape(u32 tileNum) const
{
    return _m_akTileProps[tileNum].m_groundShape;
}

// The base-frame selector keeps an old frame that is already a full tile.
// Otherwise it picks the special range with the rule's strength-scaled
// percentage, falling back to the plain range, then chooses uniformly within
// that range.
VA(0x005b3890, 0x58)
MAC_ADDRESS(0x254d08, 0xc8)
u32 TNormalTerrainTypeTraits::pickFullTile(u32 specialFrequency, u32 requestedTileNum) const
{
    u32 tileNum;
    if (requestedTileNum == (std::numeric_limits<u32>::max)()
        || _getGroundShape(requestedTileNum) != eGS_full) {
        const _TGroundShapeProps* pShapeProps;
        if (m_ranges[eGS_full][1].m_numTiles > 0) {
            u32 chance = _m_specialPercent * specialFrequency
                       / TTerrainPlacementOp::s_kMaxSpecialTileFrequency;
            if (static_cast<u32>(rand() % 100) < chance)
                pShapeProps = &m_ranges[eGS_full][1];
            else
                pShapeProps = &m_ranges[eGS_full][0];
        } else {
            pShapeProps = &m_ranges[eGS_full][0];
        }
        tileNum = pShapeProps->m_firstFrame + rand() % pShapeProps->m_numTiles;
    } else
        tileNum = requestedTileNum;
    return tileNum;
}

// Transition ranges are stored as two first/count pairs per transition
// (plain and special). This selector uses the plain pair and preserves an old
// frame whose entry already names the requested transition; the requested
// flip is copied out.
VA(0x005b38f0, 0x41)
MAC_ADDRESS(0x254dd0, 0x88)
u32 TNormalTerrainTypeTraits::pickTransitionTile(
    TGroundShape groundShape,
    TFlippedState requestedFlip,
    TFlippedState* pActualFlippedState,
    u32 requestedTileNum) const
{
    u32 frame;
    if (requestedTileNum == (std::numeric_limits<u32>::max)()
        || _getGroundShape(requestedTileNum) != groundShape) {
        const _TGroundShapeProps& shapeProps = m_ranges[groundShape][0];
        frame = shapeProps.m_firstFrame + rand() % shapeProps.m_numTiles;
    } else
        frame = requestedTileNum;
    *pActualFlippedState = requestedFlip;
    return frame;
}

VA(0x005b3940, 0xc5)
MAC_ADDRESS(0x254e58, 0xe4)
TRockTraits::_TGroundShapeMap::_TGroundShapeMap()
{
    u32 index = 0;
    TGroundShape groundShape = _s_akTileProps[0].m_groundShape;
    b8 flipX = _s_akTileProps[0].m_flipX;
    b8 flipY = _s_akTileProps[0].m_flipY;
    for (;;) {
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

// Defined after its constructor: retail runs the initializer at 0x5b3a10,
// right behind the constructor at 0x5b3940.
DATA(0x006a4158)
const TRockTraits::_TGroundShapeMap TRockTraits::_s_kGroundShapeMap;

VA(0x005b3a20, 0x11)
MAC_ADDRESS(0x254f4c, 0x20)  // Complete-only table terrain rule
TRockTraits::TRockTraits()
{
}

// The two concrete vtables share the deleting wrapper. Its call at
// 0x5b3a56 goes to the folded destructor, then bit 0 selects deletion.
VA_COMPGEN(0x005b3a50, 0x21, SCALAR_DELETING_DTOR, TRockTraits)

// Vtable 0x642cb0 slot 2 shares the false/ret-4 body at 0x5543f0.
MAC_ADDRESS(0x259d44, 0x8)
bool TRockTraits::isTileSpecial(u32) const { return false; }

VA(0x005b3a80, 0x11)
MAC_ADDRESS(0x254f74, 0x10)
TGroundShape TRockTraits::getTileGroundShape(u32 tileNum) const
{
    return _s_akTileProps[tileNum].m_groundShape;
}

VA(0x005b3aa0, 0x31)
MAC_ADDRESS(0x254f84, 0x94)  // vtable 0x642cb0 slot 4; Complete-only table rule
u32 TRockTraits::pickFullTile(u32, u32 requestedTileNum) const
{
    u32 tileNum;
    if (requestedTileNum == (std::numeric_limits<u32>::max)()
        || _s_akTileProps[requestedTileNum].m_groundShape != eGS_full) {
        const _TTileSubsetProps& subsetProps =
            _s_kGroundShapeMap.getSubsetProps(eGS_full, TFlippedState(false, false));
        tileNum = subsetProps.m_firstFrame + rand() % subsetProps.m_numTiles;
    } else
        tileNum = requestedTileNum;
    return tileNum;
}

VA(0x005b3ae0, 0x74)
MAC_ADDRESS(0x255018, 0xd8)
u32 TRockTraits::pickTransitionTile(
    TGroundShape groundShape, TFlippedState requestedFlip,
    TFlippedState* pActualFlippedState, u32 requestedTileNum) const
{
    u32 tileNum;
    if (requestedTileNum == (std::numeric_limits<u32>::max)()
        || _s_akTileProps[requestedTileNum].m_groundShape != groundShape
        || _s_akTileProps[requestedTileNum].m_flipX != requestedFlip.m_flipX
        || _s_akTileProps[requestedTileNum].m_flipY != requestedFlip.m_flipY) {
        const _TTileSubsetProps& subsetProps =
            _s_kGroundShapeMap.getSubsetProps(groundShape, requestedFlip);
        tileNum = subsetProps.m_firstFrame + rand() % subsetProps.m_numTiles;
    } else
        tileNum = requestedTileNum;
    *pActualFlippedState = TFlippedState(false, false);
    return tileNum;
}

// The frame tables and rules are defined here: retail runs the ten rule
// initializers at 0x5b3b60..0x5b3dc9, between TRockTraits::pickTransitionTile
// (0x5b3ae0) and _loadTileCache (0x5b3dd0), and lays the tables out in
// .rdata (0x6424a8..0x642bff) ahead of g_rmgReflectedNeighbours (0x642c00).
// The data is read from the pinned retail image: the initializer calls prove
// entry counts, arguments and object order, and the table at 0x642bd8 proves
// terrain-index order. Names are role-derived.
//
// Rock's fixed frames, as {shape, flipX, flipY}. The flips are drawn into the
// art, so each reflection has its own frames and no sprite flip. A flip
// mirrors the canonical shape; North is up and e is an edge, here for N_W:
//   none   flipX  flipY  both
//   . e .  . e .  . . .  . . .
//   e C .  . C e  e C .  . C e
//   . . .  . . .  . e .  . e .
// Frames: 0-7 base, then two per shape and flip, all hard: N_W 8-15 (none,
// flipX, flipY, both), W 16-19 (none, flipX), N 20-23 (none, flipY),
// SE 24-31, N_W_DIAG 32-39 and SE_DIAG 40-47.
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

// The ten traits objects live in the anonymous namespace with their classes:
// retail's .bss holds them in one run at the namespace's place in both
// images, ordered as k<Terrain>Traits orders them in the namespace's table
// (docs/vc6/data-layout.md). No symbol names them.
namespace {

// The nine exit callbacks tail-call the normal terrain destructor,
// which reduces to the base vptr store at 0x5b3850.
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

// Same owner/atexit and folded base-destructor proof as the pattern rules.
VA_COMPGEN(0x005b3da0, 0x16, STATIC_CTOR, kRockTraits)

VA_COMPGEN(0x005b3dc0, 0x0a, STATIC_DTOR, kRockTraits)

} // namespace

DATA(0x00642bd8)
TTerrainTypeTraits* const g_rmgTerrainRules[kNumTerrainTypes] = {
    &kDirtTraits, &kSandTraits, &kGrassTraits, &kSnowTraits,
    &kSwampTraits, &kRoughTraits, &kSubterraneanTraits,
    &kLavaTraits, &kWaterTraits, &kRockTraits
};

// Four reflections of the eight neighbour slots. Read from the pinned
// retail image; both flip bytes index this table independently.
// Neighbour direction order for each (flipX, flipY) reflection. A canonical
// pattern's direction d reads neighbour order[d]. North is up; each grid puts
// order[d] at d.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
DATA(0x00642c00)
const ETileDirection g_rmgReflectedNeighbours[2][2][TILE_DIR_COUNT] = {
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

// PaintPoint and both transition updates repeat this adapter/cache write.
// Mac 0x2550f0 and _loadTileCache both write validity before the four
// values, including the terrain and frame slices.
// This ordinary helper is inferred from retail expansions, with no DC name.
// The cell's fields are assigned directly, as the /Od SoD 3.1 game's
// _loadTileCache does (0x6bb7c0): it has no packed-cell setters.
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

// Mac 0x255224..0x255268 writes validity, terrain, frame and both flips
// in the same order as _setTileInfo. VC6 combines them into one word store.
VA(0x005b3dd0, 0x6f)
MAC_ADDRESS(0x2551b4, 0xd0)
void TTerrainPlacementOp::_TImpl::_loadTileCache(
    const TTilePoint& point, u32 index) const
{
    TAbstractMap::TTileInfo tile = m_adapter->getTileInfo(point);
    _TTileCache& packed = m_packedCells[index];
    packed.m_initialized = 1;
    packed.m_terrain = tile.m_terrain;
    packed.m_frame = tile.m_frame;
    packed.m_flipX = tile.m_flipX;
    packed.m_flipY = tile.m_flipY;
}

// The map editor's repaint: every full tile of a terrain with special
// frames gets a newly chosen base frame (Loki's
// TTerrainPlacementOp::_repaintMapLayer). Only h3maped calls it.
VA_AT(h3maped, 0x004bae0d, 0xe4)
void TTerrainPlacementOp::_TImpl::repaintMap(TTerrainPlacementOp::TAbstractMap* map, u32 specialTileFrequency)
{
    TTilePoint size = map->getDimensions();
    for (u32 y = 0; y < size.y(); ++y)
        for (u32 x = 0; x < size.x(); ++x) {
            TTerrainType terrain = map->getTileTerrainType(TTilePoint(x, y));
            TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
            if (rule->hasSpecialTiles() && rule->getTileGroundShape(map->getTileNum(TTilePoint(x, y))) == eGS_full) {
                u32 frequency = _computeEffectiveFrequency(
                    specialTileFrequency, *map, TTilePoint(x, y), terrain);
                u32 frame = rule->pickFullTile(frequency);
                map->setTileNum(TTilePoint(x, y), frame);
            }
        }
}

// Halves the special tile frequency for each neighbour of the same terrain
// that already shows a special frame (Loki's
// TTerrainPlacementOp::_computeEffectiveFrequency).
VA_AT(h3maped, 0x004baef1, 0x148)
u32 TTerrainPlacementOp::_TImpl::_computeEffectiveFrequency(u32 specialTileFrequency,
    const TTerrainPlacementOp::TAbstractMap& mapLayer, const TTilePoint& point, TTerrainType terrainType)
{
    TTilePoint size = mapLayer.getDimensions();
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
// Loki's file-local getTransType takes two TTerrainType values (h3maped
// 0x817e078). It gives the same three-way answer from the same terrain traits,
// with the same shape as SoD 3.1 0x6bbda0: both rules read in the test.
// Loki asserts both terrains in range first (TerrainPlacement.cpp:900-901).
// The release build compiles the asserts out, but each still costs the
// inliner two tuples: with them the body costs 84, so _getTransitions
// (0x5b68a0) calls the eighth query as the game does (87.59% without).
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

// Loki's file-local computeGroundShape (h3maped 0x817e500) tries the same
// shapes in each flipped state. Both native Loki signatures take a
// reference to all eight transitions. Complete returns the ground shape
// directly and still writes the chosen flip through the pointer.
// SoD 3.1 constructs the four reflections and the default flip directly
// (0x6bbe40 and 0x6bc801 call 0x6baee0). The private static method and
// const table reproduce both images without a flip factory.
VA_AT(h3maped, 0x004bb075, 0x558)
VA(0x005b3e80, 0x75f)
MAC_ADDRESS(0x2552e8, 0x980)  // _processTransitions calls it at 0x5b5f5b (fastcall)
TGroundShape TTerrainPlacementOp::_TImpl::_computeGroundShape(
    const TTransType (&neighbours)[TILE_DIR_COUNT], TFlippedState* flip)
{
    // Retail construction guard byte 0x6a52a1 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a52a1, akFlippedGuard, akFlipped)

    // atexit(0x5b45e0): the table's empty cleanup, right after this function.
    VA_COMPGEN(0x005b45e0, 0x1, STATIC_DTOR, akFlipped)
    DATA(0x006A52B8)
    static const TFlippedState akFlipped[4] = {
        TFlippedState(false, false), TFlippedState(false, true),
        TFlippedState(true, false), TFlippedState(true, true)
    };
    u32 i;
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = akFlipped[i];
            if (neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_E_BLEND_SW_HARD;
            if (neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_S_BLEND_NE_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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
    for (i = 0; i < 4; ++i) {
        const ETileDirection* const order = g_rmgReflectedNeighbours[akFlipped[i].m_flipX][akFlipped[i].m_flipY];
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

// SoD 3.1 0x6bcbb2 and Mac 0x255c68 both query the map directly.
// The returned size is assigned after the two sets have been constructed.
// SoD calls TPoint::y at 0x6bcbe2 and TPoint::x at 0x6bcbef on that size.
VA(0x005b45f0, 0x26d)
MAC_ADDRESS(0x255c68, 0xbc)
TTerrainPlacementOp::_TImpl::_TImpl(
    TTerrainPlacementOp::TAbstractMap* newAdapter, TTerrainType terrain, u32 strength)
    : m_adapter(newAdapter), _m_terrainType(terrain), m_transitionStrength(strength)
{
    m_size = m_adapter->getDimensions();
    m_packedCells.resize(m_size.y() * m_size.x(), _TTileCache());
}

// SoD first emits these inline bodies behind operator()
// (0x6bce40 and 0x6bce80). Complete expands _getTileTerrainType. Reading the
// packed field through another getter makes operator() call
// _loadTileCache where the game expands it.
inline TTerrainType TTerrainPlacementOp::_TImpl::_getTileTerrainType(const TTilePoint& point) const
{
    return static_cast<TTerrainType>(_getTileCache(point).m_terrain);
}

// The cache index reads the point and the size through TPoint's x()/y(),
// Loki's accessor spelling (its TPoint keeps _m_x/_m_y private). Direct
// fields give the same body but a lighter lookup, which the game's
// _computeAdjacentSimilar then expands at its east query where retail
// keeps the call; the map editor is insensitive to it. This painter is
// not uniformly accessor-based: the same conversion lowers _placeTile's
// neighbour offset (99.62 -> 90.42), _validateTile's probes (h3maped
// 100 -> 98.48) and _getTransitions (100 -> 87.59), and is neutral in
// _setTileInfo, the dimension accessors and the invalid-span tests.
VA(0x005b48d0, 0x8d)  // repeated caller identity in 0x5b3dd0..0x5b76f0
inline const TTerrainPlacementOp::_TImpl::_TTileCache& TTerrainPlacementOp::_TImpl::_getTileCache(
    const TTilePoint& point) const
{
    u32 index = point.y() * m_size.x() + point.x();
    if (!m_packedCells[index].m_initialized)
        _loadTileCache(point, index);
    return m_packedCells[index];
}

// SoD 3.1 0x6bccc0 and Mac 0x255ea4 finish the pending work, store both
// values and return nothing.
// Loki TerrainPlacement.cpp:1575,1577-1578 checks the map, terrain
// and frequency when setting up a brush. The same checks on reset
// are inferred. Together with the two checks in finish they keep
// erase(key)'s _Distance out of line at 0x5b7520 as in Complete.
MAC_ADDRESS(0x255ea4, 0x4c)
void TTerrainPlacementOp::_TImpl::reset(TTerrainType terrain, u32 strength)
{
    assert(m_adapter != NULL);
    assert(terrain >= 0 && terrain < kNumTerrainTypes);
    assert(strength <= s_kMaxSpecialTileFrequency);
    finish();
    _m_terrainType = terrain;
    m_transitionStrength = strength;
}

// Loki's TTerrainPlacementOp::operator() repaints a cell that already has
// the paint terrain inline: pick the full tile, store it unflipped. Retail
// Mac 0x255f9c/0x255fc4 calls _pickFullTile and _setTileInfo directly here,
// with no base-tile helper call. h3maped 0x4bb681 is exact in this form,
// and the game is too since _getTileTerrainType reads the cell field.
VA(0x005b4960, 0x1b2)
MAC_ADDRESS(0x255ef0, 0x11c)
void TTerrainPlacementOp::_TImpl::operator()(
    u32 left, u32 top,
    u32 rectangleWidth, u32 rectangleHeight)
{
    u32 right = left + rectangleWidth;
    u32 bottom = top + rectangleHeight;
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

// Own-terrain checks share the predicates used with the selected paint
// terrain. Retail retains the nested predicate in the horizontal check and expands
// the vertical check at the four adjacent-row/column probes.
inline bool TTerrainPlacementOp::_TImpl::_isInvalidHoriz(const TTilePoint& point) const
{
    return _wouldBeInvalidHoriz(point, _getTileTerrainType(point));
}

inline bool TTerrainPlacementOp::_TImpl::_isInvalidVert(const TTilePoint& point) const
{
    return _wouldBeInvalidVert(point, _getTileTerrainType(point));
}

// Written as the /Od SoD 3.1 game has it (0x6bcf20): the picked frame
// passed straight into the tile, the lower and right bounds read from
// m_size, the neighbour's terrain compared with the paint terrain in place,
// the loop point built through TPoint<int>'s converting constructor. Its
// _pickFullTile takes two more zero arguments than Complete's (the editor
// retains the two-argument form, h3maped 0x4bcfc3); otherwise byte-equal at
// /Od. Both images are exact (game 99.09 in the earlier shape).
VA_AT(h3maped, 0x004bb74b, 0x2c8)
VA(0x005b4b20, 0x5cb)
MAC_ADDRESS(0x256014, 0x580) // anchor-callee 0x5b4960, 0x5b5440; thiscall, ret 4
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
        bool neighbourExists[TILE_DIR_COUNT];
        _computeAdjacentDirs(point, neighbourExists);
        for (u32 direction = 0; direction < TILE_DIR_COUNT; ++direction) {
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
    if (_isInvalid(point))
        _m_invalidSet.insert(point);
    else
        _validTilePlaced(point);
}

VA(0x005b50f0, 0x34e)
MAC_ADDRESS(0x2565ac, 0x638) // anchor-callee 0x5b4c72, 0x5b50dd; thiscall, ret 4
void TTerrainPlacementOp::_TImpl::_validTilePlaced(const TTilePoint& point)
{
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

// Repair a one-cell terrain gap, then merge all but the largest remaining
// gap in the neighbour ring. Cardinal directions have weight two and
// diagonals weight one. The worklist at 0x5b72f0 passes its first primary
// point to this method; PaintPoint consumes the resulting repairs.
// Written as the /Od SoD 3.1 game has it (0x6bdbe0, byte-equal at /Od):
// both repair tests choose the lower/left cell first (the condition is the
// complement of the earlier spelling), the cells built through the point
// accessors, the paint terrain read as the field; the gap scan as a
// do-while advancing to the next unmatched direction inside for (;;), both
// exits as gotos, the direction wrapped with & 7, the diagonal weight
// tested in place; the compaction walks the chosen gap index itself. Both
// images are exact (game 99.18 in the earlier shape).
VA_AT(h3maped, 0x004bbd01, 0x2cb)
VA(0x005b5440, 0x628)
MAC_ADDRESS(0x256be4, 0x630) // anchor-callee 0x5b7358; thiscall, ret 4; retail-only
void TTerrainPlacementOp::_TImpl::_validateTile(const TTilePoint& point)
{
    if (_isInvalidVert(point)) {
        if (_isInvalid(TTilePoint(point.x(), point.y() - 1))
            || (!_isInvalid(TTilePoint(point.x(), point.y() + 1))
                && (!_wouldBeInvalidHoriz(TTilePoint(point.x(), point.y() - 1), _m_terrainType)
                    || _wouldBeInvalidHoriz(TTilePoint(point.x(), point.y() + 1), _m_terrainType))))
            _placeTile(TTilePoint(point.x(), point.y() - 1));
        else
            _placeTile(TTilePoint(point.x(), point.y() + 1));
    }
    if (_isInvalidHoriz(point)) {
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
        bool matches[TILE_DIR_COUNT];
        _computeAdjacentSimilar(point, matches);
        TRmgTerrainGap aAdjDifferentSpan[TILE_DIR_COUNT / 2];
        u32 numAdjDifferentSpans = 0;
        u32 startDir = 0;
        while (!matches[startDir])
            ++startDir;

        u32 direction = startDir;
        for (;;) {
            do {
                direction = (direction + 1) & 7;
                if (direction == startDir)
                    goto gapsBuilt;
            } while (matches[direction]);
            u32 currentGap = numAdjDifferentSpans++;
            aAdjDifferentSpan[currentGap].m_weight = 0;
            aAdjDifferentSpan[currentGap].m_start = direction;
            aAdjDifferentSpan[currentGap].m_length = 0;
            do {
                aAdjDifferentSpan[currentGap].m_weight += (direction & 1) ? 1 : 2;
                ++aAdjDifferentSpan[currentGap].m_length;
                direction = (direction + 1) & 7;
                if (direction == startDir)
                    goto gapsBuilt;
            } while (!matches[direction]);
        }

    gapsBuilt:
        bool neighbourExists[TILE_DIR_COUNT];
        _computeAdjacentDirs(point, neighbourExists);
        do {
            u32 smallest = 0;
            u32 smallestWeight = aAdjDifferentSpan[0].m_weight;
            u32 gap;
            for (gap = 1; gap < numAdjDifferentSpans; ++gap) {
                if (aAdjDifferentSpan[gap].m_weight < smallestWeight) {
                    smallest = gap;
                    smallestWeight = aAdjDifferentSpan[gap].m_weight;
                }
            }
            for (direction = aAdjDifferentSpan[smallest].m_start;
                 direction != ((aAdjDifferentSpan[smallest].m_start + aAdjDifferentSpan[smallest].m_length) & 7);
                 direction = (direction + 1) & 7) {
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
// SoD 3.1 uses the same x() and y() on the cursor and the size at this+0xc.
// All eleven neighbour constructors pass their result straight to _getTileTerrainType
// (e.g. 0x6be74b and 0x6be754). Keeping seven as named locals with the
// point accessors changes allocation from +0x5b in the game (99.21%).
VA(0x005b5a70, 0x8a7)
MAC_ADDRESS(0x257214, 0xd54)
void TTerrainPlacementOp::_TImpl::_processTransitions()
{
    std::vector<b8> edgeCounts(m_size.x() * m_size.y());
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
                TTransType neighbours[TILE_DIR_COUNT];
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

                u32 newFrame;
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

                u32 newFrame = _pickFullTile(point, tile.m_terrain, tile.m_frame);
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

// The cell's tile as the packed cache holds it. h3maped keeps it out of line
// right after _processTransitions (0x4bc5a3, the tile returned through a hidden
// pointer), its only caller; the game expands it. Role-derived name.
// SoD 3.1 0x6bf400 calls _getTileCache, then constructs the tile at
// 0x6bf47c with the four fields (constructor 0x5ff110). Mac 0x257d14
// also converts both flip bits to bool before copying the temporary.
// A separate cell-level accessor exceeds the editor's /O1 limit (18/12).
VA_AT(h3maped, 0x004bc5a3, 0x4d)
inline TTerrainPlacementOp::TAbstractMap::TTileInfo TTerrainPlacementOp::_TImpl::_getTileInfo(const TTilePoint& point) const
{
    const _TTileCache& cell = _getTileCache(point);
    return TAbstractMap::TTileInfo(static_cast<TTerrainType>(cell.m_terrain), cell.m_frame,
                           cell.m_flipX != 0, cell.m_flipY != 0);
}

// Finish the pending repairs before changing the brush or destroying it.
//
// Loki TerrainPlacement.cpp:1592,1602 retains both point names and
// checks in the destructor. Mac 0x257f68 shares this work between
// the destructor and reset. Erase testPt before checking its terrain.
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

VA(0x005b6320, 0x107)
MAC_ADDRESS(0x25803c, 0x160)
bool TTerrainPlacementOp::_TImpl::_wouldBeInvalidHoriz(
    const TTilePoint& point, TTerrainType terrain) const
{
    return point.x() > 0 && point.x() < m_size.x() - 1
        && _getTileTerrainType(TTilePoint(point.x() - 1, point.y())) != terrain
        && _getTileTerrainType(TTilePoint(point.x() + 1, point.y())) != terrain;
}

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
// Loki's computeAdjacentSimilar clamps four scalar neighbour coordinates
// and spells each neighbour as its own getCell(x, y) query. Retail Mac
// 0x2583d4..0x2584d0 agrees: the clamped rows and columns stay in
// registers and every query builds its own point in a fresh stack slot
// (0x204, 0x1f8, 0x1ec, ...). The editor is exact in this form.
// The game is exact too since the cell lookup reads the point through its
// accessors: its east query then keeps retail's retained lookup call.
// SoD 3.1 0x6bf810 (and _getTransitions, 0x6bfde0) read the point and the
// size through x() and y() as well.
// (Two corner points feeding the diagonals and one reused cardinal point
// moved through its setters had reproduced all 714 bytes, but that shape
// was chosen for its inline-budget and stack-home effects, and Mac's
// separate temporaries contradict it.)
VA(0x005b6540, 0x2ca)
MAC_ADDRESS(0x2582fc, 0x4f8) // anchor-callee 0x5b58f8, 0x5b681e; retail-only
void TTerrainPlacementOp::_TImpl::_computeAdjacentSimilar(
    const TTilePoint& point, bool (&matches)[TILE_DIR_COUNT]) const
{
    TTerrainType terrain = _getTileTerrainType(point);
    u32 north = point.y() > 0 ? point.y() - 1 : point.y();
    u32 south = point.y() < m_size.y() - 1 ? point.y() + 1 : point.y();
    u32 west = point.x() > 0 ? point.x() - 1 : point.x();
    u32 east = point.x() < m_size.x() - 1 ? point.x() + 1 : point.x();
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
// Loki and Mac 0x25888c test the final run before advancing, then return
// false after wrapping. This restores the editor's return-block order and
// keeps the game exact; removing the shared exit alone falls short in both.
VA(0x005b6810, 0x84)
MAC_ADDRESS(0x2587f4, 0xd0)
bool TTerrainPlacementOp::_TImpl::_hasMultipleAdjSimilarSpans(const TTilePoint& point) const
{
    bool matches[TILE_DIR_COUNT];
    _computeAdjacentSimilar(point, matches);
    u32 first = 0;
    u32 direction;
    while (matches[first]) {
        first = (first + 1) & 7;
        if (first == 0)
            return false;
    }
    direction = first;
    do {
        direction = (direction + 1) & 7;
        if (direction == first)
            return false;
    } while (!matches[direction]);
    do {
        direction = (direction + 1) & 7;
        if (direction == first)
            return false;
    } while (matches[direction]);
    do {
        if (matches[direction])
            return true;
        direction = (direction + 1) & 7;
    } while (direction != first);
    return false;
}

// SoD 0x6bfcf0 and 0x6bfd80 and Mac 0x2588c4 and 0x258a64 place
// these two methods between _hasMultipleAdjSimilarSpans and _getTransitions.
// Loki's free functions are weak (0x836ce80 and 0x836cf20). The
// painter's combined test is ordinary here. Mac retains all eight calls
// and stock LINK needs the discarded body, unlike the two tile getters.
// Loki's isInvalid combines the two gap checks. The Windows editor sends both
// successes to one byte-return block. This matches all 79 editor bytes and
// the game's _placeTile expansion; separate guards or an else-if chain do
// not.
// Keep the separation helper's byte result as the direct final return:
// booleanizing it changed the exact destructor comparisons in prior probes.
MAC_ADDRESS(0x2588c4, 0x1a0)
bool TTerrainPlacementOp::_TImpl::_isInvalid(const TTilePoint& point) const
{
    if (_isInvalidHoriz(point) || _isInvalidVert(point))
        return true;
    if (g_rmgTerrainRules[_getTileTerrainType(point)]->m_allowsSeparatedNeighbours)
        return false;
    return _hasMultipleAdjSimilarSpans(point);
}

// Mac retains this adapter in both point painting and terrain repair. Loki's
// inline layer overload of _computeAdjacentDirs performs the same dimension
// lookup in TerrainPlacement.cpp's anonymous namespace (h3maped 0x836cf20,
// computeAdjacentDirs__37_GLOBAL_.N.TerrainPlacement.cpp...); the /Od SoD
// 3.1 game calls it with the painter as this (0x6bfd80): a member here.
MAC_ADDRESS(0x258a64, 0x3c)
inline void TTerrainPlacementOp::_TImpl::_computeAdjacentDirs(
    const TTilePoint& point, bool (&available)[TILE_DIR_COUNT]) const
{
    ::computeAdjacentDirs(m_size.x(), m_size.y(), point.x(), point.y(), available);
}

VA(0x005b68a0, 0x2ff)
MAC_ADDRESS(0x258aa0, 0x478)
void TTerrainPlacementOp::_TImpl::_getTransitions(
    const TTilePoint& point, TTransType (&neighbours)[TILE_DIR_COUNT]) const
{
    TTerrainType terrain = _getTileTerrainType(point);
    u32 north = point.y() > 0 ? point.y() - 1 : point.y();
    u32 south = point.y() < m_size.y() - 1 ? point.y() + 1 : point.y();
    u32 west = point.x() > 0 ? point.x() - 1 : point.x();
    u32 east = point.x() < m_size.x() - 1 ? point.x() + 1 : point.x();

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
// Written as the /Od SoD 3.1 game has it (0x6c0110, byte-equal at /Od): the
// table index in a local, the clamp limits from m_size. With clamp
// in its /Od form as well, the map editor's table stores follow (97.34 ->
// 100); the game stays exact.
VA(0x005b6ba0, 0x24c)
MAC_ADDRESS(0x258f18, 0x360)
VA_AT(h3maped, 0x004bcb91, 0x1b1)
bool TTerrainPlacementOp::_TImpl::_isOutsideDiag(
    const TTilePoint& point, const TFlippedState& flip) const
{
    // Retail construction guard byte 0x6a52a0 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a52a0, aakDiagOffsetGuard, aakDiagOffset)

    // The guarded initializer registers atexit(0x5b6df0), this table's empty
    // cleanup, placed right after this function.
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
    s32 index = (flip.m_flipY << 1) | flip.m_flipX;
    const TPoint<int>* pair = aakDiagOffset[index];
    TTilePoint nearby(
        clamp(
            0, static_cast<s32>(point.x()) + pair[0].x(), static_cast<s32>(m_size.x()) - 1),
        clamp(
            0, static_cast<s32>(point.y()) + pair[0].y(), static_cast<s32>(m_size.y()) - 1));
    if (_getTileTerrainType(nearby) == terrain)
        return true;
    nearby.x(clamp(
        0, static_cast<s32>(point.x()) + pair[1].x(), static_cast<s32>(m_size.x()) - 1));
    nearby.y(clamp(
        0, static_cast<s32>(point.y()) + pair[1].y(), static_cast<s32>(m_size.y()) - 1));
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
    // Retail construction guard byte 0x6a3d64 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a3d64, akDiagOffsetGuard, akDiagOffset)

    // atexit(0x5b6fc0): the table's empty cleanup, right after this function.
    VA_COMPGEN(0x005b6fc0, 0x1, STATIC_DTOR, akDiagOffset)
    DATA(0x006A3D68)
    static const TPoint<int> akDiagOffset[4] = {
        TPoint<int>(2, 2), TPoint<int>(-2, 2), TPoint<int>(2, -2), TPoint<int>(-2, -2)
    };
    TTerrainType terrain = _getTileTerrainType(point);
    s32 index = (flip.m_flipY << 1) | flip.m_flipX;
    const TPoint<int>& offset = akDiagOffset[index];
    TTilePoint nearby(
        clamp(0, static_cast<s32>(point.x()) + offset.x(), static_cast<s32>(m_size.x()) - 1), point.y());
    if (_getTileTerrainType(nearby) != terrain)
        return true;
    nearby.x(point.x());
    nearby.y(clamp(0, static_cast<s32>(point.y()) + offset.y(), static_cast<s32>(m_size.y()) - 1));
    return _getTileTerrainType(nearby) != terrain;
}

// Loki's _computeEffectiveFrequency reads each neighbour as
// getCell(x - 1, y) and so on: the neighbour point is constructed from its
// coordinates, which makes h3maped 0x4bce6d exact (the game is exact
// either way); a copy of the point with one coordinate reset spills the
// other coordinate early in the editor.
VA(0x005b6fd0, 0x271)
MAC_ADDRESS(0x259500, 0x444)
VA_AT(h3maped, 0x004bce6d, 0x156)
u32 TTerrainPlacementOp::_TImpl::_computeEffectiveFrequency(
    const TTilePoint& point, TTerrainType terrainType) const
{
    u32 strength = m_transitionStrength;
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

// The frame getter is the counterpart of the terrain getter above.
// SoD emits it at 0x6c0b80 after its first user, _computeEffectiveFrequency.
// Mac expands both lookups together in all four probes (0x259500).
inline u32 TTerrainPlacementOp::_TImpl::_getTileNum(const TTilePoint& point) const
{
    return _getTileCache(point).m_frame;
}

// A base frame for one cell: strength first, then the selected rule's
// virtual receiver. Loki's TerrainPlacement.cpp has the same pair after
// _computeEffectiveFrequency: _pickFullTile(x, y, terrain) for a fresh
// tile and _pickFullTile(x, y, terrain, requestedTileNum) to keep one.
// h3maped keeps the fresh-tile form out of line (0x4bcfc3, called by
// operator() and _placeTile) and expands the other in _processTransitions.
MAC_ADDRESS(0x259944, 0x54)
VA_AT(h3maped, 0x004bcfc3, 0x22)
u32 TTerrainPlacementOp::_TImpl::_pickFullTile(const TTilePoint& point, TTerrainType terrain) const
{
    u32 strength = _computeEffectiveFrequency(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength);
}

MAC_ADDRESS(0x259998, 0x60)
u32 TTerrainPlacementOp::_TImpl::_pickFullTile(
    const TTilePoint& point, TTerrainType terrain, u32 oldFrame) const
{
    u32 strength = _computeEffectiveFrequency(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, oldFrame);
}

VA_AT(h3maped, 0x004bcfe5, 0x10)
void TTerrainPlacementOp::repaintMap(TAbstractMap* pMap, u32 specialTileFrequency)
{
    _TImpl::repaintMap(pMap, specialTileFrequency);
}

// Both the editor (0x4bd0b4, 0x4bd0d1) and the game emit the owning
// auto_ptr destructor followed by this body. SoD 3.1 has it with the
// deleting wrapper (0x6c19b0, 0x6c1a00), and Mac emits it on use after
// ~TTerrainPlacementOp at 0x259aa4.
VA(0x005b76f0, 0x209)
MAC_ADDRESS(0x259be4, 0xb8) // anchor-callee 0x5b76e0; retained painter destructor
inline TTerrainPlacementOp::_TImpl::~_TImpl()
{
    finish();
}

VA(0x005b7250, 0x9a)
MAC_ADDRESS(0x2599f8, 0xac) // anchor-callee 0x54017e; allocation and throw RTTI
OD_ADDRESS(0x6c0cb0, 0xc2)
TTerrainPlacementOp::TTerrainPlacementOp(
    TTerrainPlacementOp::TAbstractMap* pMap, TTerrainType terrainType, u32 specialTileFrequency)
    : m_painter(new _TImpl(pMap, terrainType, specialTileFrequency))
{
    SIZE(_TImpl, 0x44);
    if (!m_painter.get())
        throw TAllocationFailure();
}

VA(0x005b72f0, 0x225)
MAC_ADDRESS(0x259aa4, 0xc8) // anchor-callee 0x540207; auto_ptr ownership cleanup
TTerrainPlacementOp::~TTerrainPlacementOp()
{
}

VA(0x005b7520, 0x16a)
MAC_ADDRESS(0x259c9c, 0x24)
OD_ADDRESS(0x6c0de0, 0x2c)
void TTerrainPlacementOp::reset(TTerrainType terrain, u32 strength)
{
    m_painter->reset(terrain, strength);
}

VA(0x005b7690, 0x1f)
MAC_ADDRESS(0x259cc0, 0x24) // anchor-callee 0x5401e9; four unsigned rectangle args
void TTerrainPlacementOp::operator()(
    u32 left, u32 top,
    u32 rectangleWidth, u32 rectangleHeight)
{
    (*m_painter)(left, top, rectangleWidth, rectangleHeight);
}

// The brush constructor's allocation-failure unwind reaches the retained
// Dinkumware auto_ptr destructor. Its {owns, pointer} layout, pointee
// destructor call, and scalar delete exactly identify this specialization.
VA_COMPGEN(0x005b76d0, 0x20, IMPLICIT_DTOR, rmgTerrainPainter_auto_ptr)

// The terrain work set's insertion at 0x5b7cd0 calls the admitted grid-point
// comparator and the retained node insertion at 0x5b8720. Both node insertion
// and initialization allocate 0x18-byte nodes and share nil at 0x6a52c4
// (reference count 0x6a52c8). Existing set operations emit all three bodies.
// Initialization and node insertion match all 168/766 bytes.
// Node insertion's _Construct call at 0x5b877c shares the 15-byte two-dword
// copy at 0x5b8cc0 with type_dialog_resource; both emitted bodies agree.
// With a concrete point VC6 compiles its comparator
// before insertion, elides the lock's EH frame and changes the return tails.
// The generic coordinate owner defers its ordinary template comparator and
// reproduces all 342 bytes, including the lock unwind, without altering STL.
VA_COMPGEN(0x005b7cd0, 0x156, TREE_INSERT, TPoint_unsigned_int)

VA_COMPGEN(0x005b8670, 0xa8, TREE_INIT, TPoint_unsigned_int)

VA_COMPGEN(0x005b8720, 0x2fe, TREE_NODE_INSERT, TPoint_unsigned_int)

// Public insert's predecessor test calls this node walk; its color field
// at +0x14 and nil references identify the same terrain point-set instance.
// The naturally emitted body matches all 179 bytes.
VA_COMPGEN(0x005b8aa0, 0xb3, TREE_CONST_ITERATOR_DEC, TPoint_unsigned_int)

VA_COMPGEN(0x005b7f60, 0x59, TREE_ERASE_KEY, TPoint_unsigned_int)

// The retained erase(key) calls 0x5b7e30 with two iterators and a hidden
// result pointer. Its whole-range branch recursively clears nodes through
// 0x5b85f0; its partial-range branch increments then calls 0x5b8090.
// All three share the point tree's nil sentinel at 0x6a52c4. These ordinary
// Dinkumware bodies are naturally emitted by the existing set operations.
// All 289/1295/126 bytes match respectively. The retained _Lockit destructor
// at 0x60b634 releases the CRT lock through LeaveCriticalSection.
VA_COMPGEN(0x005b7e30, 0x121, TREE_ERASE_RANGE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8090, 0x50f, TREE_ERASE_ITERATOR, TPoint_unsigned_int)

VA_COMPGEN(0x005b85f0, 0x7e, TREE_ERASE, TPoint_unsigned_int)

// Both erase overloads and the admitted distance loop retain this successor
// walk. Its 0x6a52c4 nil references prove the terrain point-set ownership;
// the naturally emitted TTilePoint specialization matches all 163 bytes.
VA_COMPGEN(0x005b8bc0, 0xa3, TREE_CONST_ITERATOR_INC, TPoint_unsigned_int)

// The canonical coordinate comparator uses its getX/getY interface. Its
// retained 32-byte body stays exact, and the expanded comparison here now
// loads node-y before key-y as retail does; direct fields do not.
VA_COMPGEN(0x005b7fc0, 0x57, TREE_FIND, TPoint_unsigned_int)

VA_COMPGEN(0x005b8020, 0x35, VECTOR_ERASE, _TTileCache)

// SoD 3.1 constructs the edge counts at 0x6be3df. The constructor at
// 0x6c1870 calls _Ufill at 0x6c26b0, after the packed cell erase at
// 0x6c2510. Including rmg.h here via tiles.h introduces the generator's
// byte vector ahead of the painter, putting _Ufill ahead of that erase.
VA_COMPGEN(0x005b8060, 0x24, VECTOR_UFILL, unsigned_char)

// PaintPoint and TTerrainPlacementOp::reset retain this one-dword
// iterator wrapper around the tree's raw-node lower bound.
VA_COMPGEN(0x005b85a0, 0x17, TREE_LOWER_BOUND, TPoint_unsigned_int)

// PaintPoint retains the two-bound wrapper returning its iterator pair.
VA_COMPGEN(0x005b85c0, 0x2c, TREE_EQUAL_RANGE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8a20, 0x17, TREE_UPPER_BOUND, TPoint_unsigned_int)

// The retained public wrappers above delegate to these raw-node searches.
VA_COMPGEN(0x005b8a40, 0x59, TREE_LBOUND, TPoint_unsigned_int)

VA_COMPGEN(0x005b8b60, 0x59, TREE_UBOUND, TPoint_unsigned_int)

// Both work-set members unwind through this retained editor wrapper.
VA_COMPGEN(0x005b4860, 0x6e, IMPLICIT_DTOR, set)
VA_COMPGEN_AT(h3maped, 0x004bb67c, 0x5, IMPLICIT_DTOR, set)

// erase(key) in TTerrainPlacementOp::reset retains Dinkumware's
// public distance wrapper and its category-dispatched overload. The wrapper
// increments the caller's count directly; the unused tag argument accounts
// for the tagged body's missing self-store.
VA_COMPGEN(0x005b8c70, 0x2b, STD_DISTANCE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8cd0, 0x28, STD_DISTANCE_TAGGED, TPoint_unsigned_int)
