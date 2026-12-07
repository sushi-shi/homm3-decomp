// rmg_terrain.cpp - Complete-only random-map terrain transition support.

// The Dreamcast build contains no random-map generator compiland. Function
// ownership, field layout, helper boundaries, and call/expansion decisions in
// this unit therefore come directly from the retail x86 cluster.
#include "va.h"
#include "includes.h"

#include <stdlib.h>

#include "rmg_terrain.h"

#include "exceptions.h"
#include "tiles.h"


// oldFrame value of a cell painted from scratch.
enum ERmgTerrainFrameSentinel {
    RMG_NO_TERRAIN_FRAME = -1
};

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
namespace {

class TTerrainTypeTraits {
public:
    b8 m_blendsWithOtherTerrain; // +0x04
    // isInvalid and _validateTile consult this byte before joining
    // separated neighbour regions.
    b8 m_allowsSeparatedNeighbours; // +0x05

    TTerrainTypeTraits(b8 blendsWithOtherTerrain = 0,
        b8 allowsSeparatedNeighbours = 0)
        : m_blendsWithOtherTerrain(blendsWithOtherTerrain),
          m_allowsSeparatedNeighbours(allowsSeparatedNeighbours) {}
    // Retail's base vtable at 0x642c80 has six _purecall slots. The pure
    // destructor still has its ordinary out-of-line body at 0x5b3850.
    virtual ~TTerrainTypeTraits() = 0;
    virtual b8 hasSpecialTiles() = 0;
    virtual b8 isTileSpecial(s32 frame) = 0;
    virtual s32 getTileGroundShape(s32 frame) = 0;
    virtual s32 pickFullTile(s32 strength, s32 oldFrame) = 0;
    virtual s32 pickTransitionTile(
        s32 transition,
        TRmgTerrainFlip requestedFlip,
        TRmgTerrainFlip& selectedFlip,
        s32 oldFrame) = 0;
};

// Constructor 0x5b3780 retains the entry-array pointer at +0x10 and builds
// 58 first/count ranges at +0x14. This data-backed traits class supplies
// vtable 0x642c98.
class TNormalTerrainTypeTraits : public TTerrainTypeTraits {
public:
    // Loki 0x817cea8 takes this nested description and checks _m_akTileProps.
    // Its shape reader at 0x8183574 checks tileNum against _m_numTiles.
    struct TTileProps {
        ERmgTerrainShape m_transition;
        b8 m_special;
    };

    // Loki TNormalTerrainTypeTraits::_TGroundShapeProps: the first frame and
    // frame count of one shape's plain or special run of _m_akTileProps.
    struct _TGroundShapeProps {
        s32 m_firstFrame;
        u32 m_numTiles;

        // The constructor clears each range before the body's scan.
        _TGroundShapeProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    s32 m_specialFrameChance;                 // +0x08: percentage at full strength
    u32 _m_numTiles;                         // +0x0c
    const TTileProps* _m_akTileProps; // +0x10
    _TGroundShapeProps m_ranges[RMG_TERRAIN_SHAPE_COUNT][2]; // +0x14, [shape][special]

    TNormalTerrainTypeTraits(b8 blendsWithOtherTerrain,
        b8 allowsSeparatedNeighbours, s32 specialFrameChance,
        u32 entryCount, const TTileProps* entries);

    // Implicit destruction shares the base's retained cleanup at 0x5b3850;
    // both concrete rule vtables use the deleting wrapper at 0x5b3a50.
    virtual b8 hasSpecialTiles();
    virtual b8 isTileSpecial(s32 frame);
    virtual s32 getTileGroundShape(s32 frame);
    virtual s32 pickFullTile(s32 strength, s32 oldFrame);
    virtual s32 pickTransitionTile(
        s32 transition,
        TRmgTerrainFlip requestedFlip,
        TRmgTerrainFlip& selectedFlip,
        s32 oldFrame);

private:
    // Loki TNormalTerrainTypeTraits::_getGroundShape(unsigned int) const
    // (0x08183574), called by pickFullTile and pickTransitionTile.
    s32 _getGroundShape(s32 frame) const { return _m_akTileProps[frame].m_transition; }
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
        s32 m_firstFrame;
        u32 m_numTiles;

        _TTileSubsetProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    // The constructor at 0x5b3940 builds 116 first/count pairs from the
    // fixed table; both pickers read them through getSubsetProps (Loki
    // 0x0836cd70), the constructor indexes the array itself.
    class _TGroundShapeMap {
    public:
        _TTileSubsetProps m_ranges[RMG_TERRAIN_SHAPE_COUNT][2][2];  // [shape][flipX][flipY]

        _TGroundShapeMap();
        const _TTileSubsetProps& getSubsetProps(s32 shape, TRmgTerrainFlip flip) const
        {
            return m_ranges[shape][flip.m_flipX][flip.m_flipY];
        }
    };

    TRockTraits();
    virtual b8 hasSpecialTiles();
    virtual b8 isTileSpecial(s32 frame);
    virtual s32 getTileGroundShape(s32 frame);
    virtual s32 pickFullTile(s32 strength, s32 oldFrame);
    virtual s32 pickTransitionTile(
        s32 transition,
        TRmgTerrainFlip requestedFlip,
        TRmgTerrainFlip& selectedFlip,
        s32 oldFrame);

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


// Vtable 0x642cb0 slot 2 shares the false/ret-4 body at 0x5543f0.
MAC_ADDRESS(0x259d44, 0x8)
b8 TRockTraits::isTileSpecial(s32) { return 0; }

VA(0x005b3780, 0xb3)
MAC_ADDRESS(0x254be0, 0xf4)
TNormalTerrainTypeTraits::TNormalTerrainTypeTraits(
    b8 blendsWithOtherTerrain, b8 allowsSeparatedNeighbours,
    s32 specialFrameChance, u32 entryCount, const TTileProps* entries)
    : TTerrainTypeTraits(blendsWithOtherTerrain, allowsSeparatedNeighbours),
      m_specialFrameChance(specialFrameChance), _m_numTiles(entryCount), _m_akTileProps(entries)
{
    s32 transition = _m_akTileProps[0].m_transition;
    b8 special = _m_akTileProps[0].m_special;
    ++m_ranges[transition][special].m_numTiles;
    for (u32 index = 1; index < _m_numTiles; ++index) {
        if (_m_akTileProps[index].m_transition != transition || _m_akTileProps[index].m_special != special) {
            transition = _m_akTileProps[index].m_transition;
            special = _m_akTileProps[index].m_special;
            m_ranges[transition][special].m_firstFrame = index;
        }
        ++m_ranges[transition][special].m_numTiles;
    }
}

// Tests whether the special base-frame range is nonempty. The constructor
// at 0x5b3780 builds that range at +0x1c/+0x20 from its supplied entry array.
VA(0x005b3840, 0x0c)
MAC_ADDRESS(0x259dac, 0x14)  // Complete-only pattern terrain rule
b8 TNormalTerrainTypeTraits::hasSpecialTiles()
{
    return 0 < m_ranges[SHAPE_FILL][1].m_numTiles;
}

VA(0x005b3850, 0x07)
MAC_ADDRESS(0x254b98, 0x48)  // terrain-rule deleting destructors; Complete-only
TTerrainTypeTraits::~TTerrainTypeTraits()
{
}

// Vtable 0x642c98 slot 2 reads the byte at +4 in an eight-byte source entry.
// Constructor 0x5b3780 retains the entry pointer at +0x10 (0x5b37a2).
VA(0x005b3860, 0x11)
MAC_ADDRESS(0x254ce4, 0x14)  // Complete-only pattern terrain rule
b8 TNormalTerrainTypeTraits::isTileSpecial(s32 frame)
{
    return _m_akTileProps[frame].m_special;
}

// Each source entry is two dwords. Vtable 0x642c98 slot 3 returns
// the first dword of the requested entry through the pointer at +0x10.
VA(0x005b3880, 0x10)
MAC_ADDRESS(0x254cf8, 0x10)  // Complete-only pattern terrain rule
s32 TNormalTerrainTypeTraits::getTileGroundShape(s32 frame)
{
    return _m_akTileProps[frame].m_transition;
}

// The base-frame selector keeps an old frame that is already a full tile.
// Otherwise it picks the special range with the rule's strength-scaled
// percentage, falling back to the plain range, then chooses uniformly within
// that range.
VA(0x005b3890, 0x58)
MAC_ADDRESS(0x254d08, 0xc8)
s32 TNormalTerrainTypeTraits::pickFullTile(s32 strength, s32 oldFrame)
{
    if (oldFrame == RMG_NO_TERRAIN_FRAME || _getGroundShape(oldFrame) != SHAPE_FILL) {
        _TGroundShapeProps* range;
        if (m_ranges[SHAPE_FILL][1].m_numTiles > 0) {
            u32 chance =
                static_cast<u32>(m_specialFrameChance * strength) / RMG_FULL_BRUSH_STRENGTH;
            if (static_cast<u32>(rand() % 100) < chance)
                range = &m_ranges[SHAPE_FILL][1];
            else
                range = &m_ranges[SHAPE_FILL][0];
        } else {
            range = &m_ranges[SHAPE_FILL][0];
        }
        oldFrame = rand() % range->m_numTiles + range->m_firstFrame;
    }
    return oldFrame;
}

// Transition ranges are stored as two first/count pairs per transition
// (plain and special). This selector uses the plain pair and preserves an old
// frame whose entry already names the requested transition; the requested
// flip is copied out.
VA(0x005b38f0, 0x41)
MAC_ADDRESS(0x254dd0, 0x88)
s32 TNormalTerrainTypeTraits::pickTransitionTile(
    s32 transition,
    TRmgTerrainFlip requestedFlip,
    TRmgTerrainFlip& selectedFlip,
    s32 oldFrame)
{
    s32 frame;
    if (oldFrame == RMG_NO_TERRAIN_FRAME || _getGroundShape(oldFrame) != transition) {
        _TGroundShapeProps& range = m_ranges[transition][0];
        frame = rand() % range.m_numTiles + range.m_firstFrame;
    } else
        frame = oldFrame;
    selectedFlip = requestedFlip;
    return frame;
}

VA(0x005b3940, 0xc5)
MAC_ADDRESS(0x254e58, 0xe4)
TRockTraits::_TGroundShapeMap::_TGroundShapeMap()
{
    s32 transition = _s_akTileProps[0].m_transition;
    b8 flipX = _s_akTileProps[0].m_flipX;
    b8 flipY = _s_akTileProps[0].m_flipY;
    _TTileSubsetProps* range =
        &m_ranges[transition][flipX][flipY];
    ++range->m_numTiles;
    for (u32 index = 1; index < RMG_FIXED_TRANSITION_FRAME_COUNT; ++index) {
        if (_s_akTileProps[index].m_transition != transition || _s_akTileProps[index].m_flipX != flipX
            || _s_akTileProps[index].m_flipY != flipY) {
            transition = _s_akTileProps[index].m_transition;
            flipX = _s_akTileProps[index].m_flipX;
            flipY = _s_akTileProps[index].m_flipY;
            range = &m_ranges[transition][flipX][flipY];
            range->m_firstFrame = index;
        }
        ++range->m_numTiles;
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

VA(0x005b3a40, 0x03)
MAC_ADDRESS(0x254f6c, 0x8)
b8 TRockTraits::hasSpecialTiles()
{
    return 0;
}

// Both concrete six-slot terrain-rule vtables use this ICF-folded deleting
// wrapper. The emitted table-rule closure calls the shared retained destructor
// at 0x5b3850 and has the same complete-object delete semantics.
// The stateless table rule uses its implicit virtual destructor: retail
// 0x5b3a56 calls the retained base, then bit 0 selects scalar deletion.
VA_COMPGEN(0x005b3a50, 0x21, SCALAR_DELETING_DTOR, TRockTraits)

VA(0x005b3a80, 0x11)
MAC_ADDRESS(0x254f74, 0x10)
s32 TRockTraits::getTileGroundShape(s32 frame)
{
    return _s_akTileProps[frame].m_transition;
}

VA(0x005b3aa0, 0x31)
MAC_ADDRESS(0x254f84, 0x94)  // vtable 0x642cb0 slot 4; Complete-only table rule
s32 TRockTraits::pickFullTile(s32, s32 oldFrame)
{
    if (oldFrame == RMG_NO_TERRAIN_FRAME
        || _s_akTileProps[oldFrame].m_transition != SHAPE_FILL) {
        const _TTileSubsetProps& range =
            _s_kGroundShapeMap.getSubsetProps(SHAPE_FILL, TRmgTerrainFlip(false, false));
        oldFrame = rand() % range.m_numTiles + range.m_firstFrame;
    }
    return oldFrame;
}

VA(0x005b3ae0, 0x74)
MAC_ADDRESS(0x255018, 0xd8)
s32 TRockTraits::pickTransitionTile(
    s32 transition, TRmgTerrainFlip requestedFlip,
    TRmgTerrainFlip& selectedFlip, s32 oldFrame)
{
    if (oldFrame == RMG_NO_TERRAIN_FRAME
        || _s_akTileProps[oldFrame].m_transition != transition
        || _s_akTileProps[oldFrame].m_flipX != requestedFlip.m_flipX
        || _s_akTileProps[oldFrame].m_flipY != requestedFlip.m_flipY) {
        const _TTileSubsetProps& range =
            _s_kGroundShapeMap.getSubsetProps(transition, requestedFlip);
        oldFrame = rand() % range.m_numTiles + range.m_firstFrame;
    }
    selectedFlip = TRmgTerrainFlip(false, false);
    return oldFrame;
}

// The frame tables and rules are defined here: retail runs the ten rule
// initializers at 0x5b3b60..0x5b3dc9, between TRockTraits::pickTransitionTile
// (0x5b3ae0) and initializePackedCell (0x5b3dd0), and lays the tables out in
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
    {SHAPE_FILL, false, false}, {SHAPE_FILL, false, false}, {SHAPE_FILL, false, false},
    {SHAPE_FILL, false, false}, {SHAPE_FILL, false, false}, {SHAPE_FILL, false, false},
    {SHAPE_FILL, false, false}, {SHAPE_FILL, false, false},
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
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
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
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_N_W_SE_HARD, false},
};

DATA(0x00642a10)
static const TNormalTerrainTypeTraits::TTileProps g_rmgSandPatternEntries[24] = {
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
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
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
};

// The ten traits objects live in the anonymous namespace with their classes:
// retail's .bss holds them in one run at the namespace's place in both
// images, ordered as k<Terrain>Traits orders them in the namespace's table
// (docs/vc6/data-layout.md). No symbol names them.
namespace {

// Retail's nine atexit callbacks load the matching rule into ecx and tail-call
// TTerrainTypeTraits::~TTerrainTypeTraits (0x005B3850). VC6 emits the same callbacks
// through the implicit derived destructor, whose bytes and vtable relocation
// are identical to the retained base destructor (LINK folds the two bodies).
DATA(0x006a48d0)
TNormalTerrainTypeTraits kDirtTraits(1, 1, 50, 46, g_rmgDirtPatternEntries);

VA_COMPGEN(0x005b3b60, 0x23, STATIC_CTOR, kDirtTraits)

VA_COMPGEN(0x005b3b90, 0x0a, STATIC_DTOR, kDirtTraits)
DATA(0x006a44f8)
TNormalTerrainTypeTraits kSandTraits(0, 1, 70, 24, g_rmgSandPatternEntries);

VA_COMPGEN(0x005b3ba0, 0x23, STATIC_CTOR, kSandTraits)

VA_COMPGEN(0x005b3bd0, 0x0a, STATIC_DTOR, kSandTraits)
DATA(0x006a3d88)
TNormalTerrainTypeTraits kGrassTraits(1, 1, 50, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3be0, 0x23, STATIC_CTOR, kGrassTraits)

VA_COMPGEN(0x005b3c10, 0x0a, STATIC_DTOR, kGrassTraits)
DATA(0x006a3f70)
TNormalTerrainTypeTraits kSnowTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3c20, 0x23, STATIC_CTOR, kSnowTraits)

VA_COMPGEN(0x005b3c50, 0x0a, STATIC_DTOR, kSnowTraits)
DATA(0x006a46e0)
TNormalTerrainTypeTraits kSwampTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3c60, 0x23, STATIC_CTOR, kSwampTraits)

VA_COMPGEN(0x005b3c90, 0x0a, STATIC_DTOR, kSwampTraits)
DATA(0x006a4ab8)
TNormalTerrainTypeTraits kRoughTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3ca0, 0x23, STATIC_CTOR, kRoughTraits)

VA_COMPGEN(0x005b3cd0, 0x0a, STATIC_DTOR, kRoughTraits)
DATA(0x006a5070)
TNormalTerrainTypeTraits kSubterraneanTraits(1, 1, 60, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3ce0, 0x23, STATIC_CTOR, kSubterraneanTraits)

VA_COMPGEN(0x005b3d10, 0x0a, STATIC_DTOR, kSubterraneanTraits)
DATA(0x006a4e88)
TNormalTerrainTypeTraits kLavaTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

VA_COMPGEN(0x005b3d20, 0x23, STATIC_CTOR, kLavaTraits)

VA_COMPGEN(0x005b3d50, 0x0a, STATIC_DTOR, kLavaTraits)
DATA(0x006a4ca0)
TNormalTerrainTypeTraits kWaterTraits(0, 0, 0, 33, g_rmgWaterPatternEntries);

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
const s32 g_rmgReflectedNeighbours[2][2][TILE_DIR_COUNT] = {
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

// Provisional value-return helper, auto-inlined at every selector site.
// Returning the constructed value reproduces retail's temporary at ebp-2
// and the saved output pointer at ebp-8. A named local return instead puts
// them at ebp-8 and ebp-4; replacing the helper calls with direct
// construction changes the fourth reflection loop's registers.
// An explicit empty flip destructor prevents the helper from auto-inlining.
static TRmgTerrainFlip makeTerrainFlip(bool x, bool y)
{
    return TRmgTerrainFlip(x, y);
}

// Mac 0x255224..0x255268 writes validity, terrain, frame and both flips
// in the same order as setTile. VC6 combines them into one word store.
VA(0x005b3dd0, 0x6f)
MAC_ADDRESS(0x2551b4, 0xd0)
void TRmgTerrainPainter::initializePackedCell(
    const TTilePoint& point, u32 index)
{
    TRmgTerrainTile tile = m_adapter->getTile(point);
    TRmgPackedTerrainCell& packed = m_packedCells[index];
    packed.setInitialized();
    packed.setTerrain(tile.m_terrain);
    packed.setFrame(tile.m_frame);
    packed.setFlipX(tile.m_flipX);
    packed.setFlipY(tile.m_flipY);
}

// The map editor's repaint: every full tile of a terrain with special
// frames gets a newly chosen base frame (Loki's
// TTerrainPlacementOp::_repaintMapLayer). Only h3maped calls it.
VA_AT(h3maped, 0x004bae0d, 0xe4)
void TRmgTerrainPainter::repaintMap(TTerrainPlacementOp::TAbstractMap* map, u32 specialTileFrequency)
{
#if defined(HOMM3_TARGET_MAC)
    TTilePoint size = map->getSize();
#else
    TTilePoint size = map->getSize(TTilePoint());
#endif
    for (u32 y = 0; y < size.y(); ++y)
        for (u32 x = 0; x < size.x(); ++x) {
            s32 terrain = map->getTerrain(TTilePoint(x, y));
            TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
            if (rule->hasSpecialTiles() && rule->getTileGroundShape(map->getFrame(TTilePoint(x, y))) == SHAPE_FILL) {
                u32 frequency = computeEffectiveFrequency(specialTileFrequency, map, TTilePoint(x, y), terrain);
                s32 frame = rule->pickFullTile(frequency, RMG_NO_TERRAIN_FRAME);
                map->setFrame(TTilePoint(x, y), frame);
            }
        }
}

// Halves the special tile frequency for each neighbour of the same terrain
// that already shows a special frame (Loki's
// TTerrainPlacementOp::_computeEffectiveFrequency).
VA_AT(h3maped, 0x004baef1, 0x148)
u32 TRmgTerrainPainter::computeEffectiveFrequency(u32 specialTileFrequency,
    TTerrainPlacementOp::TAbstractMap* map, const TTilePoint& point, s32 terrain)
{
#if defined(HOMM3_TARGET_MAC)
    TTilePoint size = map->getSize();
#else
    TTilePoint size = map->getSize(TTilePoint());
#endif
    TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
    if (point.x() > 0) {
        TRmgTerrainTile tile = map->getTile(TTilePoint(point.x() - 1, point.y()));
        if (tile.m_terrain == terrain && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    if (point.y() > 0) {
        TRmgTerrainTile tile = map->getTile(TTilePoint(point.x(), point.y() - 1));
        if (tile.m_terrain == terrain && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    // Retail reads the east neighbour's row from the point's x (0x4bafbd).
    if (point.x() < size.x() - 1) {
        TRmgTerrainTile tile = map->getTile(TTilePoint(point.x() + 1, point.x()));
        if (tile.m_terrain == terrain && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    if (point.y() < size.y() - 1) {
        TRmgTerrainTile tile = map->getTile(TTilePoint(point.x(), point.y() + 1));
        if (tile.m_terrain == terrain && rule->isTileSpecial(tile.m_frame))
            specialTileFrequency >>= 1;
    }
    return specialTileFrequency;
}

// Loki TerrainPlacement.cpp's file-local getTransType (h3maped
// 0x817e078): the same three-way answer from the same terrain traits.
VA(0x005b3e40, 0x38)
MAC_ADDRESS(0x255284, 0x64)
s32 getTransType(s32 terrain, s32 neighbourTerrain)
{
    if (terrain == neighbourTerrain || terrain == eTerrainSand)
        return RMG_NEIGHBOUR_NO_EDGE;
    const TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
    const TTerrainTypeTraits* neighbourRule = g_rmgTerrainRules[neighbourTerrain];
    if (rule->m_blendsWithOtherTerrain) {
        if (neighbourRule->m_blendsWithOtherTerrain)
            return terrain != eTerrainDirt;
    }
    return RMG_NEIGHBOUR_HARD_EDGE;
}

// Loki's file-local computeGroundShape (h3maped 0x817e500) tries the same
// shapes in each flipped state.
// Loki's flip-negation operator recovers the editor's indexed object lifetime.
// Making flips const instead lowers the game; sharing one order
// pointer across the loops does not change either image's selector score.
VA_AT(h3maped, 0x004bb075, 0x558)
VA(0x005b3e80, 0x75f)
MAC_ADDRESS(0x2552e8, 0x980)  // _processTransitions calls it at 0x5b5f5b (fastcall)
s32 computeGroundShape(
    const s32* neighbours, TRmgTerrainFlip* flip)
{
    // Retail construction guard byte 0x6a52a1 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a52a1, terrainFlipsGuard, flips)

    // atexit(0x5b45e0): the table's empty cleanup, right after this function.
    VA_COMPGEN(0x005b45e0, 0x1, STATIC_DTOR, flips)
    DATA(0x006A52B8)
    static TRmgTerrainFlip flips[4] = {
        makeTerrainFlip(false, false), makeTerrainFlip(false, true),
        makeTerrainFlip(true, false), makeTerrainFlip(true, true)
    };
    u32 i;
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
                neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = flips[i];
                return SHAPE_E_S_BLEND_NE_SW_HARD;
            }
            if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = flips[i];
                return SHAPE_E_S_BLEND_SE_HARD;
            }
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHEAST]] != RMG_NEIGHBOUR_NO_EDGE) {
                *flip = flips[i];
                return neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE ? SHAPE_N_W_SE_BLEND : SHAPE_N_W_BLEND_SE_HARD;
            }
        } else if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
                   neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHEAST]] != RMG_NEIGHBOUR_NO_EDGE) {
                *flip = flips[i];
                return neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE ? SHAPE_N_W_SE_HARD : SHAPE_N_W_HARD_SE_BLEND;
            }
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            if (neighbours[order[TILE_DIR_SOUTHWEST]] != RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = flips[i];
                return SHAPE_E_HARD_SW_BLEND;
            } else {
                *flip = !flips[i];
                return SHAPE_N_W_HARD;
            }
        }
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_HARD_EDGE) {
            if (neighbours[order[TILE_DIR_NORTHEAST]] != RMG_NEIGHBOUR_HARD_EDGE) {
                *flip = flips[i];
                return SHAPE_S_HARD_NE_BLEND;
            } else {
                *flip = !flips[i];
                return SHAPE_N_W_HARD;
            }
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            if (neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_E_BLEND_SW_HARD;
            if (neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE)
                return SHAPE_S_BLEND_NE_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_N_W_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_N_W_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_E_BLEND_SW_HARD;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_S_BLEND_NE_HARD;
        }
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_E_HARD_SW_BLEND;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_S_HARD_NE_BLEND;
        }
        if ((neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
             neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) ||
            (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
             neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE)) {
            *flip = flips[i];
            return SHAPE_N_W_BLEND;
        }
        if ((neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE &&
             neighbours[order[TILE_DIR_NORTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) ||
            (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE &&
             neighbours[order[TILE_DIR_SOUTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE)) {
            *flip = flips[i];
            return SHAPE_N_W_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_EAST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_E_BLEND_SE_HARD;
        }
        if (neighbours[order[TILE_DIR_SOUTH]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_S_BLEND_SE_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_N_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTH]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_N_HARD;
        }
        if (neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_W_BLEND;
        }
        if (neighbours[order[TILE_DIR_WEST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_W_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_NW_SE_BLEND;
        }
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_BLEND_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_NW_BLEND_SE_HARD;
        }
        if (neighbours[order[TILE_DIR_NORTHWEST]] == RMG_NEIGHBOUR_HARD_EDGE &&
            neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_NW_SE_HARD;
        }
    }
    for (i = 0; i < 4; ++i) {
        const s32* order = g_rmgReflectedNeighbours[flips[i].m_flipX][flips[i].m_flipY];
        if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_BLEND_EDGE) {
            *flip = flips[i];
            return SHAPE_SE_BLEND;
        }
        if (neighbours[order[TILE_DIR_SOUTHEAST]] == RMG_NEIGHBOUR_HARD_EDGE) {
            *flip = flips[i];
            return SHAPE_SE_HARD;
        }
    }
    *flip = makeTerrainFlip(false, false);
    return SHAPE_FILL;
}

// The explicit output temporary uses VC6's non-const-reference binding
// extension. The returned reference is copied before that temporary dies at
// the full-expression boundary, matching retail's short output lifetime.
// This preserves virtual slot 3's proven ABI and both exact adapter bodies;
// a default output argument gives the same result. A separate value-query
// helper uses inline budget and leaves the shrinking size() call retained.
VA(0x005b45f0, 0x26d)
MAC_ADDRESS(0x255c68, 0xbc)
TRmgTerrainPainter::TRmgTerrainPainter(
    TTerrainPlacementOp::TAbstractMap* newAdapter, s32 terrain, s32 strength)
    : m_adapter(newAdapter), m_paintTerrain(terrain), m_transitionStrength(strength)
{
#if defined(HOMM3_TARGET_MAC)
    // Mac 0x255c68 calls the value-returning slot.
    m_size = m_adapter->getSize();
#else
    m_size = m_adapter->getSize(TTilePoint());
#endif
    m_packedCells.resize(getWidth() * getHeight(), TRmgPackedTerrainCell());
}

// The cache index reads the point and the size through TPoint's x()/y(),
// Loki's accessor spelling (its TPoint keeps _m_x/_m_y private). Direct
// fields give the same body but a lighter lookup, which the game's
// computeAdjacentSimilar then expands at its east query where retail
// keeps the call; the map editor is insensitive to it. This painter is
// not uniformly accessor-based: the same conversion lowers _placeTile's
// neighbour offset (99.62 -> 90.42), _validateTile's probes (h3maped
// 100 -> 98.48) and getTransitions (100 -> 87.59), and is neutral in
// setTile, the dimension accessors and the invalid-span tests.
VA(0x005b48d0, 0x8d)  // repeated caller identity in 0x5b3dd0..0x5b76f0
TRmgPackedTerrainCell* TRmgTerrainPainter::getPackedCell(
    const TTilePoint& point)
{
    u32 index = point.y() * m_size.x() + point.x();
    if (!m_packedCells[index].m_initialized)
        initializePackedCell(point, index);
    return &m_packedCells[index];
}

// Retail proves the shared accessor and its expanded uses, but supplies no
// source inline qualifier. Its ordinary TU definition preserves _placeTile
// and both exact painter/brush destructors. It reads the cell's terrain
// slice directly. A separate packed-cell getter adds a nested inline
// site that starves the game's Loki-form paintRectangle, which then calls
// initializePackedCell where retail expands it; the map editor is
// insensitive to the spelling.
s32 TRmgTerrainPainter::getTerrain(const TTilePoint& point)
{
    return getPackedCell(point)->m_terrain;
}

s32 TRmgTerrainPainter::getFrame(const TTilePoint& point)
{
    return getPackedCell(point)->m_frame;
}

u32 TRmgTerrainPainter::getWidth() const
{
    return m_size.m_x;
}

u32 TRmgTerrainPainter::getHeight() const
{
    return m_size.m_y;
}

// PaintPoint and both transition updates repeat this adapter/cache write.
// Mac 0x2550f0 and initializePackedCell both write validity before the four
// values, including the terrain and frame slices.
// This ordinary helper is inferred from retail expansions, with no DC name.
// Residual (editor): the terrain and frame slices are inserted from dword
// rather than byte reads of the tile fields. Const-reference setter inputs
// reproduce those reads but have no native support (Loki's TCellInfo and
// Mac 0x2550f0 read full words), so the value setters stay.
MAC_ADDRESS(0x2550f0, 0xc4)
void TRmgTerrainPainter::setTile(
    const TTilePoint& point, const TRmgTerrainTile& tile)
{
    m_adapter->setTile(point, tile);
    TRmgPackedTerrainCell& packed = m_packedCells[point.m_y * m_size.m_x + point.m_x];
    packed.setInitialized();
    packed.setTerrain(tile.m_terrain);
    packed.setFrame(tile.m_frame);
    packed.setFlipX(tile.m_flipX);
    packed.setFlipY(tile.m_flipY);
}

// Provisional terrain-comparison interface, inferred from the first
// eight-neighbour read at retail 0x5b4e55. Both accessors participate:
// flattening the configured-terrain read into the predicate expands that
// cache call. Keep these ordinary helpers and the base-tile constructor;
// their combined expansions recover the first and final cache boundaries.
// The guard return costs 47 against the comparison return's 38 (free).
// Under the trivial grid copy and a direct-initialized neighbour the free
// form expands the loop erase's distance wrapper; the 47-unit form refuses
// it while the final insert's pair constructor still expands, as in retail.
// Reading the configured terrain as the field, or swapping the operands,
// lowers the caller.
const s32& TRmgTerrainPainter::getPaintTerrain() const
{
    return m_paintTerrain;
}

bool TRmgTerrainPainter::isPaintTerrain(const TTilePoint& point)
{
    if (getTerrain(point) != getPaintTerrain())
        return false;
    return true;
}

// Loki's TTerrainPlacementOp::operator() repaints a cell that already has
// the paint terrain inline: pick the full tile, store it unflipped. Retail
// Mac 0x255f9c/0x255fc4 calls _pickFullTile and setTile directly here,
// with no base-tile helper call. h3maped 0x4bb681 is exact in this form,
// and the game is too since getTerrain reads the cell field.
VA(0x005b4960, 0x1b2)
MAC_ADDRESS(0x255ef0, 0x11c)
void TRmgTerrainPainter::paintRectangle(
    u32 x, u32 y,
    u32 rectangleWidth, u32 rectangleHeight)
{
    u32 endX = x + rectangleWidth;
    u32 endY = y + rectangleHeight;
    TTilePoint point;
    for (point.y(y); point.y() < endY; point.y(point.y() + 1)) {
        for (point.x(x); point.x() < endX; point.x(point.x() + 1)) {
            if (m_paintTerrain != getTerrain(point)) {
                _placeTile(point);
            } else {
                s32 frame = _pickFullTile(point, m_paintTerrain);
                setTile(point, TRmgTerrainTile(m_paintTerrain, frame));
            }
        }
    }
}

namespace {

// Mac retains this adapter in both point painting and terrain repair. Loki's
// inline layer overload of computeAdjacentDirs performs the same dimension
// lookup in TerrainPlacement.cpp's anonymous namespace (h3maped 0x836cf20,
// computeAdjacentDirs__37_GLOBAL_.N.TerrainPlacement.cpp...); only this TU
// expands it on Windows.
MAC_ADDRESS(0x258a64, 0x3c)
inline void computeAdjacentDirs(
    const TRmgTerrainPainter* painter, const TTilePoint& point, bool (&available)[8])
{
    ::computeAdjacentDirs(painter->getWidth(), painter->getHeight(),
                          point.x(), point.y(), available);
}

} // namespace

// Coordinate accessors preserve the cardinal probes' value temporaries when
// the native neighbour-mask adapter is present. The editor is exact.
// Game residual: the loop erase expands the three-argument std::_Distance
// into its category overload, where retail keeps the wrapper call. Value
// accessors for the signed loop-point origin, or its converting
// constructor, are lower. The solver fits a root one tuple lighter (or a
// callee 1..6 heavier); Loki's direct getCell(adjPt).getTerrainType() test
// in place of isPaintTerrain drops the game to 90.23. Declaring the loop's
// direction ahead of the loop (block or function scope) meets that window,
// as the unscoped frame does: all 56 calls then agree with retail, but
// the offset walk takes ebx where retail uses edx and its x/y sums swap
// registers (99.09, stable over 16 declaration offsets); the converting
// constructor (90.57), point + offset (90.52), accessor origin (93.57) and
// a named offset reference do not fix that. A bare block around the frame
// (99.62) was dropped on 2026-12-04: it is not a source fact. Also flat at
// 99.62 with that block (2026-12-03): the neighbour test as an enclosing
// block instead of `continue`, and the loop point direct-initialised from
// the sum. An inline member for the two opening statements, which
// paintRectangle's else arm repeats, is no substitute for that block: game
// 81.92 (84.87 as one expression), and the editor loses both callers
// (92.98, paintRectangle 52.08) (2026-12-06).
// The EDX walk follows the wrapper decision, not the initialisation: with
// the loop point direct-initialised (no block) the root is 976 cb against
// copy-init's 972, the erase site sees 620/5 = 124 (retail's refusal
// needs <= 122) and the expanded wrapper gives the EDX walk (99.62, editor
// exact); every variant that keeps the wrapper a call (copy-init, or
// direct init with field reads in the cardinal probes) takes EBX (99.09).
// Field reads in those probes 88.02-99.09, an int direction 99.51;
// compile-m gives one assembly over 154 states (2026-12-06).
// 2026-12-07: with the copy-initialised loop point all 56 calls equal
// retail's (`vc6 states` finds no budget difference at root cost 972), so
// the wrapper decision above is settled; what is left is the EBX walk.
VA_AT(h3maped, 0x004bb74b, 0x2c8)
VA(0x005b4b20, 0x5cb)
MAC_ADDRESS(0x256014, 0x580) // anchor-callee 0x5b4960, 0x5b5440; thiscall, ret 4
void TRmgTerrainPainter::_placeTile(const TTilePoint& point)
{
    s32 frame = _pickFullTile(point, m_paintTerrain);
    setTile(point, TRmgTerrainTile(m_paintTerrain, frame));

    if (m_otherTerrainPoints.find(point) != m_otherTerrainPoints.end())
        m_otherTerrainPoints.erase(point);

    if (g_rmgTerrainRules[m_paintTerrain]->m_allowsSeparatedNeighbours) {
        if (point.y() > 0) {
            TTilePoint nearby(point.x(), point.y() - 1);
            if (m_repairPoints.find(nearby) != m_repairPoints.end()
                && !isInvalidHoriz(nearby)) {
                m_repairPoints.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.y() < getHeight() - 1) {
            TTilePoint nearby(point.x(), point.y() + 1);
            if (m_repairPoints.find(nearby) != m_repairPoints.end()
                && !isInvalidHoriz(nearby)) {
                m_repairPoints.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.x() > 0) {
            TTilePoint nearby(point.x() - 1, point.y());
            if (m_repairPoints.find(nearby) != m_repairPoints.end()
                && !isInvalidVert(nearby)) {
                m_repairPoints.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
        if (point.x() < getWidth() - 1) {
            TTilePoint nearby(point.x() + 1, point.y());
            if (m_repairPoints.find(nearby) != m_repairPoints.end()
                && !isInvalidVert(nearby)) {
                m_repairPoints.erase(nearby);
                _validTilePlaced(nearby);
            }
        }
    } else {
        bool neighbourExists[TILE_DIR_COUNT];
        computeAdjacentDirs(this, point, neighbourExists);
        for (u32 direction = 0; direction < TILE_DIR_COUNT; ++direction) {
            if (!neighbourExists[direction])
                continue;
            TTilePoint nearby = TPoint<int>(static_cast<int>(point.m_x), static_cast<int>(point.m_y)) + akAdjOffset[direction];
            if (isPaintTerrain(nearby))
                if (m_repairPoints.find(nearby) != m_repairPoints.end()) {
                    if (!isInvalid(nearby)) {
                        m_repairPoints.erase(nearby);
                        _validTilePlaced(nearby);
                    }
                } else if (isInvalid(nearby))
                    m_repairPoints.insert(nearby);
        }
    }
    if (isInvalid(point))
        m_repairPoints.insert(point);
    else
        _validTilePlaced(point);
}

VA(0x005b50f0, 0x34e)
MAC_ADDRESS(0x2565ac, 0x638) // anchor-callee 0x5b4c72, 0x5b50dd; thiscall, ret 4
void TRmgTerrainPainter::_validTilePlaced(const TTilePoint& point)
{
    if (point.y() > 0
        && getTerrain(TTilePoint(point.x(), point.y() - 1)) != m_paintTerrain) {
        m_otherTerrainPoints.insert(TTilePoint(point.x(), point.y() - 1));
    } else if (point.y() < getHeight() - 1
        && getTerrain(TTilePoint(point.x(), point.y() + 1)) != m_paintTerrain) {
        m_otherTerrainPoints.insert(TTilePoint(point.x(), point.y() + 1));
    }
    if (point.x() > 0
        && getTerrain(TTilePoint(point.x() - 1, point.y())) != m_paintTerrain) {
        m_otherTerrainPoints.insert(TTilePoint(point.x() - 1, point.y()));
    } else if (point.x() < getWidth() - 1
        && getTerrain(TTilePoint(point.x() + 1, point.y())) != m_paintTerrain) {
        m_otherTerrainPoints.insert(TTilePoint(point.x() + 1, point.y()));
    }
    if (point.x() > 0 && point.y() > 0) {
        TTilePoint nearby(point.x() - 1, point.y() - 1);
        s32 terrain = getTerrain(nearby);
        if (terrain != m_paintTerrain
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() < getWidth() - 1 && point.y() > 0) {
        TTilePoint nearby(point.x() + 1, point.y() - 1);
        s32 terrain = getTerrain(nearby);
        if (terrain != m_paintTerrain
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() > 0 && point.y() < getHeight() - 1) {
        TTilePoint nearby(point.x() - 1, point.y() + 1);
        s32 terrain = getTerrain(nearby);
        if (terrain != m_paintTerrain
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
    if (point.x() < getWidth() - 1 && point.y() < getHeight() - 1) {
        TTilePoint nearby(point.x() + 1, point.y() + 1);
        s32 terrain = getTerrain(nearby);
        if (terrain != m_paintTerrain
            && !g_rmgTerrainRules[terrain]->m_allowsSeparatedNeighbours)
            m_otherTerrainPoints.insert(nearby);
    }
}

// Own-terrain checks share the predicates used with the selected paint
// terrain. Retail retains the nested predicate in the horizontal check and expands
// the vertical check at the four adjacent-row/column probes.
inline bool TRmgTerrainPainter::isInvalidHoriz(const TTilePoint& point)
{
    return wouldBeInvalidHoriz(point, getTerrain(point));
}

inline bool TRmgTerrainPainter::isInvalidVert(const TTilePoint& point)
{
    return wouldBeInvalidVert(point, getTerrain(point));
}

// The repeated repair predicate has no Dreamcast counterpart. Loki's
// isInvalid combines the two gap checks; the editor likewise sends both
// successes to one byte-return block. This matches all 79 editor bytes and
// the game's _placeTile expansion; separate guards or an else-if chain do
// not.
// Keep the separation helper's byte result as the direct final return:
// booleanizing it changed the exact destructor comparisons in prior probes.
MAC_ADDRESS(0x2588c4, 0x1a0)
inline bool TRmgTerrainPainter::isInvalid(const TTilePoint& point)
{
    if (isInvalidHoriz(point) || isInvalidVert(point))
        return true;
    if (g_rmgTerrainRules[getTerrain(point)]->m_allowsSeparatedNeighbours)
        return false;
    return hasMultipleAdjSimilarSpans(point);
}

// Repair a one-cell terrain gap, then merge all but the largest remaining
// gap in the neighbour ring. Cardinal directions have weight two and
// diagonals weight one. The worklist at 0x5b72f0 passes its first primary
// point to this method; PaintPoint consumes the resulting repairs.
// Separate paint statements let the preceding predicate temporaries expire:
// retail reuses EBP-0x10 at +0x32 and +0xbd. Canonical dimension and
// paint-terrain accessors keep every cache read through getPackedCell;
// returning the configured terrain by const reference refers to the painter
// member, not a temporary. Retain the coordinate construction supported by
// _placeTile's separate retail evidence (retail retains copied x at +0x5bb).
// The neighbour-ring scan uses an explicit while(1) header and a word-sized
// diagonal local: retail +0x4de has a single advance/test header and +0x511
// copies the full direction before masking its low bit. Retail +0x52d leaves
// both loops directly, so the multi-level exit remains; a top-tested
// for(;;), header label, do(1), assignment-condition while, compound inner
// condition, break plus an outer equality test, a bottom-tested outer cycle
// or a cycle-complete result all rotate the exit or change the loop CFG.
// The repaint loop tests the selected gap's end in its condition, as Loki
// does and Mac 0x2570d0 reloads it; a separately named end extends its
// lifetime and changes the editor's loop allocation. The editor body is
// exact.
// Game residual: an ESI/EDI permutation of the painter/point roles; frame,
// scalar copies and all 46 calls agree. Query-result widths, owned scalar
// results, shared gap counters or indices, workspace lifetimes, gap-record
// construction/compaction, positive guards, byte choice locals, explicit
// helper edge returns and named coordinate-value origins do not resolve it.
VA_AT(h3maped, 0x004bbd01, 0x2cb)
VA(0x005b5440, 0x628)
MAC_ADDRESS(0x256be4, 0x630) // anchor-callee 0x5b7358; thiscall, ret 4; retail-only
void TRmgTerrainPainter::_validateTile(const TTilePoint& point)
{
    if (isInvalidVert(point)) {
        if (!isInvalid(TTilePoint(point.m_x, point.m_y - 1)) &&
            (isInvalid(TTilePoint(point.m_x, point.m_y + 1)) ||
             (wouldBeInvalidHoriz(TTilePoint(point.m_x, point.m_y - 1),
                              getPaintTerrain()) &&
              !wouldBeInvalidHoriz(TTilePoint(point.m_x, point.m_y + 1),
                               getPaintTerrain()))))
            _placeTile(TTilePoint(point.m_x, point.m_y + 1));
        else
            _placeTile(TTilePoint(point.m_x, point.m_y - 1));
    }
    if (isInvalidHoriz(point)) {
        if (!isInvalid(TTilePoint(point.m_x - 1, point.m_y)) &&
            (isInvalid(TTilePoint(point.m_x + 1, point.m_y)) ||
             (wouldBeInvalidVert(TTilePoint(point.m_x - 1, point.m_y),
                            getPaintTerrain()) &&
              !wouldBeInvalidVert(TTilePoint(point.m_x + 1, point.m_y),
                             getPaintTerrain()))))
            _placeTile(TTilePoint(point.m_x + 1, point.m_y));
        else
            _placeTile(TTilePoint(point.m_x - 1, point.m_y));
    }

    if (!g_rmgTerrainRules[getPaintTerrain()]->m_allowsSeparatedNeighbours &&
        hasMultipleAdjSimilarSpans(point)) {
        b8 matches[TILE_DIR_COUNT];
        computeAdjacentSimilar(point, matches);
        TRmgTerrainGap gaps[TILE_DIR_COUNT / 2];
        u32 gapCount = 0;
        u32 first = 0;
        while (!matches[first])
            ++first;

        u32 direction = first;
        while (1) {
            direction = (direction + 1) % TILE_DIR_COUNT;
            if (direction == first)
                break;
            if (!matches[direction]) {
                u32 currentGap = gapCount++;
                gaps[currentGap].m_weight = 0;
                gaps[currentGap].m_start = direction;
                gaps[currentGap].m_length = 0;
                do {
                    u32 diagonal = direction & 1;
                    gaps[currentGap].m_weight += diagonal ? 1 : 2;
                    ++gaps[currentGap].m_length;
                    direction = (direction + 1) % TILE_DIR_COUNT;
                    if (direction == first)
                        goto gapsBuilt;
                } while (!matches[direction]);
            }
        }

    gapsBuilt:
        bool neighbourExists[TILE_DIR_COUNT];
        computeAdjacentDirs(this, point, neighbourExists);
        do {
            u32 smallest = 0;
            u32 smallestWeight = gaps[0].m_weight;
            u32 gap;
            for (gap = 1; gap < gapCount; ++gap) {
                if (gaps[gap].m_weight < smallestWeight) {
                    smallest = gap;
                    smallestWeight = gaps[gap].m_weight;
                }
            }
            for (direction = gaps[smallest].m_start;
                 direction != (gaps[smallest].m_start + gaps[smallest].m_length)
                     % TILE_DIR_COUNT;
                 direction = (direction + 1) % TILE_DIR_COUNT) {
                if (neighbourExists[direction])
                    _placeTile(TPoint<int>(point) + akAdjOffset[direction]);
            }
            --gapCount;
            for (gap = smallest; gap < gapCount; ++gap)
                gaps[gap] = gaps[gap + 1];
        } while (gapCount > 1);
    }
}

// Each cell counts its boundaries toward the neighbours that follow it
// in scan order (E, SE, S and SW), so every boundary is counted once.
// North is up; C counts its boundary with each o.
//   . . .
//   . C o
//   o o o
// Point value accessors and the final buffer index directly in the condition
// recover the editor's row arithmetic. Loki likewise has no separate index
// local there; the shared source matches all 1495 editor and 2215 game bytes.
VA(0x005b5a70, 0x8a7)
MAC_ADDRESS(0x257214, 0xd54)
void TRmgTerrainPainter::_processTransitions()
{
    std::vector<b8> edgeCounts(getWidth() * getHeight());
    TTilePoint point;

    for (point.y(0); point.y() < getHeight() - 1; point.y(point.y() + 1)) {
        s32 terrain = getTerrain(TTilePoint(0, point.y()));

        if (getTerrain(TTilePoint(1, point.y())) != terrain) {
            ++edgeCounts[point.y() * getWidth()];
            ++edgeCounts[point.y() * getWidth() + 1];
        }
        if (getTerrain(TTilePoint(1, point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * getWidth()];
            ++edgeCounts[(point.y() + 1) * getWidth() + 1];
        }
        if (getTerrain(TTilePoint(0, point.y() + 1)) != terrain) {
            ++edgeCounts[point.y() * getWidth()];
            ++edgeCounts[(point.y() + 1) * getWidth()];
        }

        for (point.x(1); point.x() < getWidth() - 1; point.x(point.x() + 1)) {
            terrain = getTerrain(point);

            TTilePoint east(point.x() + 1, point.y());
            if (getTerrain(east) != terrain) {
                ++edgeCounts[point.y() * getWidth() + point.x()];
                ++edgeCounts[point.y() * getWidth() + point.x() + 1];
            }
            TTilePoint southEast(point.x() + 1, point.y() + 1);
            if (getTerrain(southEast) != terrain) {
                ++edgeCounts[point.y() * getWidth() + point.x()];
                ++edgeCounts[(point.y() + 1) * getWidth() + point.x() + 1];
            }
            TTilePoint south(point.x(), point.y() + 1);
            if (getTerrain(south) != terrain) {
                ++edgeCounts[point.y() * getWidth() + point.x()];
                ++edgeCounts[(point.y() + 1) * getWidth() + point.x()];
            }
            TTilePoint southWest(point.x() - 1, point.y() + 1);
            if (getTerrain(southWest) != terrain) {
                ++edgeCounts[point.y() * getWidth() + point.x()];
                ++edgeCounts[(point.y() + 1) * getWidth() + point.x() - 1];
            }
        }

        terrain = getTerrain(point);
        TTilePoint south(point.x(), point.y() + 1);
        if (getTerrain(south) != terrain) {
            ++edgeCounts[point.y() * getWidth() + point.x()];
            ++edgeCounts[(point.y() + 1) * getWidth() + point.x()];
        }
        TTilePoint southWest(point.x() - 1, point.y() + 1);
        if (getTerrain(southWest) != terrain) {
            ++edgeCounts[point.y() * getWidth() + point.x()];
            ++edgeCounts[(point.y() + 1) * getWidth() + point.x() - 1];
        }
    }

    for (point.x(0); point.x() < getWidth() - 1; point.x(point.x() + 1)) {
        s32 terrain = getTerrain(point);
        TTilePoint east(point.x() + 1, point.y());
        if (getTerrain(east) != terrain) {
            ++edgeCounts[point.y() * getWidth() + point.x()];
            ++edgeCounts[point.y() * getWidth() + point.x() + 1];
        }
    }

    for (point.y(0); point.y() < getHeight(); point.y(point.y() + 1)) {
        for (point.x(0); point.x() < getWidth(); point.x(point.x() + 1)) {
            if (edgeCounts[point.y() * getWidth() + point.x()] > 0) {
                s32 neighbours[TILE_DIR_COUNT];
                getTransitions(point, neighbours);

                s32 transition;
                TRmgTerrainFlip flip;
                transition = computeGroundShape(neighbours, &flip);
                if (transition == SHAPE_N_W_BLEND) {
                    if (isOutsideDiag(point, flip))
                        transition = SHAPE_N_W_DIAG_BLEND;
                } else if (transition == SHAPE_N_W_HARD) {
                    if (isOutsideDiag(point, flip))
                        transition = SHAPE_N_W_DIAG_HARD;
                } else if (transition == SHAPE_SE_BLEND) {
                    if (isInsideDiag(point, flip))
                        transition = SHAPE_SE_DIAG_BLEND;
                } else if (transition == SHAPE_SE_HARD) {
                    if (isInsideDiag(point, flip))
                        transition = SHAPE_SE_DIAG_HARD;
                }

                TRmgTerrainTile tile = getTile(point);

                s32 newFrame;
                if (transition) {
                    newFrame = g_rmgTerrainRules[tile.m_terrain]
                        ->pickTransitionTile(
                            transition, flip, flip, tile.m_frame);
                } else {
                    newFrame = _pickFullTile(point, tile.m_terrain, tile.m_frame);
                }

                if (tile.m_frame != newFrame || tile.m_flipX != flip.m_flipX
                    || tile.m_flipY != flip.m_flipY) {
                    tile.m_flipX = flip.m_flipX;
                    tile.m_flipY = flip.m_flipY;
                    tile.m_frame = newFrame;
                    setTile(point, tile);
                }
            } else {
                TRmgTerrainTile tile = getTile(point);

                s32 newFrame = _pickFullTile(point, tile.m_terrain, tile.m_frame);
                if (tile.m_frame != newFrame || tile.m_flipX || tile.m_flipY) {
                    tile.m_frame = newFrame;
                    tile.m_flipX = false;
                    tile.m_flipY = false;
                    setTile(point, tile);
                }
            }
        }
    }
}

// The cell's tile as the packed cache holds it. h3maped keeps it out of line
// right after _processTransitions (0x4bc5a3, the tile returned through a hidden
// pointer), its only caller; the game expands it. Role-derived name.
// h3maped 0x4bc5a3 reads the cell word once and extracts the four slices
// into the returned tile here; Mac 0x257d14..0x257d5c builds the same
// temporary in terrain, frame, flip order (converting each flip to bool)
// before copying it to _processTransitions' local. A cell-level tile accessor
// (a project spelling) is vetoed by the editor's /O1 limit (18/12); with the
// field reads both images are exact.
VA_AT(h3maped, 0x004bc5a3, 0x4d)
TRmgTerrainTile TRmgTerrainPainter::getTile(const TTilePoint& point)
{
    TRmgPackedTerrainCell* cell = getPackedCell(point);
    TRmgTerrainTile tile;
    tile.m_terrain = cell->m_terrain;
    tile.m_frame = cell->m_frame;
    tile.m_flipX = cell->m_flipX;
    tile.m_flipY = cell->m_flipY;
    return tile;
}

VA(0x005b6320, 0x107)
MAC_ADDRESS(0x25803c, 0x160)
bool TRmgTerrainPainter::wouldBeInvalidHoriz(
    const TTilePoint& point, s32 terrain)
{
    return point.m_x > 0 && point.m_x < getWidth() - 1
        && getTerrain(TTilePoint(point.x() - 1, point.y())) != terrain
        && getTerrain(TTilePoint(point.x() + 1, point.y())) != terrain;
}

VA(0x005b6430, 0x106)
MAC_ADDRESS(0x25819c, 0x160)
bool TRmgTerrainPainter::wouldBeInvalidVert(
    const TTilePoint& point, s32 terrain)
{
    return point.m_y > 0 && point.m_y < getHeight() - 1
        && getTerrain(TTilePoint(point.x(), point.y() - 1)) != terrain
        && getTerrain(TTilePoint(point.x(), point.y() + 1)) != terrain;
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
// (Two corner points feeding the diagonals and one reused cardinal point
// moved through its setters had reproduced all 714 bytes, but that shape
// was chosen for its inline-budget and stack-home effects, and Mac's
// separate temporaries contradict it.)
VA(0x005b6540, 0x2ca)
MAC_ADDRESS(0x2582fc, 0x4f8) // anchor-callee 0x5b58f8, 0x5b681e; retail-only
void TRmgTerrainPainter::computeAdjacentSimilar(
    const TTilePoint& point, b8* matches)
{
    s32 terrain = getTerrain(point);
    u32 north = point.m_y > 0 ? point.m_y - 1 : point.m_y;
    u32 south = point.m_y < m_size.m_y - 1 ? point.m_y + 1 : point.m_y;
    u32 west = point.m_x > 0 ? point.m_x - 1 : point.m_x;
    u32 east = point.m_x < m_size.m_x - 1 ? point.m_x + 1 : point.m_x;
    matches[TILE_DIR_NORTH] = getTerrain(TTilePoint(point.m_x, north)) == terrain;
    matches[TILE_DIR_SOUTH] = getTerrain(TTilePoint(point.m_x, south)) == terrain;
    matches[TILE_DIR_WEST] = getTerrain(TTilePoint(west, point.m_y)) == terrain;
    matches[TILE_DIR_EAST] = getTerrain(TTilePoint(east, point.m_y)) == terrain;
    matches[TILE_DIR_NORTHWEST] =
        (matches[TILE_DIR_NORTH] || matches[TILE_DIR_WEST])
        && getTerrain(TTilePoint(west, north)) == terrain;
    matches[TILE_DIR_NORTHEAST] =
        (matches[TILE_DIR_NORTH] || matches[TILE_DIR_EAST])
        && getTerrain(TTilePoint(east, north)) == terrain;
    matches[TILE_DIR_SOUTHWEST] =
        (matches[TILE_DIR_SOUTH] || matches[TILE_DIR_WEST])
        && getTerrain(TTilePoint(west, south)) == terrain;
    matches[TILE_DIR_SOUTHEAST] =
        (matches[TILE_DIR_SOUTH] || matches[TILE_DIR_EAST])
        && getTerrain(TTilePoint(east, south)) == terrain;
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
bool TRmgTerrainPainter::hasMultipleAdjSimilarSpans(const TTilePoint& point)
{
    b8 matches[TILE_DIR_COUNT];
    computeAdjacentSimilar(point, matches);
    u32 first = 0;
    u32 direction;
    while (matches[first]) {
        first = (first + 1) % TILE_DIR_COUNT;
        if (first == 0)
            return false;
    }
    direction = first;
    do {
        direction = (direction + 1) % TILE_DIR_COUNT;
        if (direction == first)
            return false;
    } while (!matches[direction]);
    do {
        direction = (direction + 1) % TILE_DIR_COUNT;
        if (direction == first)
            return false;
    } while (matches[direction]);
    do {
        if (matches[direction])
            return true;
        direction = (direction + 1) % TILE_DIR_COUNT;
    } while (direction != first);
    return false;
}

VA(0x005b68a0, 0x2ff)
MAC_ADDRESS(0x258aa0, 0x478)
void TRmgTerrainPainter::getTransitions(
    const TTilePoint& point, s32* neighbours)
{
    s32 terrain = getTerrain(point);
    u32 north = point.m_y > 0 ? point.m_y - 1 : point.m_y;
    u32 south = point.m_y < m_size.m_y - 1 ? point.m_y + 1 : point.m_y;
    u32 west = point.m_x > 0 ? point.m_x - 1 : point.m_x;
    u32 east = point.m_x < m_size.m_x - 1 ? point.m_x + 1 : point.m_x;

    neighbours[TILE_DIR_NORTH] = getTransType(
        terrain, getTerrain(TTilePoint(point.m_x, north)));
    neighbours[TILE_DIR_SOUTH] = getTransType(
        terrain, getTerrain(TTilePoint(point.m_x, south)));
    neighbours[TILE_DIR_WEST] = getTransType(
        terrain, getTerrain(TTilePoint(west, point.m_y)));
    neighbours[TILE_DIR_EAST] = getTransType(
        terrain, getTerrain(TTilePoint(east, point.m_y)));
    neighbours[TILE_DIR_NORTHWEST] = getTransType(
        terrain, getTerrain(TTilePoint(west, north)));
    neighbours[TILE_DIR_NORTHEAST] = getTransType(
        terrain, getTerrain(TTilePoint(east, north)));
    neighbours[TILE_DIR_SOUTHWEST] = getTransType(
        terrain, getTerrain(TTilePoint(west, south)));
    neighbours[TILE_DIR_SOUTHEAST] = getTransType(
        terrain, getTerrain(TTilePoint(east, south)));
}

// An outer corner lies on a 45-degree edge when either diagonal beside it
// (NE or SW of the canonical NW corner) has the cell's own terrain.
// North is up; C is the cell, e an edge, o a probe, ? not tested.
//   ? e o
//   e C ?
//   o ? ?
// h3maped residual (97%): only the table stores differ; retail copies the
// guard's 1 into ECX/EDX, VC6 stores EBX directly. Reading flip before
// getTerrain (pair or index first) gives retail's stores but swaps the
// terrain and zero-temporary parameter homes; Mac reads flip after it.
// Const, flat or unbraced tables, +1 spellings, by-value or assigning
// TPoint constructors, index spellings and return forms change nothing.
// Also measured (2026-12-06): an index local is flat; the index (88.46) or
// the pair (86.53) read ahead of getTerrain, and the first probe built
// through the setters (91.57), are lower.
VA(0x005b6ba0, 0x24c)
MAC_ADDRESS(0x258f18, 0x360)
VA_AT(h3maped, 0x004bcb91, 0x1b1)
bool TRmgTerrainPainter::isOutsideDiag(
    const TTilePoint& point, const TRmgTerrainFlip& flip)
{
    // Retail construction guard byte 0x6a52a0 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a52a0, firstDiagonalOffsetsGuard, firstDiagonalOffsets)

    // The guarded initializer registers atexit(0x5b6df0), this table's empty
    // cleanup, placed right after this function.
    VA_COMPGEN(0x005b6df0, 0x1, STATIC_DTOR, firstDiagonalOffsets)
    VA_COMPGEN_AT(h3maped, 0x004bcd42, 0x1, STATIC_DTOR, firstDiagonalOffsets)
    DATA(0x006A5260)
    static TPoint<int> firstDiagonalOffsets[4][2] = {
        { TPoint<int>(-1, 1), TPoint<int>(1, -1) },
        { TPoint<int>(1, 1), TPoint<int>(-1, -1) },
        { TPoint<int>(-1, -1), TPoint<int>(1, 1) },
        { TPoint<int>(1, -1), TPoint<int>(-1, 1) }
    };
    s32 terrain = getTerrain(point);
    const TPoint<int>* pair = firstDiagonalOffsets[(flip.m_flipY << 1) | flip.m_flipX];
    TTilePoint nearby(
        clampToRange(
            0, static_cast<s32>(point.x()) + pair[0].x(), static_cast<s32>(getWidth()) - 1),
        clampToRange(
            0, static_cast<s32>(point.y()) + pair[0].y(), static_cast<s32>(getHeight()) - 1));
    if (getTerrain(nearby) == terrain)
        return true;
    nearby.x(clampToRange(
        0, static_cast<s32>(point.x()) + pair[1].x(), static_cast<s32>(getWidth()) - 1));
    nearby.y(clampToRange(
        0, static_cast<s32>(point.y()) + pair[1].y(), static_cast<s32>(getHeight()) - 1));
    return getTerrain(nearby) == terrain;
}

// An inner corner lies on a 45-degree edge when the cell two steps along
// either side (E or S of the canonical SE corner) has another terrain.
// North is up; C is the cell, e its edge, . none, o a probe, ? not tested.
//   C . o
//   . e ?
//   o ? ?
VA(0x005b6e00, 0x1b3)
MAC_ADDRESS(0x259278, 0x288)
bool TRmgTerrainPainter::isInsideDiag(
    const TTilePoint& point, const TRmgTerrainFlip& flip)
{
    // Retail construction guard byte 0x6a3d64 (tested and set in this body).
    DATA_COMPGEN_GUARD(0x006a3d64, secondDiagonalOffsetsGuard, secondDiagonalOffsets)

    // atexit(0x5b6fc0): the table's empty cleanup, right after this function.
    VA_COMPGEN(0x005b6fc0, 0x1, STATIC_DTOR, secondDiagonalOffsets)
    DATA(0x006A3D68)
    static TPoint<int> secondDiagonalOffsets[4] = {
        TPoint<int>(2, 2), TPoint<int>(-2, 2), TPoint<int>(2, -2), TPoint<int>(-2, -2)
    };
    s32 terrain = getTerrain(point);
    const TPoint<int>& offset = secondDiagonalOffsets[(flip.m_flipY << 1) | flip.m_flipX];
    TTilePoint nearby(
        clampToRange(0, static_cast<s32>(point.x()) + offset.x(), static_cast<s32>(getWidth()) - 1), point.y());
    if (getTerrain(nearby) != terrain)
        return true;
    nearby.x(point.x());
    s32 maximum = static_cast<s32>(getHeight()) - 1;
    s32 y = static_cast<s32>(point.y()) + offset.y();
    nearby.y(clampToRange(0, y, maximum));
    return getPackedCell(nearby)->m_terrain != terrain;
}

// Loki's _computeEffectiveFrequency reads each neighbour as
// getCell(x - 1, y) and so on: the neighbour point is constructed from its
// coordinates, which makes h3maped 0x4bce6d exact (the game is exact
// either way); a copy of the point with one coordinate reset spills the
// other coordinate early in the editor.
VA(0x005b6fd0, 0x271)
MAC_ADDRESS(0x259500, 0x444)
VA_AT(h3maped, 0x004bce6d, 0x156)
s32 TRmgTerrainPainter::getTransitionStrength(
    const TTilePoint& point, s32 terrain)
{
    u32 strength = m_transitionStrength;
    TTerrainTypeTraits* rule = g_rmgTerrainRules[terrain];
    if (point.x() > 0) {
        TTilePoint nearby(point.x() - 1, point.y());
        if (getTerrain(nearby) == terrain
            && rule->isTileSpecial(getFrame(nearby)))
            strength >>= 1;
    }
    if (point.y() > 0) {
        TTilePoint nearby(point.x(), point.y() - 1);
        if (getTerrain(nearby) == terrain
            && rule->isTileSpecial(getFrame(nearby)))
            strength >>= 1;
    }
    if (point.x() < getWidth() - 1) {
        TTilePoint nearby(point.x() + 1, point.y());
        if (getTerrain(nearby) == terrain
            && rule->isTileSpecial(getFrame(nearby)))
            strength >>= 1;
    }
    if (point.y() < getHeight() - 1) {
        TTilePoint nearby(point.x(), point.y() + 1);
        if (getTerrain(nearby) == terrain
            && rule->isTileSpecial(getFrame(nearby)))
            strength >>= 1;
    }
    return strength;
}

// A base frame for one cell: strength first, then the selected rule's
// virtual receiver. Loki's TerrainPlacement.cpp has the same pair after
// _computeEffectiveFrequency: _pickFullTile(x, y, terrain) for a fresh
// tile and _pickFullTile(x, y, terrain, requestedTileNum) to keep one.
// h3maped keeps the fresh-tile form out of line (0x4bcfc3, called by
// paintRectangle and _placeTile) and expands the other in _processTransitions.
MAC_ADDRESS(0x259944, 0x54)
VA_AT(h3maped, 0x004bcfc3, 0x22)
s32 TRmgTerrainPainter::_pickFullTile(const TTilePoint& point, s32 terrain)
{
    s32 strength = getTransitionStrength(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, RMG_NO_TERRAIN_FRAME);
}

MAC_ADDRESS(0x259998, 0x60)
s32 TRmgTerrainPainter::_pickFullTile(
    const TTilePoint& point, s32 terrain, s32 oldFrame)
{
    s32 strength = getTransitionStrength(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, oldFrame);
}

// The same primary/secondary worklist appears in the brush's terrain change
// and destructor. Preserve one ordinary completion helper and the canonical
// set erase(key); its distance walk expands only at the change site.
MAC_ADDRESS(0x257f68, 0xd4)
void TRmgTerrainPainter::finish()
{
    do {
        while (m_repairPoints.size()) {
            TTilePoint point = *m_repairPoints.begin();
            _validateTile(point);
        }
        while (m_otherTerrainPoints.size()) {
            TTilePoint point = *m_otherTerrainPoints.begin();
            m_otherTerrainPoints.erase(point);
            if (isInvalid(point))
                _placeTile(point);
        }
    } while (m_repairPoints.size());
    _processTransitions();
}

// Returns the terrain that was being painted. The brush wrapper discards
// it, and retail's brush body has no trace of the load, so the return is
// provisional; what it does prove is this body's inline cost. At cost 43
// (finish plus two stores) the wrapper gives finish 957 units and the
// erase(key) body 234, so the tagged four-argument _Distance expands where
// retail calls it. Any byte-neutral cost from 53 up (this form is
// 54; copying both parameters into locals is 53; const-reference
// parameters reach only 47) puts the erase body at 230 and the wrapper's
// tagged callee at 44 < 45, which restores retail's call. finish itself
// is rigid: size()/empty()/!= 0/> 0/this-> spellings all cost 169 and one
// object, set aliases cost 171 and change bytes, direct-initialized or
// iterator-local copies drop its body-saved flag, and moving
// _processTransitions() into both callers lowers the brush destructor.
MAC_ADDRESS(0x255ea4, 0x4c)
s32 TRmgTerrainPainter::changeTerrain(s32 terrain, s32 strength)
{
    s32 previous = m_paintTerrain;
    finish();
    m_paintTerrain = terrain;
    m_transitionStrength = strength;
    return previous;
}

VA_AT(h3maped, 0x004bcfe5, 0x10)
void TTerrainPlacementOp::repaintMap(TAbstractMap* map, u32 specialTileFrequency)
{
    TRmgTerrainPainter::repaintMap(map, specialTileFrequency);
}

VA(0x005b7250, 0x9a)
MAC_ADDRESS(0x2599f8, 0xac) // anchor-callee 0x54017e; allocation and throw RTTI
TTerrainPlacementOp::TTerrainPlacementOp(
    TTerrainPlacementOp::TAbstractMap* map, s32 terrain, s32 strength)
    : m_painter(new TRmgTerrainPainter(map, terrain, strength))
{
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
void TTerrainPlacementOp::changeTerrain(s32 terrain, s32 strength)
{
    m_painter->changeTerrain(terrain, strength);
}

VA(0x005b7690, 0x1f)
MAC_ADDRESS(0x259cc0, 0x24) // anchor-callee 0x5401e9; four unsigned rectangle args
void TTerrainPlacementOp::paintRectangle(
    u32 x, u32 y,
    u32 rectangleWidth, u32 rectangleHeight)
{
    m_painter->paintRectangle(x, y, rectangleWidth, rectangleHeight);
}

// The brush constructor's allocation-failure unwind reaches the retained
// Dinkumware auto_ptr destructor. Its {owns, pointer} layout, pointee
// destructor call, and scalar delete exactly identify this specialization.
VA_COMPGEN(0x005b76d0, 0x20, IMPLICIT_DTOR, rmgTerrainPainter_auto_ptr)

VA(0x005b76f0, 0x209)
MAC_ADDRESS(0x259be4, 0xb8) // anchor-callee 0x5b76e0; retained painter destructor
TRmgTerrainPainter::~TRmgTerrainPainter()
{
    finish();
}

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

VA_COMPGEN(0x005b8020, 0x35, VECTOR_ERASE, TRmgPackedTerrainCell)

VA_COMPGEN(0x005b8060, 0x24, VECTOR_UFILL, unsigned_char)

// PaintPoint and TTerrainPlacementOp::changeTerrain retain this one-dword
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

// erase(key) in TTerrainPlacementOp::changeTerrain retains Dinkumware's
// public distance wrapper and its category-dispatched overload. The wrapper
// increments the caller's count directly; the unused tag argument accounts
// for the tagged body's missing self-store.
VA_COMPGEN(0x005b8c70, 0x2b, STD_DISTANCE, TPoint_unsigned_int)

VA_COMPGEN(0x005b8cd0, 0x28, STD_DISTANCE_TAGGED, TPoint_unsigned_int)
