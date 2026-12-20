// Object templates, palette slots and the image mask cache.
#include "va.h"

// The ten terrain initializers, slot destructor and stream initializers
// follow this include order.

#include <algorithm>
#include <assert.h>
#include <map>
#include <stdlib.h>
#include <string>
#include <vector>
#include <yvals.h>

#include "terrain.h"

#include "objecttype.h"

#include <iostream>
#include <strstream>

#include "resrce.h"
#include "RawStream.h"
#include "UniqueSet.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "exceptions.h"

extern const unsigned int kMaxObjWidth = 8;
extern const unsigned int kMaxObjHeight = 6;

// The map format reserves sixteen bytes at the end of each template.
const unsigned int kNumObjectTypeReserved = 16;

// Generic objects appear under their recommended terrains if there are
// at most three. The rest share the all-terrain slot. Towns, monsters,
// heroes, artifacts and treasures each have their own slot.

namespace {
class TTerrainSlotTraits : public TObjectSlotTraits {
public:
    explicit TTerrainSlotTraits(TTerrainType terrainType)
        : m_terrainType(terrainType)
    {
        assert(terrainType >= 0 && terrainType < eTerrainRock);
    }
    virtual bool contains(const TObjectType& objectType) const;

    TTerrainType m_terrainType;
};

class TAllTerrainSlotTraits : public TObjectSlotTraits {
public:
    virtual bool contains(const TObjectType& objectType) const;
};

class TCategorySlotTraits : public TObjectSlotTraits {
public:
    explicit TCategorySlotTraits(TSlotCategory category)
        : m_category(category)
    {
        assert(category > eCategoryGeneric && category < kNumSlotCategories);
    }
    virtual bool contains(const TObjectType& objectType) const;

    TSlotCategory m_category;
};

TUniqueSet<std::string>& getImageNameSet()
{
    static TUniqueSet<std::string> imageNameSet;
    return imageNameSet;
}
} // namespace

namespace {
bool TTerrainSlotTraits::contains(const TObjectType& objectType) const
{
    if (objectType.getSlotCategory() != eCategoryGeneric)
        return false;
    const TTerrainMask& terrainMask =
        objectType.getRecommendedTerrainMask();
    return terrainMask[m_terrainType] && terrainMask.count() <= 3;
}

bool TAllTerrainSlotTraits::contains(const TObjectType& objectType) const
{
    return objectType.getSlotCategory() == eCategoryGeneric
        && objectType.getRecommendedTerrainMask().count() > 3;
}

bool TCategorySlotTraits::contains(const TObjectType& objectType) const
{
    return objectType.getSlotCategory() == m_category;
}

// The all-terrain constructor follows the cleanup registration, unlike
// the two explicit constructors.

// The order follows apObjectSlotTraits.
TTerrainSlotTraits kSlotDirtTraits(eTerrainDirt);
TTerrainSlotTraits kSlotSandTraits(eTerrainSand);
TTerrainSlotTraits kSlotGrassTraits(eTerrainGrass);
TTerrainSlotTraits kSlotSnowTraits(eTerrainSnow);
TTerrainSlotTraits kSlotSwampTraits(eTerrainSwamp);
TTerrainSlotTraits kSlotRoughTraits(eTerrainRough);
TTerrainSlotTraits kSlotSubterraneanTraits(eTerrainSubterranean);
TTerrainSlotTraits kSlotLavaTraits(eTerrainLava);
TTerrainSlotTraits kSlotWaterTraits(eTerrainWater);
TAllTerrainSlotTraits kSlotAllTerrainTraits;
TCategorySlotTraits kSlotTownsTraits(eCategoryTown);
TCategorySlotTraits kSlotMonstersTraits(eCategoryMonster);
TCategorySlotTraits kSlotHeroesTraits(eCategoryHero);
TCategorySlotTraits kSlotArtifactsTraits(eCategoryArtifact);
TCategorySlotTraits kSlotTreasuresTraits(eCategoryTreasure);
} // namespace

// A blank template passes every cell. The trigger location sits outside
// the mask until _setTriggerMask finds a blocked trigger cell.
TObjectType::TObjectType()
    : _m_imageNum(0),
      _m_passableMask(~std::bitset<OBJECT_MASK_CELLS>(0)),
      _m_triggerMask(),
      _m_terrainMask(),
      _m_recommendedTerrainMask(),
      _m_type(NOTHING),
      _m_extra(0),
      _m_slotCategory(eCategoryGeneric),
      _m_bUnderlay(false),
      _m_bHasTrigger(false),
      _m_triggerLoc(kMaxObjWidth, kMaxObjHeight)
{
}

inline std::vector<TObjectType::_TImageInfo>& TObjectType::_getAImageInfo()
{
    static std::vector<TObjectType::_TImageInfo> aImageInfo;
    return aImageInfo;
}

// The image ID indexes both the name set and the cached masks. Load the
// masks only when the name has just been added.
TObjectType& TObjectType::setImageName(const std::string& newImageName)
{
    assert(!newImageName.empty());
    TUniqueSet<std::string>& imageNameSet = getImageNameSet();

    unsigned int setSize = imageNameSet.numItems();
    _m_imageNum = imageNameSet.add(newImageName);
    assert(_m_imageNum <= setSize);

    std::vector<_TImageInfo>& aImageInfo = _getAImageInfo();
    assert(aImageInfo.size() == setSize);

    if (_m_imageNum == setSize) {
        aImageInfo.push_back(_TImageInfo());
        _TImageInfo& imageInfo = aImageInfo[setSize];

        static const char maskExtension[] = ".msk";
        std::string maskName = newImageName;
        std::string::size_type dotPos = maskName.find_last_of('.');
        if (dotPos != std::string::npos) {
            maskName.replace(dotPos, maskName.size() - dotPos, maskExtension);
        } else {
            maskName.append(maskExtension);
        }

        LODFile* maskFile =
            ResourceManager::PointToSpriteResource(maskName.c_str());
        if (maskFile != NULL
            || (maskFile = ResourceManager::PointToSpriteResource("default.msk")) != NULL) {
            char width;
            char height;
            unsigned char placedBits[6];
            unsigned char shadowBits[6];

            ResourceManager::ReadFromResource(
                maskFile, &width, sizeof(width));
            ResourceManager::ReadFromResource(
                maskFile, &height, sizeof(height));
            ResourceManager::ReadFromResource(
                maskFile, placedBits, sizeof(placedBits));
            ResourceManager::ReadFromResource(
                maskFile, shadowBits, sizeof(shadowBits));
            imageInfo._m_width = width;
            imageInfo._m_height = height;
            for (unsigned int bit = 0; bit < OBJECT_MASK_CELLS; ++bit) {
                unsigned int byteNum = bit >> 3;
                unsigned char bitMask =
                    static_cast<unsigned char>(1 << (bit % 8));
                imageInfo._m_placedMask[bit] = (placedBits[byteNum] & bitMask) != 0;
                imageInfo._m_shadowMask[bit] = (shadowBits[byteNum] & bitMask) != 0;
            }
        }
    }

    _m_width = aImageInfo[_m_imageNum]._m_width;
    _m_height = aImageInfo[_m_imageNum]._m_height;
    _m_placedMask = aImageInfo[_m_imageNum]._m_placedMask;
    _m_shadowMask = aImageInfo[_m_imageNum]._m_shadowMask;
    return *this;
}

TObjectSlotTraits* const apObjectSlotTraits[kNumObjectSlots] = {
    &kSlotDirtTraits,          &kSlotSandTraits,
    &kSlotGrassTraits,         &kSlotSnowTraits,
    &kSlotSwampTraits,         &kSlotRoughTraits,
    &kSlotSubterraneanTraits,  &kSlotLavaTraits,
    &kSlotWaterTraits,         &kSlotAllTerrainTraits,
    &kSlotTownsTraits,         &kSlotMonstersTraits,
    &kSlotHeroesTraits,        &kSlotArtifactsTraits,
    &kSlotTreasuresTraits
};

const std::string& TObjectType::getImageName() const
{
    static const std::string kEmptyName;
    TUniqueSet<std::string>& imageNameSet = getImageNameSet();

    return _m_imageNum < imageNameSet.numItems()
        ? imageNameSet.get(_m_imageNum) : kEmptyName;
}

// Never called.
// Cells outside the object footprint are always passable.
TObjectType& TObjectType::setBCellPassable(unsigned x, unsigned y, bool passable)
{
    assert(x < kMaxObjWidth);
    assert(y < kMaxObjHeight);
    if (!_m_placedMask[_getBitPos(x, y)])
        passable = true;
    _m_passableMask[_getBitPos(x, y)] = passable;
    return *this;
}

// Never called.
// Recompute the first trigger cell after changing a single bit.
TObjectType& TObjectType::setBCellTrigger(unsigned x, unsigned y, bool trigger)
{
    assert(x < kMaxObjWidth);
    assert(y < kMaxObjHeight);
    std::bitset<OBJECT_MASK_CELLS> mask = _m_triggerMask;
    mask[_getBitPos(x, y)] = trigger;
    _setTriggerMask(mask);
    return *this;
}

// Recommended terrain must stay within the new set of legal terrains.
TObjectType& TObjectType::setTerrainMask(const TTerrainMask& newTerrainMask)
{
    assert(!newTerrainMask[eTerrainRock]);
    _m_recommendedTerrainMask &= newTerrainMask;
    _m_terrainMask = newTerrainMask;
    return *this;
}

TObjectType& TObjectType::setRecommendedTerrainMask(const TTerrainMask& newRecommendedTerrainMask)
{
    assert((newRecommendedTerrainMask & ~_m_terrainMask) == 0);
    assert(!newRecommendedTerrainMask[eTerrainRock]);
    _m_recommendedTerrainMask = newRecommendedTerrainMask;
    return *this;
}

TObjectType& TObjectType::setSlotCategory(TSlotCategory newSlotCategory)
{
    assert(newSlotCategory >= 0 && newSlotCategory < kNumSlotCategories);
    _m_slotCategory = newSlotCategory;
    return *this;
}

TObjectType& TObjectType::_setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask)
{
    _m_passableMask = mask | ~_m_placedMask;
    return *this;
}

TObjectType& TObjectType::_setTriggerMask(const std::bitset<OBJECT_MASK_CELLS>& mask)
{
    _m_triggerMask = mask & ~_m_passableMask;
    _m_bHasTrigger = _m_triggerMask.any();
    if (_m_bHasTrigger) {
        for (unsigned y = 0;; ++y) {
            assert(y < kMaxObjHeight);
            for (unsigned x = 0; x < kMaxObjWidth; ++x) {
                if (_m_triggerMask[_getBitPos(x, y)]) {
                    _m_triggerLoc = TTilePoint(x, y);
                    // Both loops exit on the first trigger.
                    goto found;
                }
            }
        }
    found:
        ;
    } else {
        _m_triggerLoc = TTilePoint(kMaxObjWidth, kMaxObjHeight);
    }
    return *this;
}

// Never called.
// The text format omits the rock bit from both terrain masks.
std::ostream& operator<<(std::ostream& os, const TObjectType& objectType)
{
    os << objectType.getImageName()
       << ' ' << objectType._m_passableMask
       << ' ' << objectType._m_triggerMask
       << ' ' << std::bitset<kNumTerrainTypes - 1>(objectType._m_terrainMask.to_ulong())
       << ' ' << std::bitset<kNumTerrainTypes - 1>(objectType._m_recommendedTerrainMask.to_ulong())
       << ' ' << objectType._m_type
       << ' ' << objectType._m_extra
       << ' ' << objectType._m_slotCategory
       << ' ' << int(objectType._m_bUnderlay);
    return os;
}

// Read one row of objects.txt. Image placement constrains passability,
// which in turn limits the cells that can trigger the object.
std::istream& operator>>(std::istream& is, TObjectType& objectType)
{
    std::string imageName;
    std::bitset<OBJECT_MASK_CELLS> passable;
    std::bitset<OBJECT_MASK_CELLS> trigger;
    std::bitset<kNumTerrainTypes - 1> terrainRead;
    std::bitset<kNumTerrainTypes - 1> recommendedRead;
    int typeRead;
    int subtype;
    int slotCategory;
    int underlay;

    is >> imageName >> passable >> trigger >> terrainRead >> recommendedRead
        >> typeRead >> subtype >> slotCategory >> underlay;

    objectType.setImageName(imageName)._setPassableMask(passable)
        ._setTriggerMask(trigger).setTerrainMask(terrainRead.to_ulong())
        .setRecommendedTerrainMask(recommendedRead.to_ulong())
        .setType(typeRead).setExtra(subtype)
        .setSlotCategory(TSlotCategory(slotCategory)).setBUnderlay(underlay != 0);
    return is;
}

// The binary form uses two longs for the type and subtype, one byte each
// for the slot and underlay, then sixteen reserved bytes.
TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType)
{
    stream << objectType.getImageName();
    writeBitset(&stream, objectType._m_passableMask);
    writeBitset(&stream, objectType._m_triggerMask);
    writeBitset<kNumTerrainTypes - 1>(&stream, objectType._m_terrainMask.to_ulong());
    writeBitset<kNumTerrainTypes - 1>(&stream, objectType._m_recommendedTerrainMask.to_ulong());
    stream << static_cast<long>(objectType._m_type)
           << static_cast<long>(objectType._m_extra)
           << static_cast<signed char>(objectType._m_slotCategory)
           << static_cast<signed char>(objectType._m_bUnderlay);
    signed char reserved[kNumObjectTypeReserved];
    std::fill_n(reserved, sizeof(reserved), 0);
    stream << reserved;
    return stream;
}

TRawIStream& operator>>(TRawIStream& stream, TObjectType& objectType)
{
    std::string imageName;
    std::bitset<OBJECT_MASK_CELLS> passableMask;
    std::bitset<OBJECT_MASK_CELLS> triggerMask;
    std::bitset<kNumTerrainTypes - 1> terrainMask;
    std::bitset<kNumTerrainTypes - 1> recommendedTerrainMask;
    stream >> imageName;
    readBitset(&stream, passableMask);
    readBitset(&stream, triggerMask);
    readBitset(&stream, terrainMask);
    readBitset(&stream, recommendedTerrainMask);
    long type;
    long extra;
    signed char slotCategory;
    signed char bUnderlay;
    stream >> type >> extra >> slotCategory >> bUnderlay;
    signed char reserved[kNumObjectTypeReserved];
    stream >> reserved;
    objectType.setImageName(imageName)
        ._setPassableMask(passableMask)
        ._setTriggerMask(triggerMask)
        .setTerrainMask(terrainMask.to_ulong())
        .setRecommendedTerrainMask(recommendedTerrainMask.to_ulong())
        .setType(type)
        .setExtra(extra)
        .setSlotCategory(TSlotCategory(slotCategory))
        .setBUnderlay(bUnderlay != 0);
    return stream;
}

// Bit by bit from the highest.
template <size_t N>
inline bool isLessThan(const std::bitset<N>& lhs, const std::bitset<N>& rhs)
{
    size_t bit = N;
    while (bit > 0) {
        --bit;
        if (lhs[bit] < rhs[bit])
            return true;
        else if (lhs[bit] != rhs[bit])
            return false;
    }
    return false;
}

// The map editor's object-type map key order: image, type, subtype,
// slot category, underlay, then the masks.
bool std::less<TObjectType>::operator()(const TObjectType& lhs, const TObjectType& rhs) const
{
    if (lhs._m_imageNum < rhs._m_imageNum)
        return true;
    else if (lhs._m_imageNum != rhs._m_imageNum)
        return false;
    if (lhs._m_type < rhs._m_type)
        return true;
    else if (lhs._m_type != rhs._m_type)
        return false;
    if (lhs._m_extra < rhs._m_extra)
        return true;
    else if (lhs._m_extra != rhs._m_extra)
        return false;
    if (lhs._m_slotCategory < rhs._m_slotCategory)
        return true;
    else if (lhs._m_slotCategory != rhs._m_slotCategory)
        return false;
    if (lhs._m_bUnderlay < rhs._m_bUnderlay)
        return true;
    else if (lhs._m_bUnderlay != rhs._m_bUnderlay)
        return false;
    if (isLessThan(lhs._m_passableMask, rhs._m_passableMask))
        return true;
    else if (lhs._m_passableMask != rhs._m_passableMask)
        return false;
    if (isLessThan(lhs._m_triggerMask, rhs._m_triggerMask))
        return true;
    else if (lhs._m_triggerMask != rhs._m_triggerMask)
        return false;
    if (isLessThan(lhs._m_terrainMask, rhs._m_terrainMask))
        return true;
    else if (lhs._m_terrainMask != rhs._m_terrainMask)
        return false;
    if (isLessThan(lhs._m_recommendedTerrainMask, rhs._m_recommendedTerrainMask))
        return true;
    return false;
}

// The first row supplies the object count. Release the text resource
// even if allocating a template or reading a later row fails.
void TObjectTypeTable::load(const char* fileName)
{
    assert(fileName != NULL);
    TTextResource* pTextResource = ResourceManager::GetText(fileName);
    if (pTextResource == NULL)
        throw TRuntimeError();

    try {
        assert(pTextResource->GetNumberOfStrings() >= 1);
        int numElements = atoi(pTextResource->GetText(OBJECT_TYPE_TEXT_COUNT));
        assert(pTextResource->GetNumberOfStrings() >= numElements + 1);
        m_objectTypes.resize(numElements);
        for (int i = 0; i < numElements; ++i) {
            std::istrstream row(pTextResource->GetText(i + 1));
            row >> m_objectTypes[i];
        }
    } catch (...) {
        ResourceManager::Dispose(pTextResource);
        throw;
    }
    ResourceManager::Dispose(pTextResource);
}

// The map format's string reader (RawStream.h) resizes its string.

// Image-name registry and stream support.

// The image-name registry's map<string, size_t>::find, which TUniqueSet::add
// calls from setImageName.

// The map editor emits all four facets here. Its _Save pushes _Tidy,
// just before num_put's _Save. The library owns use_facet<ctype<char> >,
// so the caller in this unit cannot name _Save.

// _setPassableMask includes every cell outside the image.

// The TImageInfo single-element insert; its count-insert twin belongs to
// cmbtmgr's TObstacle specialization.
