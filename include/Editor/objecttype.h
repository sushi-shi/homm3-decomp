// Object templates shared by map loading, the generator and the editor.
#ifndef HOMM3_OBJECTTYPE_H
#define HOMM3_OBJECTTYPE_H

#include <bitset>
#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Point.h"
#include "adventureobjecttype.h"
#include "terrainmask.h"
#include "objectmask.h"
#include "terrain_type.h"

// objects.txt begins with the number of object-template rows.
enum EObjectTypeTextIndex {
    OBJECT_TYPE_TEXT_COUNT = 0
};

// Before Shadow of Death, each kind of monolith had subtypes 0 through 2.
enum EMonolithSubtypeLimits {
    PRE_SOD_MONOLITH_SUBTYPE_COUNT = 3
};

class TRawIStream;
class TRawOStream;

// Its assertions name the generic category and end sentinel. Categories
// 1..5 follow the town, monster, hero, artifact and treasure palette
// commands.
enum TSlotCategory {
    eCategoryGeneric,
    eCategoryTown,
    eCategoryMonster,
    eCategoryHero,
    eCategoryArtifact,
    eCategoryTreasure,
    kNumSlotCategories
};

// The map editor's object palette slots: one per terrain but rock, the
// all-terrain slot and one per non-generic category, in the order of
// apObjectSlotTraits.
enum TObjectSlot {
    eSlotDirt,
    eSlotSand,
    eSlotGrass,
    eSlotSnow,
    eSlotSwamp,
    eSlotRough,
    eSlotSubterranean,
    eSlotLava,
    eSlotWater,
    eSlotAllTerrain,
    eSlotTowns,
    eSlotMonsters,
    eSlotHeroes,
    eSlotArtifacts,
    eSlotTreasures,
    kNumObjectSlots
};

// CObjectType copies the object template into the game's map format.
class TObjectType {
public:
    // One image's mask file, cached by image number.
    struct _TImageInfo {
        _TImageInfo();

        u32 _m_width;
        u32 _m_height;
        std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
        std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;
    };
    // The default object passes every cell and has no trigger. Loading
    // the image supplies its width and height.
    TObjectType();

    friend std::ostream& operator<<(std::ostream& os, const TObjectType& objectType);
    friend std::istream& operator>>(std::istream& is, TObjectType& objectType);
    friend TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType);
    friend TRawIStream& operator>>(TRawIStream& stream, TObjectType& objectType);
    friend struct std::less<TObjectType>;

private:
    static std::vector<_TImageInfo>& _getAImageInfo();

    // The editor reads the latter through getTerrainMask.
    u32 _m_imageNum;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8
    // The masks are 8-byte aligned here. The map editor's obstacle brush
    // compares whole objects with memcmp, so the gap must not hold leftover
    // bytes.
    u32 _m_maskAlignment = 0;
#endif
    std::bitset<OBJECT_MASK_CELLS> _m_passableMask;
    std::bitset<OBJECT_MASK_CELLS> _m_triggerMask;
    TTerrainMask _m_terrainMask;
    TTerrainMask _m_recommendedTerrainMask;
    TAdventureObjectType _m_type;
    i32 _m_extra;
    TSlotCategory _m_slotCategory;
    bool _m_bUnderlay;
    bool _m_bHasTrigger;
    TTilePoint _m_triggerLoc;

    u32 _m_width;
    u32 _m_height;
    std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
    std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;

public:
    // Index into the object sprite table.
    u32 getImageNum() const { return _m_imageNum; }
    const std::string& getImageName() const;
    // All four masks have the same bottom-right origin.
    bool getBCellPlaced(u32 x, u32 y) const
    {
        return _m_placedMask[_getBitPos(x, y)];
    }
    bool getBCellPassable(u32 x, u32 y) const
    {
        return _m_passableMask[_getBitPos(x, y)];
    }
    bool getBCellShadow(u32 x, u32 y) const
    {
        return _m_shadowMask[_getBitPos(x, y)];
    }
    bool getBCellTrigger(u32 x, u32 y) const
    {
        return _m_triggerMask[_getBitPos(x, y)];
    }
    const TTerrainMask& getTerrainMask() const
    {
        return _m_terrainMask;
    }
    const TTerrainMask& getRecommendedTerrainMask() const
    {
        return _m_recommendedTerrainMask;
    }
    i32 getType() const { return _m_type; }
    i32 getExtra() const { return _m_extra; }
    bool getBUnderlay() const { return _m_bUnderlay; }
    // CObjectType narrows each to a byte.
    u32 getWidth() const { return _m_width; }
    u32 getHeight() const { return _m_height; }

private:
    static u32 _getBitPos(u32 x, u32 y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }

public:
    // The row reader chains setters through their return values. A new
    // image name adds a mask record to the image registry. The trigger mask
    // excludes passable cells. The first marked cell in the 8-by-6 grid
    // determines the trigger location.
    TObjectType& setImageName(const std::string& newImageName);
    TObjectType& setBCellPassable(u32 x, u32 y, bool passable);
    TObjectType& setBCellTrigger(u32 x, u32 y, bool trigger);
private:
    TObjectType& _setTriggerMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
    // The passable mask includes the cells outside the object footprint.
    // The definitions live in objecttype.cpp.
    TObjectType& _setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
public:
    TObjectType& setTerrainMask(const TTerrainMask& newTerrainMask);
    TObjectType& setRecommendedTerrainMask(const TTerrainMask& newRecommendedTerrainMask);
    TObjectType& setType(i32 type);
    TObjectType& setExtra(i32 subtype);
    TObjectType& setSlotCategory(TSlotCategory newSlotCategory);
    TObjectType& setBUnderlay(bool underlay);

    TSlotCategory getSlotCategory() const { return _m_slotCategory; }
    bool hasTrigger() const { return _m_bHasTrigger; }
    const TTilePoint& getTriggerLoc() const { return _m_triggerLoc; }
};

// The object footprint bounds. objecttype.cpp owns the definitions.
extern const u32 kMaxObjWidth;
extern const u32 kMaxObjHeight;

inline TObjectType::_TImageInfo::_TImageInfo() : _m_width(0), _m_height(0) {}

inline TObjectType& TObjectType::setType(i32 type)
{
    _m_type = TAdventureObjectType(type);
    return *this;
}

inline TObjectType& TObjectType::setExtra(i32 subtype)
{
    _m_extra = subtype;
    return *this;
}

inline TObjectType& TObjectType::setBUnderlay(bool underlay)
{
    _m_bUnderlay = underlay;
    return *this;
}

std::istream& operator>>(std::istream& is, TObjectType& objectType);
TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType);
TRawIStream& operator>>(TRawIStream& stream, TObjectType& objectType);

// Object types are ordered member by member so they can key the map
// editor's object-type map.
namespace std {
template <>
struct less<TObjectType> : public binary_function<TObjectType, TObjectType, bool> {
    bool operator()(const TObjectType& lhs, const TObjectType& rhs) const;
};
}

class TObjectTypeTable {
public:
    TObjectTypeTable() {}
    // The map editor's writer keeps one loaded from objtmplt.txt.
    explicit TObjectTypeTable(const char* fileName) { load(fileName); }
    // The map editor's hero class types: one per class and the random
    // hero's, loaded at start-up.
    explicit TObjectTypeTable(u32 numTypes) : m_objectTypes(numTypes) {}

    std::vector<TObjectType> m_objectTypes;
    void load(const char* fileName);
};

// Whether an object type belongs in one of the map editor's palette slots;
// objecttype.cpp defines the traits family and the table.
class TObjectSlotTraits {
public:
    virtual ~TObjectSlotTraits() {}
    virtual bool contains(const TObjectType& objectType) const = 0;
};

extern TObjectSlotTraits* const apObjectSlotTraits[kNumObjectSlots];

#endif
