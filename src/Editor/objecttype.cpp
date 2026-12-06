// objecttype.cpp - Complete object-template and image-name registry support.

// Include order. The game compiled this source with an automatic precompiled
// header (/YX) that held this whole block. The map editor compiles this
// source without a precompiled header and runs the masks first.
#include <assert.h>
#include <map>
#include <stdlib.h>
#include <string>
#include <vector>
#include <yvals.h>

#include "exceptions.h"
#include "terrain.h"

#include "objecttype.h"

#include <iostream>
#include <strstream>

#include "UniqueSet.h"
#include "advmgr_objects.h"
#include "Editor/RawStream.h"
#include "resourcemanager.h"
#include "textresource.h"

extern const unsigned int kMaxObjWidth = 8;
extern const unsigned int kMaxObjHeight = 6;

// The map format's reserved bytes after an object type.
const unsigned int kNumObjectTypeReserved = 16;

// --- the object slot traits ----------------------------------------------

namespace {
// An unplaced object (category 0) whose recommended terrain set
// contains this terrain and is small.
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
} // namespace

namespace {
TUniqueSet<std::string>& getImageNameSet()
{
    static TUniqueSet<std::string> imageNameSet;
    return imageNameSet;
}
} // namespace

// --- the object slot traits ----------------------------------------------
namespace {
bool TTerrainSlotTraits::contains(const TObjectType& objectType) const
{
    if (objectType.getSlotCategory() != eCategoryGeneric)
        return false;
    const std::bitset<kNumTerrainTypes>& terrainMask =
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

// A constructor defined in its class is emitted behind the first function
// that calls it, here the first initializer of its class, ahead of that
// initializer's atexit stub. An implicit constructor follows the stub
// instead. Its two user constructors close ObjectType.o's own code,
// TAllTerrainSlotTraits' sits with the vague-linkage bodies.
} // namespace

namespace {
// The fifteen traits objects, in the order their dynamic initializers run.
TTerrainSlotTraits g_dirtSlotTraits(eTerrainDirt);
TTerrainSlotTraits g_sandSlotTraits(eTerrainSand);
TTerrainSlotTraits g_grassSlotTraits(eTerrainGrass);
TTerrainSlotTraits g_snowSlotTraits(eTerrainSnow);
TTerrainSlotTraits g_swampSlotTraits(eTerrainSwamp);
TTerrainSlotTraits g_roughSlotTraits(eTerrainRough);
TTerrainSlotTraits g_subterraneanSlotTraits(eTerrainSubterranean);
TTerrainSlotTraits g_lavaSlotTraits(eTerrainLava);
TTerrainSlotTraits g_waterSlotTraits(eTerrainWater);
TAllTerrainSlotTraits g_allTerrainSlotTraits;
TCategorySlotTraits g_townSlotTraits(eCategoryTown);
TCategorySlotTraits g_monsterSlotTraits(eCategoryMonster);
TCategorySlotTraits g_heroSlotTraits(eCategoryHero);
TCategorySlotTraits g_artifactSlotTraits(eCategoryArtifact);
TCategorySlotTraits g_treasureSlotTraits(eCategoryTreasure);
} // namespace

inline std::vector<TObjectType::_TImageInfo>& TObjectType::_getAImageInfo()
{
    static std::vector<TObjectType::_TImageInfo> imageCache;
    return imageCache;
}

TObjectType& TObjectType::setImageName(
    const std::basic_string<char, std::char_traits<char>,
                            std::allocator<char> >& newImageName)
{
    TUniqueSet<std::string>& imageNameSet = getImageNameSet();

    unsigned int setSize = imageNameSet.numItems();
    _m_imageNum = imageNameSet.add(newImageName);

    std::vector<_TImageInfo>& aImageInfo = _getAImageInfo();

    if (_m_imageNum == setSize) {
        aImageInfo.push_back(_TImageInfo());
        _TImageInfo& imageInfo = aImageInfo[setSize];

        static const char maskExtension[] = ".msk";
        std::basic_string<char, std::char_traits<char>,
                          std::allocator<char> > maskName = newImageName;
        std::string::size_type dotPos = maskName.find_last_of('.');
        if (dotPos != std::string::npos) {
            maskName.replace(dotPos, maskName.size() - dotPos, maskExtension);
        } else {
            maskName += maskExtension;
        }

        LODFile* maskFile =
            ResourceManager::PointToSpriteResource(maskName.c_str());
        if (maskFile == NULL) {
            maskFile = ResourceManager::PointToSpriteResource("default.msk");
        }
        if (maskFile != NULL) {
            char width;
            char height;
            unsigned char placedBits[6];
            unsigned char shadowBits[6];

            ResourceManager::ReadFromBitmapResource(
                maskFile, &width, sizeof(width));
            ResourceManager::ReadFromBitmapResource(
                maskFile, &height, sizeof(height));
            ResourceManager::ReadFromBitmapResource(
                maskFile, placedBits, sizeof(placedBits));
            ResourceManager::ReadFromBitmapResource(
                maskFile, shadowBits, sizeof(shadowBits));
            imageInfo._m_width = width;
            imageInfo._m_height = height;
            for (unsigned int bit = 0; bit < OBJECT_MASK_CELLS; ++bit) {
                unsigned int byteNum = bit >> 3;
                unsigned char bitMask =
                    static_cast<unsigned char>(1 << (bit & 7));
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
    &g_dirtSlotTraits,         &g_sandSlotTraits,
    &g_grassSlotTraits,        &g_snowSlotTraits,
    &g_swampSlotTraits,        &g_roughSlotTraits,
    &g_subterraneanSlotTraits, &g_lavaSlotTraits,
    &g_waterSlotTraits,        &g_allTerrainSlotTraits,
    &g_townSlotTraits,    &g_monsterSlotTraits,
    &g_heroSlotTraits,    &g_artifactSlotTraits,
    &g_treasureSlotTraits
};

const std::basic_string<char, std::char_traits<char>, std::allocator<char> >&
TObjectType::getImageName() const
{
    static std::string emptyImageName;
    TUniqueSet<std::string>& imageNameSet = getImageNameSet();

    if (_m_imageNum < imageNameSet.numItems())
        return imageNameSet.get(_m_imageNum);
    return emptyImageName;
}

TObjectType& TObjectType::_setTriggerMask(const std::bitset<OBJECT_MASK_CELLS>& mask)
{
    _m_triggerMask = mask & ~_m_passableMask;
    _m_bHasTrigger = _m_triggerMask.any();
    if (_m_bHasTrigger) {
        for (int y = 0;; ++y) {
            assert(y < kMaxObjHeight);
            for (unsigned x = 0; x < kMaxObjWidth; ++x) {
                if (_m_triggerMask[_getBitPos(x, y)]) {
                    _m_triggerLoc = TTilePoint(x, y);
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

TObjectType& TObjectType::_setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask)
{
    _m_passableMask = mask | ~_m_placedMask;
    return *this;
}

TObjectType& TObjectType::setTerrainMask(const std::bitset<kNumTerrainTypes>& mask)
{
    assert(!mask[eTerrainRock]);
    _m_recommendedTerrainMask &= mask;
    _m_terrainMask = mask;
    return *this;
}

TObjectType& TObjectType::setRecommendedTerrainMask(const std::bitset<kNumTerrainTypes>& mask)
{
    assert((mask & ~_m_terrainMask).none());
    assert(!mask[eTerrainRock]);
    _m_recommendedTerrainMask = mask;
    return *this;
}
TObjectType& TObjectType::setType(TAdventureObjectType type)
{
    _m_type = type;
    return *this;
}
TObjectType& TObjectType::setExtra(int subtype)
{
    _m_extra = subtype;
    return *this;
}

TObjectType& TObjectType::setSlotCategory(TSlotCategory newSlotCategory)
{
    assert(newSlotCategory >= 0 && newSlotCategory < kNumSlotCategories);
    _m_slotCategory = newSlotCategory;
    return *this;
}
TObjectType& TObjectType::setBUnderlay(bool underlay)
{
    _m_bUnderlay = underlay;
    return *this;
}

// The objects.txt form of an object type.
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

// The per-row parser TObjectTypeTable::load runs over each objects.txt line;
// it answers the stream so the caller can chain.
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
        .setType(TAdventureObjectType(typeRead)).setExtra(subtype)
        .setSlotCategory(TSlotCategory(slotCategory)).setBUnderlay(underlay != 0);
    return is;
}

TRawOStream& operator<<(TRawOStream& stream, const TObjectType& objectType)
{
    stream << objectType.getImageName();
    writeBitset(stream, objectType._m_passableMask);
    writeBitset(stream, objectType._m_triggerMask);
    writeBitset<kNumTerrainTypes - 1>(stream, objectType._m_terrainMask.to_ulong());
    writeBitset<kNumTerrainTypes - 1>(stream, objectType._m_recommendedTerrainMask.to_ulong());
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
    readBitset(stream, passableMask);
    readBitset(stream, triggerMask);
    readBitset(stream, terrainMask);
    readBitset(stream, recommendedTerrainMask);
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
        .setType(TAdventureObjectType(type))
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

// The objects.txt reader NewfullMap::loadObjectTypeTemplates drives. Its EH
// data publishes the shape: one try block with a `catch (...)` handler that
// Disposes the text resource and rethrows, so the resource pointer lives in
// the dead parameter home rather than a holder.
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

// The map format's string reader (Editor/RawStream.h) resizes its string.

// This is a library-template enrollment.

// - the registry map's range eraser.

// - the `.msk` suffix rewrite in setImageName.

// The image-name registry's map<string, size_t>::find, which TUniqueSet::add
// calls from setImageName.

// The map editor keeps num_put's and numpunct's cleanups here too; their
// _Save bodies register them.

// The default TObjectType expression combines its two 48-cell masks through
// this free operator.

// The two _Doraise bodies differ only in the copy constructor they call
// (logic_error's here, out_of_range's in customcampaign.cpp).

// The TImageInfo single-element insert; its count-insert twin belongs to
// cmbtmgr's TObstacle specialization.
