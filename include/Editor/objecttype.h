// Object templates shared by map loading, the generator and the editor.
#ifndef HOMM3_OBJECTTYPE_H
#define HOMM3_OBJECTTYPE_H

#include "va.h"

#include <bitset>
#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

#include "Point.h"
#include "adventureobjecttype.h"
#include "objectmask.h"
#include "terrain_type.h"

// Loki h3maped's setTerrainMask and setRecommendedTerrainMask assertions
// name TTerrainMask. Their symbols at 0x081a5f20 and 0x081a5f88 encode
// bitset<10, unsigned long>.
typedef std::bitset<kNumTerrainTypes> TTerrainMask;

// objects.txt begins with the number of object-template rows.
enum EObjectTypeTextIndex {
    OBJECT_TYPE_TEXT_COUNT = 0
};

class TRawIStream;
class TRawOStream;

// Loki types both the slot-traits constructor and the object setter as
// TSlotCategory. Its assertions name the generic category and end sentinel.
// Categories 1..5 follow the town, monster, hero, artifact and treasure
// palette commands (h3maped 0x48398f, 0x4837f8, 0x483770, 0x4836a8,
// 0x4839d3). These five enumerator spellings describe those commands.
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
// apObjectSlotTraits (Loki h3maped objecttype.h; the enumerator names
// other than kNumObjectSlots and eSlotHeroes are not proven).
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
//
// Complete 0x506080 reads a 0x4c-byte record. Loki's assertions identify
// TObjectType as a class and name its terrain and image members.
class TObjectType {
public:
    // One image's mask file, cached by image number (Loki's
    // TObjectType::_TImageInfo).
    struct _TImageInfo {
        _TImageInfo();

        unsigned int _m_width;
        unsigned int _m_height;
        std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
        std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;
    };
    // The default object passes every cell and has no trigger. Loading
    // the image supplies its width and height.
    TObjectType();

    // Loki h3maped ObjectType.h befriends its text and map-format streams
    // and its map key order.
    friend std::ostream& operator<<(std::ostream& os, const TObjectType& objectType);
    friend std::istream& operator>>(std::istream& is, TObjectType& objectType);
    friend TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType);
    friend TRawIStream& operator>>(TRawIStream& stream, TObjectType& objectType);
    friend struct std::less<TObjectType>;

private:
    static std::vector<_TImageInfo>& _getAImageInfo();

    // Loki ObjectType.cpp names _m_imageNum and _m_terrainMask. The
    // editor reads the latter through getTerrainMask at 0x81582ac.
    unsigned int _m_imageNum;
    std::bitset<OBJECT_MASK_CELLS> _m_passableMask;
    std::bitset<OBJECT_MASK_CELLS> _m_triggerMask;
    TTerrainMask _m_terrainMask;
    TTerrainMask _m_recommendedTerrainMask;
    TAdventureObjectType _m_type;
    int _m_extra;
    TSlotCategory _m_slotCategory;
    bool _m_bUnderlay;
    bool _m_bHasTrigger;
    TTilePoint _m_triggerLoc;

    unsigned int _m_width;
    unsigned int _m_height;
    std::bitset<OBJECT_MASK_CELLS> _m_placedMask;
    std::bitset<OBJECT_MASK_CELLS> _m_shadowMask;

public:
    // Index into the object sprite table.
    unsigned int getImageNum() const { return _m_imageNum; }
    // Loki 0x81a5bcc retains the const lookup.
    const std::string& getImageName() const;
    // All four masks have the same bottom-right origin.
    //
    // Loki 0x836399c..0x8363a68 calls _getBitPos and the const subscript.
    // Mac expands these queries during conversion at 0x128c7c and
    // placement at 0x22e090.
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
    // Loki h3maped TObjectType::getTerrainMask (0x8363aac). The /Od SoD 3.1
    // game calls it (0x601770) and then the const bitset subscript in the
    // random map's footprint scorer and prototype writer.
    const TTerrainMask& getTerrainMask() const
    {
        return _m_terrainMask;
    }
    // Loki h3maped TObjectType::getRecommendedTerrainMask (0x8363ac0).
    const TTerrainMask& getRecommendedTerrainMask() const
    {
        return _m_recommendedTerrainMask;
    }
    // SoD 3.1 uses int for the type interface and bool for the underlay.
    int getType() const { return _m_type; }
    int getExtra() const { return _m_extra; }
    bool getBUnderlay() const { return _m_bUnderlay; }
    // Loki returns full unsigned dimensions. CObjectType narrows each to a byte.
    unsigned int getWidth() const { return _m_width; }
    unsigned int getHeight() const { return _m_height; }

private:
    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }

public:
    // The row reader chains setters through their return values. A new
    // image name adds a mask record to the image registry. The trigger mask
    // excludes passable cells. The first marked cell in the 8-by-6 grid
    // determines the trigger location.
    //
    // Loki ObjectType.cpp lines 160, 259 and 269 name the image and terrain
    // arguments. Complete 0x514b80 calls 0x514610 and 0x514a60 directly.
    TObjectType& setImageName(const std::string& newImageName);
    TObjectType& setBCellPassable(unsigned x, unsigned y, bool passable);
    TObjectType& setBCellTrigger(unsigned x, unsigned y, bool trigger);
private:
    TObjectType& _setTriggerMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
    // Loki 0x81a60a4 and 0x81a60f4 name both private mask setters.
    // The passable mask includes the cells outside the object footprint.
    // The definitions live in objecttype.cpp.
    TObjectType& _setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask);
public:
    TObjectType& setTerrainMask(const TTerrainMask& newTerrainMask);
    TObjectType& setRecommendedTerrainMask(const TTerrainMask& newRecommendedTerrainMask);
    TObjectType& setType(int type);
    TObjectType& setExtra(int subtype);
    TObjectType& setSlotCategory(TSlotCategory newSlotCategory);
    TObjectType& setBUnderlay(bool underlay);

    // Loki h3maped getSlotCategory and getTriggerLoc (0x8363ad4, 0x8363b48).
    TSlotCategory getSlotCategory() const { return _m_slotCategory; }
    // Loki h3maped TObjectType::hasTrigger; its stored type matches
    // getBUnderlay's.
    bool hasTrigger() const { return _m_bHasTrigger; }
    const TTilePoint& getTriggerLoc() const { return _m_triggerLoc; }
};
SIZE(TObjectType, 0x4c);

// The object footprint bounds (Loki's "x < kMaxObjWidth", "y < kMaxObjHeight"),
// in .rdata at 0x640278/0x64027c: the default constructor and
// TObjectType::_setTriggerMask's else arm bind both by reference to the
// trigger cell's "no trigger" value. objecttype.cpp owns the definitions.
extern const unsigned int kMaxObjWidth;
extern const unsigned int kMaxObjHeight;

// SoD 0x5ca470..0x5ca56f emits getSlotCategory, this constructor and
// the three simple setters together, ahead of the slot traits destructor.
inline TObjectType::_TImageInfo::_TImageInfo() : _m_width(0), _m_height(0) {}

inline TObjectType& TObjectType::setType(int type)
{
    _m_type = TAdventureObjectType(type);
    return *this;
}

inline TObjectType& TObjectType::setExtra(int subtype)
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
// editor's object-type map (Loki h3maped's explicit specialization).
namespace std {
template <>
struct less<TObjectType> : public binary_function<TObjectType, TObjectType, bool> {
    bool operator()(const TObjectType& lhs, const TObjectType& rhs) const;
};
}

class TObjectTypeTable {
public:
    // The editor's persistent palette table retains this default constructor:
    // its vector's allocator byte followed by three null pointers.
    VA_AT(h3maped, 0x004928fb, 0x16)
    TObjectTypeTable() {}
    // The map editor's writer keeps one loaded from objtmplt.txt (h3maped
    // 0x4242b1 constructs it in place, then loads it).
    explicit TObjectTypeTable(const char* fileName) { load(fileName); }
    // The map editor's hero class types: one per class and the random
    // hero's, loaded at start-up (h3maped 0x44a035).
    explicit TObjectTypeTable(unsigned int numTypes) : m_objectTypes(numTypes) {}

    std::vector<TObjectType> m_objectTypes;
    void load(const char* fileName);
};
SIZE(TObjectTypeTable, 0x10);

// Whether an object type belongs in one of the map editor's palette slots;
// objecttype.cpp defines the traits family and the table (Loki h3maped
// ObjectType.cpp).
class TObjectSlotTraits {
public:
    // The game emits the deleting destructor between the terrain masks
    // and the stream initializers at 0x516560. Loki 0x837bce0 also places
    // this destructor among the inline definitions.
    MAC_ADDRESS(0x224728, 0x48)
    virtual ~TObjectSlotTraits() {}
    virtual bool contains(const TObjectType& objectType) const = 0;
};

// Loki h3maped apObjectSlotTraits.
extern TObjectSlotTraits* const apObjectSlotTraits[kNumObjectSlots];

#endif  /* HOMM3_OBJECTTYPE_H */
