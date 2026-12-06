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

// The terrain-type traits of the map editor's TerrainPlacement.cpp.
namespace {
class TTerrainTypeTraits {
public:
    b8 m_blendsWithOtherTerrain;
    // isInvalid and _validateTile consult this byte before joining
    // separated neighbour regions.
    b8 m_allowsSeparatedNeighbours;

    TTerrainTypeTraits(b8 blendsWithOtherTerrain = 0,
        b8 allowsSeparatedNeighbours = 0)
        : m_blendsWithOtherTerrain(blendsWithOtherTerrain),
          m_allowsSeparatedNeighbours(allowsSeparatedNeighbours) {}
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

class TNormalTerrainTypeTraits : public TTerrainTypeTraits {
public:
    // Its shape reader checks tileNum against _m_numTiles.
    struct TTileProps {
        ERmgTerrainShape m_transition;
        b8 m_special;
    };

    // The first frame and frame count of one shape's plain or special run of
    // _m_akTileProps.
    struct _TGroundShapeProps {
        s32 m_firstFrame;
        u32 m_numTiles;

        // The constructor clears each range before the body's scan.
        _TGroundShapeProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    s32 m_specialFrameChance;                 // percentage at full strength
    u32 _m_numTiles;
    const TTileProps* _m_akTileProps;
    _TGroundShapeProps m_ranges[RMG_TERRAIN_SHAPE_COUNT][2]; // [shape][special]

    TNormalTerrainTypeTraits(b8 blendsWithOtherTerrain,
        b8 allowsSeparatedNeighbours, s32 specialFrameChance,
        u32 entryCount, const TTileProps* entries);

    // Implicit destruction shares the base's cleanup.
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
    s32 _getGroundShape(s32 frame) const { return _m_akTileProps[frame].m_transition; }
};

class TRockTraits : public TTerrainTypeTraits {
public:
    // The first frame and frame count of one shape/flip subset of
    // _s_akTileProps.
    struct _TTileSubsetProps {
        s32 m_firstFrame;
        u32 m_numTiles;

        _TTileSubsetProps() : m_firstFrame(0), m_numTiles(0) {}
    };

    // The constructor builds 116 first/count pairs from the fixed
    // table; both pickers read them through getSubsetProps, the
    // constructor indexes the array itself.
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

    static const TRmgTerrainTransitionEntry _s_akTileProps[RMG_FIXED_TRANSITION_FRAME_COUNT];

private:
    // Private, and its type a class.
    static const _TGroundShapeMap _s_kGroundShapeMap;
};
} // namespace

extern TTerrainTypeTraits* const g_rmgTerrainRules[];

b8 TRockTraits::isTileSpecial(s32) { return 0; }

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

// Tests whether the special base-frame range is nonempty.
b8 TNormalTerrainTypeTraits::hasSpecialTiles()
{
    return 0 < m_ranges[SHAPE_FILL][1].m_numTiles;
}

TTerrainTypeTraits::~TTerrainTypeTraits()
{
}

b8 TNormalTerrainTypeTraits::isTileSpecial(s32 frame)
{
    return _m_akTileProps[frame].m_special;
}

// Each source entry is two dwords.
s32 TNormalTerrainTypeTraits::getTileGroundShape(s32 frame)
{
    return _m_akTileProps[frame].m_transition;
}

// The base-frame selector keeps an old frame that is already a full tile.
// Otherwise it picks the special range with the rule's strength-scaled
// percentage, falling back to the plain range, then chooses uniformly within
// that range.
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

const TRockTraits::_TGroundShapeMap TRockTraits::_s_kGroundShapeMap;

TRockTraits::TRockTraits()
{
}

b8 TRockTraits::hasSpecialTiles()
{
    return 0;
}

s32 TRockTraits::getTileGroundShape(s32 frame)
{
    return _s_akTileProps[frame].m_transition;
}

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

// The frame tables and rules are defined here.
//
// Rock's fixed frames, as {shape, flipX, flipY}. The flips are drawn into the
// art, so each reflection has its own frames and no sprite flip.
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

static const TNormalTerrainTypeTraits::TTileProps g_rmgSandPatternEntries[24] = {
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false}, {SHAPE_FILL, false},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
    {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true}, {SHAPE_FILL, true},
};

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

// The ten traits objects live in the anonymous namespace with their classes.
namespace {
TNormalTerrainTypeTraits kDirtTraits(1, 1, 50, 46, g_rmgDirtPatternEntries);

TNormalTerrainTypeTraits kSandTraits(0, 1, 70, 24, g_rmgSandPatternEntries);

TNormalTerrainTypeTraits kGrassTraits(1, 1, 50, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kSnowTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kSwampTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kRoughTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kSubterraneanTraits(1, 1, 60, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kLavaTraits(1, 1, 80, 79, g_rmgLandPatternEntries);

TNormalTerrainTypeTraits kWaterTraits(0, 0, 0, 33, g_rmgWaterPatternEntries);

TRockTraits kRockTraits;
} // namespace

TTerrainTypeTraits* const g_rmgTerrainRules[kNumTerrainTypes] = {
    &kDirtTraits, &kSandTraits, &kGrassTraits, &kSnowTraits,
    &kSwampTraits, &kRoughTraits, &kSubterraneanTraits,
    &kLavaTraits, &kWaterTraits, &kRockTraits
};

// Four reflections of the eight neighbour slots. Neighbour direction order
// for each (flipX, flipY) reflection. A pattern's direction d reads neighbour
// order[d]. North is up; each grid puts order[d] at d.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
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

static TRmgTerrainFlip makeTerrainFlip(bool x, bool y)
{
    return TRmgTerrainFlip(x, y);
}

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
// frames gets a newly chosen base frame.
void TRmgTerrainPainter::repaintMap(TTerrainPlacementOp::TAbstractMap* map, u32 specialTileFrequency)
{
    TTilePoint size = map->getSize(TTilePoint());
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
// that already shows a special frame.
u32 TRmgTerrainPainter::computeEffectiveFrequency(u32 specialTileFrequency,
    TTerrainPlacementOp::TAbstractMap* map, const TTilePoint& point, s32 terrain)
{
    TTilePoint size = map->getSize(TTilePoint());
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

// The same three-way answer from the same terrain traits.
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

s32 computeGroundShape(
    const s32* neighbours, TRmgTerrainFlip* flip)
{
    // atexit: the table's empty cleanup, right after this function.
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

TRmgTerrainPainter::TRmgTerrainPainter(
    TTerrainPlacementOp::TAbstractMap* newAdapter, s32 terrain, s32 strength)
    : m_adapter(newAdapter), m_paintTerrain(terrain), m_transitionStrength(strength)
{
    m_size = m_adapter->getSize(TTilePoint());
    m_packedCells.resize(getWidth() * getHeight(), TRmgPackedTerrainCell());
}

// Direct fields give the same body but a lighter lookup; the map editor
// is insensitive to it. This painter is not uniformly accessor-based.
TRmgPackedTerrainCell* TRmgTerrainPainter::getPackedCell(
    const TTilePoint& point)
{
    u32 index = point.y() * m_size.x() + point.x();
    if (!m_packedCells[index].m_initialized)
        initializePackedCell(point, index);
    return &m_packedCells[index];
}

// Its ordinary TU definition preserves _placeTile and both exact
// painter/brush destructors. It reads the cell's terrain slice directly.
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
inline void computeAdjacentDirs(
    const TRmgTerrainPainter* painter, const TTilePoint& point, bool (&available)[8])
{
    ::computeAdjacentDirs(painter->getWidth(), painter->getHeight(),
                          point.x(), point.y(), available);
}
} // namespace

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

// Own-terrain checks share the predicates used with the selected paint terrain.
inline bool TRmgTerrainPainter::isInvalidHoriz(const TTilePoint& point)
{
    return wouldBeInvalidHoriz(point, getTerrain(point));
}

inline bool TRmgTerrainPainter::isInvalidVert(const TTilePoint& point)
{
    return wouldBeInvalidVert(point, getTerrain(point));
}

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
// diagonals weight one. The worklist passes its first primary point to this
// method; PaintPoint consumes the resulting repairs. Separate paint
// statements let the preceding predicate temporaries expire. The
// neighbour-ring scan uses an explicit while(1) header and a word-sized
// diagonal local. The repaint loop tests the selected gap's end in its
// condition; a separately named end extends its lifetime and changes the
// editor's loop allocation. Query-result widths, owned scalar results,
// shared gap counters or indices, workspace lifetimes, gap-record
// construction/compaction, positive guards, byte choice locals, explicit
// helper edge returns and named coordinate-value origins do not resolve it.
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

// Each cell counts its boundaries toward the neighbours that follow it in
// scan order (E, SE, S and SW), so every boundary is counted once. North is
// up; C counts its boundary with each o.
//   . . .
//   . C o
//   o o o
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

bool TRmgTerrainPainter::wouldBeInvalidHoriz(
    const TTilePoint& point, s32 terrain)
{
    return point.m_x > 0 && point.m_x < getWidth() - 1
        && getTerrain(TTilePoint(point.x() - 1, point.y())) != terrain
        && getTerrain(TTilePoint(point.x() + 1, point.y())) != terrain;
}

bool TRmgTerrainPainter::wouldBeInvalidVert(
    const TTilePoint& point, s32 terrain)
{
    return point.m_y > 0 && point.m_y < getHeight() - 1
        && getTerrain(TTilePoint(point.x(), point.y() - 1)) != terrain
        && getTerrain(TTilePoint(point.x(), point.y() + 1)) != terrain;
}

// Cardinal neighbours use coordinates clamped to the map edge. A diagonal
// contributes only when at least one adjoining cardinal cell also matches.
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

// For example, North is up; # matches the centre C's terrain, . does not.
//   . # .
//   . C .
//   . # .
// This restores the editor's return-block order and keeps the game exact;
// removing the shared exit alone falls short in both.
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
// (NE or SW of the NW corner) has the cell's own terrain. North is up.
//   ? e o
//   e C ?
//   o ? ?
// Only the table stores differ.
bool TRmgTerrainPainter::isOutsideDiag(
    const TTilePoint& point, const TRmgTerrainFlip& flip)
{
    // The guarded initializer registers atexit, this table's empty cleanup,
    // placed right after this function.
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
// either side (E or S of the SE corner) has another terrain. North is up.
//   C . o
//   . e ?
//   o ? ?
bool TRmgTerrainPainter::isInsideDiag(
    const TTilePoint& point, const TRmgTerrainFlip& flip)
{
    // atexit: the table's empty cleanup, right after this function.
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

// A base frame for one cell: strength first, then the selected rule's virtual
// receiver.
s32 TRmgTerrainPainter::_pickFullTile(const TTilePoint& point, s32 terrain)
{
    s32 strength = getTransitionStrength(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, RMG_NO_TERRAIN_FRAME);
}

s32 TRmgTerrainPainter::_pickFullTile(
    const TTilePoint& point, s32 terrain, s32 oldFrame)
{
    s32 strength = getTransitionStrength(point, terrain);
    return g_rmgTerrainRules[terrain]->pickFullTile(strength, oldFrame);
}

// The same primary/secondary worklist appears in the brush's terrain change
// and destructor.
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
// it.
s32 TRmgTerrainPainter::changeTerrain(s32 terrain, s32 strength)
{
    s32 previous = m_paintTerrain;
    finish();
    m_paintTerrain = terrain;
    m_transitionStrength = strength;
    return previous;
}

void TTerrainPlacementOp::repaintMap(TAbstractMap* map, u32 specialTileFrequency)
{
    TRmgTerrainPainter::repaintMap(map, specialTileFrequency);
}

TTerrainPlacementOp::TTerrainPlacementOp(
    TTerrainPlacementOp::TAbstractMap* map, s32 terrain, s32 strength)
    : m_painter(new TRmgTerrainPainter(map, terrain, strength))
{
    if (!m_painter.get())
        throw TAllocationFailure();
}

TTerrainPlacementOp::~TTerrainPlacementOp()
{
}

void TTerrainPlacementOp::changeTerrain(s32 terrain, s32 strength)
{
    m_painter->changeTerrain(terrain, strength);
}

void TTerrainPlacementOp::paintRectangle(
    u32 x, u32 y,
    u32 rectangleWidth, u32 rectangleHeight)
{
    m_painter->paintRectangle(x, y, rectangleWidth, rectangleHeight);
}

// Its {owns, pointer} layout, pointee destructor call, and scalar delete
// exactly identify this specialization.

TRmgTerrainPainter::~TRmgTerrainPainter()
{
    finish();
}

// The terrain work set's insertion calls the admitted grid-point comparator
// and the node insertion. Both node insertion and initialization allocate
// 0x18-byte nodes and share nil. Existing set operations emit all three
// bodies. Initialization and node insertion match all 168/766 bytes. Node
// insertion's _Construct call shares the 15-byte two-dword copy with
// type_dialog_resource; both emitted bodies agree. Elides the lock's EH frame
// and changes the return tails.

// Public insert's predecessor test calls this node walk. The naturally
// emitted body matches all 179 bytes.

// All three share the point tree's nil sentinel. These ordinary Dinkumware
// bodies are naturally emitted by the existing set operations. All
// 289/1295/126 bytes match respectively.

// The coordinate comparator uses its getX/getY interface.

// The public wrappers above delegate to these raw-node searches.

// The wrapper increments the caller's count directly; the unused tag
// argument accounts for the tagged body's missing self-store.
