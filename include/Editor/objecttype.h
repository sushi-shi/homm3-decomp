// objecttype.h - Complete object-template records shared with map loading
// and the random-map generator. Private registries and filters stay in
// objecttype.cpp, where their tables and function bodies are owned.
#ifndef HOMM3_OBJECTTYPE_H
#define HOMM3_OBJECTTYPE_H

#include <bitset>
#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

#include "Point.h"
#include "adventureobjecttype.h"
#include "objectmask.h"
#include "terrain_type.h"

// objects.txt begins with the number of object-template rows.
enum EObjectTypeTextIndex {
    OBJECT_TYPE_TEXT_COUNT = 0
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

// The public names are from the HD structural bridge.
struct TObjectType {
public:
    // One image's mask file, cached by image number.
    struct _TImageInfo {
        _TImageInfo() : _m_width(0), _m_height(0) {}

        unsigned int _m_width;
        unsigned int _m_height;
        std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
        std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;
    };
    // The image size stays uninitialized there, which is why it has no
    // initializer here either.
    TObjectType();

    friend std::ostream& operator<<(std::ostream& os, const TObjectType& objectType);
    friend std::istream& operator>>(std::istream& is, TObjectType& objectType);
    friend TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType);
    friend TRawIStream& operator>>(TRawIStream& stream, TObjectType& objectType);
    friend struct std::less<TObjectType>;

private:
    static std::vector<_TImageInfo>& _getAImageInfo();

    // The image and mask setters own these values and their invariants. The
    // allowed-terrain mask stays public for now: the footprint scorer and
    // one generator terrain scan still index it directly, through the
    // non-const bitset subscript.
    unsigned int _m_imageNum;
    std::bitset<OBJECT_MASK_CELLS> _m_passableMask;
    std::bitset<OBJECT_MASK_CELLS> _m_triggerMask;
public:
    std::bitset<kNumTerrainTypes> _m_terrainMask;
private:
    std::bitset<kNumTerrainTypes> _m_recommendedTerrainMask;
    TAdventureObjectType _m_type;
    int _m_extra;
    TSlotCategory _m_slotCategory;
    unsigned char _m_bUnderlay;
    bool _m_bHasTrigger;
    TTilePoint _m_triggerLoc;

    unsigned int _m_width;
    unsigned int _m_height;
    std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
    std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;

public:
    unsigned int getImageNum() const { return _m_imageNum; }
    // The image-name registry lookup reads this record's image number; lazy
    // registry/empty-string initialization does not modify the record.
    const std::basic_string<char, std::char_traits<char>,
                            std::allocator<char> >& getImageName() const;
    // CObjectType's conversion loads each dimension as a dword before narrowing
    // it to char.
    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    unsigned int getWidth() const { return _m_width; }
    bool getBCellPlaced(unsigned x, unsigned y) const
    {
        return _m_placedMask[_getBitPos(x, y)];
    }
    bool getBCellPassable(unsigned x, unsigned y) const
    {
        return _m_passableMask[_getBitPos(x, y)];
    }
    bool getBCellShadow(unsigned x, unsigned y) const
    {
        return _m_shadowMask[_getBitPos(x, y)];
    }
    bool getBCellTrigger(unsigned x, unsigned y) const
    {
        return _m_triggerMask[_getBitPos(x, y)];
    }
    bool isRecommendedTerrain(int terrain)
    {
        return _m_recommendedTerrainMask[terrain];
    }
    bool isRecommendedTerrain(int terrain) const
    {
        return _m_recommendedTerrainMask.test(terrain);
    }
    bool isAllowedTerrain(int terrain)
    {
        return _m_terrainMask[terrain];
    }
    unsigned int getHeight() const { return _m_height; }
    TAdventureObjectType getType() const { return _m_type; }
    int getExtra() const { return _m_extra; }
    unsigned char getBUnderlay() const { return _m_bUnderlay; }
    TObjectType& setImageName(
        const std::basic_string<char, std::char_traits<char>,
                                std::allocator<char> >& name);
    TObjectType& _setTriggerMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
    // The corresponding ordinary definitions live in objecttype.cpp.
    TObjectType& _setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
    TObjectType& setTerrainMask(const std::bitset<kNumTerrainTypes>& mask);
    TObjectType& setRecommendedTerrainMask(const std::bitset<kNumTerrainTypes>& mask);
    TObjectType& setType(TAdventureObjectType type);
    TObjectType& setExtra(int subtype);
    TObjectType& setSlotCategory(TSlotCategory newSlotCategory);
    TObjectType& setBUnderlay(bool underlay);

    const std::bitset<kNumTerrainTypes>& getRecommendedTerrainMask() const
    {
        return _m_recommendedTerrainMask;
    }
    TSlotCategory getSlotCategory() const { return _m_slotCategory; }
    bool hasTrigger() const { return _m_bHasTrigger; }
    const TTilePoint& getTriggerLoc() const { return _m_triggerLoc; }
};

// The object footprint bounds. objecttype.cpp owns the definitions.
extern const unsigned int kMaxObjWidth;
extern const unsigned int kMaxObjHeight;

// Shared header definition for the resize default value. Default
// construction reproduces that frontier; the flipped passable temporary
// keeps its explicit unsigned-long zero constructor.
inline TObjectType::TObjectType()
    : _m_imageNum(0),
      _m_passableMask(~std::bitset<OBJECT_MASK_CELLS>(0)),
      _m_triggerMask(),
      _m_terrainMask(),
      _m_recommendedTerrainMask(),
      _m_type(NOTHING),
      _m_extra(0),
      _m_slotCategory(eCategoryGeneric),
      _m_bUnderlay(0),
      _m_bHasTrigger(false),
      _m_triggerLoc(kMaxObjWidth, kMaxObjHeight)
{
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
    explicit TObjectTypeTable(unsigned int numTypes) : m_objectTypes(numTypes) {}

    std::vector<TObjectType> m_objectTypes;
    void load(const char* fileName);
};

// Whether an object type belongs in one of the map editor's palette slots;
// objecttype.cpp defines the traits family and the table.
class TObjectSlotTraits {
public:
    // The body in the header shifts the declaration count of every reader:
    // see "Count-sensitive functions" in docs/reference/link-layout.md.
    virtual ~TObjectSlotTraits() {}
    virtual bool contains(const TObjectType& objectType) const = 0;
};

extern TObjectSlotTraits* const apObjectSlotTraits[kNumObjectSlots];

#endif
