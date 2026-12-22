// Object templates, palette slots and the image mask cache.
#include "va.h"

// The ten terrain initializers, slot destructor and stream initializers
// follow this include order at 0x516190..0x5165c0.

#include <algorithm>
#include <assert.h>
#include <map>
#include <stdlib.h>
#include <string>
#include <vector>
#include <yvals.h>

#include "terrain.h"

#include "objecttype.h"
#include "mapformat.h"

#include <iostream>
#include <strstream>

#include "resrce.h"
#if !defined(HOMM3_TARGET_MAC)
#include "RawStream.h"
#endif
#include "UniqueSet.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "exceptions.h"

// The only references are TObjectTypeTable::load's default object and
// TObjectType::_setTriggerMask's no-trigger path, both in this compiland.
DATA(0x00640278) extern const unsigned int kMaxObjWidth = OBJECT_MASK_WIDTH;
DATA(0x0064027c) extern const unsigned int kMaxObjHeight = OBJECT_MASK_HEIGHT;

// Generic objects appear under their recommended terrains if there are
// at most three. The rest share the all-terrain slot. Towns, monsters,
// heroes, artifacts and treasures each have their own slot.

namespace {

class TTerrainSlotTraits : public TObjectSlotTraits {
public:
    VA(0x005142A0, 0x15)
    VA_AT(h3maped, 0x00490115, 0x12)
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
    VA(0x00514510, 0x15)
    VA_AT(h3maped, 0x004902a6, 0x12)
    explicit TCategorySlotTraits(TSlotCategory category)
        : m_category(category)
    {
        assert(category > eCategoryGeneric && category < kNumSlotCategories);
    }
    virtual bool contains(const TObjectType& objectType) const;

    TSlotCategory m_category;
};

MAC_ADDRESS(0x223798, 0x78)
TUniqueSet<std::string>& getImageNameSet()
{
    DATA_COMPGEN_GUARD(0x0069cb64, imageNameSetGuard, imageNameSet)
    DATA(0x0069cb80)
    static TUniqueSet<std::string> imageNameSet;
    VA_COMPGEN(0x00514050, 0xA, STATIC_DTOR, imageNameSet)
    return imageNameSet;
}

} // namespace

VA_COMPGEN(0x00517c30, 0x13F, PAIR_CTOR, string_uint_pair)

VA_COMPGEN(0x00514060, 0xCA, CLASS_CTOR, TUniqueSet)

namespace {

VA(0x005141B0, 0x6E)
MAC_ADDRESS(0x223910, 0x74)
bool TTerrainSlotTraits::contains(const TObjectType& objectType) const
{
    if (objectType.getSlotCategory() != eCategoryGeneric)
        return false;
    const TTerrainMask& terrainMask =
        objectType.getRecommendedTerrainMask();
    return terrainMask[m_terrainType] && terrainMask.count() <= 3;
}

VA(0x00514220, 0x3D)
MAC_ADDRESS(0x223984, 0x4c)
bool TAllTerrainSlotTraits::contains(const TObjectType& objectType) const
{
    return objectType.getSlotCategory() == eCategoryGeneric
        && objectType.getRecommendedTerrainMask().count() > 3;
}

VA(0x00514260, 0x19)
MAC_ADDRESS(0x2239d0, 0x18)
bool TCategorySlotTraits::contains(const TObjectType& objectType) const
{
    return objectType.getSlotCategory() == m_category;
}

// The all-terrain constructor follows the cleanup registration, unlike
// the two explicit constructors at 0x5142a0 and 0x514510. Loki likewise
// groups it with the implicit constructors at 0x837ba10.
VA_COMPGEN(0x005142C0, 0x21, SCALAR_DELETING_DTOR, TTerrainSlotTraits)

VA_COMPGEN(0x005144B0, 0x9, CLASS_CTOR, TAllTerrainSlotTraits)
VA_COMPGEN_AT(h3maped, 0x00490285, 0x9, CLASS_CTOR, TAllTerrainSlotTraits)

VA_COMPGEN(0x005144C0, 0x21, SCALAR_DELETING_DTOR, TAllTerrainSlotTraits)

VA_COMPGEN(0x00514530, 0x7, IMPLICIT_DTOR, TCategorySlotTraits)

// The order follows apObjectSlotTraits. The individual names are
// inferred from eSlotHeroes and the other palette entries.
DATA(0x0069cb30) TTerrainSlotTraits kSlotDirtTraits(eTerrainDirt);
DATA(0x0069cb38) TTerrainSlotTraits kSlotSandTraits(eTerrainSand);
DATA(0x0069cb10) TTerrainSlotTraits kSlotGrassTraits(eTerrainGrass);
DATA(0x0069caf8) TTerrainSlotTraits kSlotSnowTraits(eTerrainSnow);
DATA(0x0069cb28) TTerrainSlotTraits kSlotSwampTraits(eTerrainSwamp);
DATA(0x0069cac8) TTerrainSlotTraits kSlotRoughTraits(eTerrainRough);
DATA(0x0069cad8) TTerrainSlotTraits kSlotSubterraneanTraits(eTerrainSubterranean);
DATA(0x0069cad0) TTerrainSlotTraits kSlotLavaTraits(eTerrainLava);
DATA(0x0069cb20) TTerrainSlotTraits kSlotWaterTraits(eTerrainWater);
DATA(0x0069cae0) TAllTerrainSlotTraits kSlotAllTerrainTraits;
DATA(0x0069cb18) TCategorySlotTraits kSlotTownsTraits(eCategoryTown);
DATA(0x0069caf0) TCategorySlotTraits kSlotMonstersTraits(eCategoryMonster);
DATA(0x0069cae8) TCategorySlotTraits kSlotHeroesTraits(eCategoryHero);
DATA(0x0069cb08) TCategorySlotTraits kSlotArtifactsTraits(eCategoryArtifact);
DATA(0x0069cb00) TCategorySlotTraits kSlotTreasuresTraits(eCategoryTreasure);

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

// Loki's retained _getAImageInfo symbol and class declaration identify this
// static member; its sole caller is setImageName.
//
// Evidence: the local's name aImageInfo fits the SoD 3.1 jump table (its
// destructor helper).
VA_AT(h3maped, 0x0049062d, 0x3d)
inline std::vector<TObjectType::_TImageInfo>& TObjectType::_getAImageInfo()
{
    DATA_COMPGEN_GUARD(0x006aba7d, aImageInfoGuard, aImageInfo)
    DATA(0x006aba80)
    static std::vector<TObjectType::_TImageInfo> aImageInfo;
    return aImageInfo;
}

VA_COMPGEN(0x00514930, 0x2A, LOCAL_STATIC_DTOR, aImageInfo)

VA_COMPGEN(0x00517b50, 0x14, STD_CONSTRUCT, _TImageInfo)

// The image ID indexes both the name set and the cached masks. Load the
// masks only when the name has just been added.
//
// Loki ObjectType.cpp lines 160, 169 and 172 check the name, its assigned
// ID and the cache size before the first insertion.
VA(0x00514610, 0x317)
MAC_ADDRESS(0x223aa4, 0x2b8)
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

        DATA(0x00640280) static const char maskExtension[] = ".msk";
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
            unsigned char placedBits[OBJECT_MASK_HEIGHT];
            unsigned char shadowBits[OBJECT_MASK_HEIGHT];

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

DATA(0x00640288)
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

VA(0x00514960, 0xAD)
MAC_ADDRESS(0x223dcc, 0x80)
const std::string& TObjectType::getImageName() const
{
    DATA_COMPGEN_GUARD(0x0069cb70, emptyImageNameGuard, kEmptyName)
    DATA(0x0069cb48)
    static const std::string kEmptyName;
    VA_COMPGEN(0x00514a10, 0x45, STATIC_DTOR, kEmptyName)
    TUniqueSet<std::string>& imageNameSet = getImageNameSet();

    return _m_imageNum < imageNameSet.numItems()
        ? imageNameSet.get(_m_imageNum) : kEmptyName;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5c7a50, unconfirmed in Complete):
// Cells outside the object footprint are always passable.
//
// Loki ObjectType.cpp lines 233 and 234 check both coordinates.
OD_ADDRESS(0x5c7a50, 0x77)
TObjectType& TObjectType::setBCellPassable(unsigned x, unsigned y, bool passable)
{
    assert(x < kMaxObjWidth);
    assert(y < kMaxObjHeight);
    if (!_m_placedMask[_getBitPos(x, y)])
        passable = true;
    _m_passableMask[_getBitPos(x, y)] = passable;
    return *this;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5c7af0, unconfirmed in Complete):
// Recompute the first trigger cell after changing a single bit.
//
// Loki ObjectType.cpp lines 246 and 247 use the same coordinate checks.
OD_ADDRESS(0x5c7af0, 0x5b)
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
MAC_ADDRESS(0x223e4c, 0x48)
TObjectType& TObjectType::setTerrainMask(const TTerrainMask& newTerrainMask)
{
    assert(!newTerrainMask[eTerrainRock]);
    _m_recommendedTerrainMask &= newTerrainMask;
    _m_terrainMask = newTerrainMask;
    return *this;
}

MAC_ADDRESS(0x223e94, 0xc)
TObjectType& TObjectType::setRecommendedTerrainMask(const TTerrainMask& newRecommendedTerrainMask)
{
    assert((newRecommendedTerrainMask & ~_m_terrainMask) == 0);
    assert(!newRecommendedTerrainMask[eTerrainRock]);
    _m_recommendedTerrainMask = newRecommendedTerrainMask;
    return *this;
}

MAC_ADDRESS(0x223ea0, 0x8)
TObjectType& TObjectType::setSlotCategory(TSlotCategory newSlotCategory)
{
    assert(newSlotCategory >= 0 && newSlotCategory < kNumSlotCategories);
    _m_slotCategory = newSlotCategory;
    return *this;
}

MAC_ADDRESS(0x223ea8, 0x9c)
TObjectType& TObjectType::_setPassableMask(const std::bitset<OBJECT_MASK_CELLS>& mask)
{
    _m_passableMask = mask | ~_m_placedMask;
    return *this;
}

// Evidence: Loki h3maped's -O0 body (0x081a60f4) jumps from the trigger
// store (0x081a6271) past both loops to the end of the if, then over the
// else to the shared return: a goto out of the loops, not a return in them.
VA(0x00514a60, 0x11D)
VA_AT(h3maped, 0x004906fb, 0xce)
MAC_ADDRESS(0x223f44, 0x134)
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

// Dead in retail (never called; SoD 3.1 /Od 0x5c7dc0, unconfirmed in Complete):
// The text format omits the rock bit from both terrain masks.
//
// Loki 0x81a6320 places the writer before the reader. Complete initializes
// num_put before num_get at 0x51b830.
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
VA(0x00514b80, 0x1F7)
MAC_ADDRESS(0x224078, 0x1ac)
OD_ADDRESS(0x5c7f20, 0x179)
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

// CodeWarrior rejects the explicit template argument with a converted
// argument and the array extraction below; these map editor streams have
// no Mac caller.
#if !defined(HOMM3_TARGET_MAC)
// The binary form uses two longs for the type and subtype, one byte each
// for the slot and underlay, then sixteen reserved bytes.
VA_AT(h3maped, 0x00490944, 0xcd)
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

VA_AT(h3maped, 0x00490a11, 0x166)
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
#endif

// Bit by bit from the highest (Loki's isLessThan<N>; h3maped keeps the
// 48-cell and terrain instances out of line, 0x492179 and 0x492203).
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

// The map editor's object-type map key order (Loki's explicit
// less<TObjectType>, h3maped 0x490b77): image, type, subtype, slot
// category, underlay, then the masks.
VA_AT(h3maped, 0x00490b77, 0xd5)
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
//
// SoD 3.1 at 0x5c86b0 calls GetText directly for both the count and rows.
VA(0x00514d80, 0x284)
MAC_ADDRESS(0x224224, 0x244)
OD_ADDRESS(0x5c86b0, 0x169)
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

VA_COMPGEN(0x00517780, 0xA3, TREE_CONST_ITERATOR_INC, string)

// The map format's string reader (RawStream.h) resizes its string:
// retail keeps that one-argument resize right after load, inside this
// compiland's band, though the game drops the reader itself.
VA_COMPGEN(0x00515010, 0x198, BASIC_STRING_RESIZE, char)

// Image-name registry and stream support.
VA_COMPGEN(0x00514130, 0x7E, IMPLICIT_DTOR, TUniqueSet)
MAC_COMPGEN_ADDRESS(0x223810, 0x88, IMPLICIT_DTOR, TUniqueSet)

// The map editor retains the string-index map destructor as a jump to its
// named _Tree destructor; TUniqueSet<string> unwinds through this wrapper.
VA_COMPGEN_AT(h3maped, 0x00490079, 0x5, IMPLICIT_DTOR, map)

VA_COMPGEN(0x005151b0, 0xAA, CLASS_CTOR, basic_istream)

VA_COMPGEN(0x00515a40, 0x32, SCALAR_DELETING_DTOR, basic_istream)

VA_COMPGEN(0x00515f50, 0x106, CLASS_CTOR, ctype)

VA_COMPGEN(0x00516130, 0x21, SCALAR_DELETING_DTOR, ctype)

VA_COMPGEN(0x00516160, 0x24, IMPLICIT_DTOR, ctype)

VA_COMPGEN(0x00516560, 0x23, SCALAR_DELETING_DTOR, TObjectSlotTraits)

VA_COMPGEN(0x005165f0, 0xE7, CLASS_CTOR, strstreambuf)

VA_COMPGEN(0x00516720, 0x30, SCALAR_DELETING_DTOR, istrstream)

VA_COMPGEN(0x00516750, 0x14, VBASE_DTOR, istrstream)

// load retains this unsigned-long constructor for its flipped passable
// temporary. Default construction of trigger and both terrain masks instead
// expands to their retained _Tidy bodies.
VA_COMPGEN(0x005154a0, 0x61, BITSET_CTOR, bitset48)

VA_COMPGEN(0x00516770, 0x28, BITSET_FLIP, bitset48)

VA_COMPGEN(0x005167a0, 0x2E1, VECTOR_INSERT, TObjectType)

VA_COMPGEN(0x00516a90, 0x44, VECTOR_ERASE, TObjectType)

VA_COMPGEN(0x00516ae0, 0x12B, TREE_ERASE_RANGE, string)

VA_COMPGEN(0x00516e20, 0x1C, BASIC_STRING_SUBSCRIPT, char)

VA_COMPGEN(0x00516f10, 0x1D, EXCEPTION_DORAISE, invalid_argument)

VA_COMPGEN(0x00516f30, 0x157, IMPLICIT_COPY_CTOR, invalid_argument)

VA_COMPGEN(0x00517090, 0x53E, TREE_ERASE_ITERATOR, string)

VA_COMPGEN(0x005175d0, 0xAD, TREE_ERASE, string)

VA_COMPGEN(0x00517d70, 0x5C, CLASS_CTOR, num_get)
VA_COMPGEN_AT(h3maped, 0x004360bf, 0x1c, SCALAR_DELETING_DTOR, num_get)

VA_COMPGEN(0x0051a120, 0xCC, CLASS_CTOR, basic_string)

VA_COMPGEN(0x00517B70, 0x2C, MAP_INSERT, string)

VA_COMPGEN(0x0051af50, 0x156, TREE_INSERT, string)

VA_COMPGEN(0x0051b150, 0x18, CLASS_CTOR, pair)

VA_COMPGEN(0x0051b510, 0xBC, TREE_LBOUND, string)

VA_COMPGEN(0x0051b5d0, 0xB3, TREE_CONST_ITERATOR_DEC, string)


VA_COMPGEN(0x005157b0, 0x20, STREAMBUF_SGETC, char)

VA_COMPGEN(0x00515a80, 0x199, BASIC_STRING_REPLACE, char)

VA_COMPGEN(0x00515c20, 0x74, BASIC_STRING_RFIND, char)

VA_COMPGEN(0x00515ca0, 0x27A, ISTREAM_IPFX, char)

VA_COMPGEN(0x00515f20, 0x26, BASIC_IOS_SETSTATE, char)

// ctype<char>'s SDK cleanup, registered with atexit by its constructor and
// the expanded constructor in use_facet.
VA_COMPGEN(0x00516060, 0x0D, CTYPE_TERM, char)
VA_COMPGEN_AT(h3maped, 0x00432a00, 0xd, CTYPE_TERM, char)

VA_COMPGEN(0x00516070, 0x1C, CTYPE_DO_TOLOWER_CHAR, char)

VA_COMPGEN(0x00516090, 0x38, CTYPE_DO_TOLOWER_RANGE, char)

VA_COMPGEN(0x005160d0, 0x1C, CTYPE_DO_TOUPPER_CHAR, char)

VA_COMPGEN(0x005160f0, 0x38, CTYPE_DO_TOUPPER_RANGE, char)

VA_COMPGEN(0x00517af0, 0x1D, BASIC_IOS_CLEAR, char)

VA_COMPGEN(0x00517b10, 0x32, STREAMBUF_SBUMPC, char)

// The image-name registry's map<string, size_t>::find, which TUniqueSet::add
// calls from setImageName.
VA_COMPGEN(0x00517ba0, 0x86, MAP_FIND, string)

VA_COMPGEN(0x00517dd0, 0x3AF, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00518180, 0x3E1, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00518570, 0x3DD, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00518950, 0x3C9, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00518d20, 0x3C9, NUM_GET_DO_GET, char)

VA_COMPGEN(0x005190f0, 0x40E, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00519500, 0x22, CTYPE_IS, char)

VA_COMPGEN(0x00519530, 0x414, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00519950, 0x414, NUM_GET_DO_GET, char)

VA_COMPGEN(0x00519d70, 0x393, NUM_GET_DO_GET, char)

VA_COMPGEN(0x0051a1f0, 0x534, NUM_GET_GETIFLD, char)

VA_COMPGEN(0x0051a110, 0x7, IMPLICIT_DTOR, facet)

VA_COMPGEN(0x0051a730, 0x4F, ISTREAMBUF_ITERATOR_DEREF, char)

VA_COMPGEN(0x0051a8e0, 0x53, ISTREAMBUF_ITERATOR_INC, char)

VA_COMPGEN(0x0051a940, 0x45, ISTREAMBUF_ITERATOR_PEEK, char)

VA_COMPGEN(0x0051a990, 0x1FE, USE_FACET_CTYPE, char)

VA_COMPGEN(0x0051ab90, 0x1FB, USE_FACET_NUMPUNCT, char)

VA_COMPGEN(0x0051ad90, 0xB1, ISTREAMBUF_ITERATOR_EQUAL, char)

VA_COMPGEN(0x0051ae50, 0x7B, TIDYFAC_CTYPE_SAVE, char)

VA_COMPGEN(0x0051aed0, 0x7B, TIDYFAC_NUM_GET_SAVE, char)

VA_COMPGEN(0x0051b0b0, 0x92, TIDYFAC_CTYPE_TIDY, char)

VA_COMPGEN(0x0051b170, 0x92, TIDYFAC_NUM_GET_TIDY, char)

// The map editor emits all four facets here. The ctype pair shares
// LIBCPMT locale.obj sections 340 and 360. Its _Save pushes _Tidy at
// 0x43733e, just before num_put's _Save at 0x437363. The library owns
// use_facet<ctype<char> >, so the caller in this unit cannot name _Save.
VA_COMPGEN_AT(h3maped, 0x00437315, 0x4e, TIDYFAC_CTYPE_SAVE, char)
VA_COMPGEN_AT(h3maped, 0x00437bd1, 0x4d, TIDYFAC_CTYPE_TIDY, char)
VA_COMPGEN_AT(h3maped, 0x00437c1e, 0x4d, TIDYFAC_NUM_PUT_TIDY, char)
VA_COMPGEN_AT(h3maped, 0x00437cb8, 0x4d, TIDYFAC_NUMPUNCT_TIDY, char)

VA_COMPGEN(0x0051b210, 0x2FF, TREE_NODE_INSERT, string)

VA_COMPGEN(0x0051b690, 0x39, MAKLOCSTR, char)

VA_COMPGEN(0x0051b6d0, 0x15B, STD_CONSTRUCT, string_uint_pair)

VA_COMPGEN(0x0051b8b0, 0x54, BASIC_STRING_COMPARE_STR, char)

VA_COMPGEN(0x0051b910, 0x6A, BASIC_STRING_COMPARE_SUBSTR, char)

VA_COMPGEN(0x00515560, 0x24D, ISTREAM_EXTRACT_BITSET, Bitset48)

// _setPassableMask includes every cell outside the image.
VA_COMPGEN(0x00515510, 0x49, BITSET_OR, Bitset48)

VA_COMPGEN(0x005157f0, 0x247, ISTREAM_EXTRACT_BITSET, Bitset9)

VA_COMPGEN(0x00516e40, 0xCB, BITSET_XINV, Bitset48)

VA_COMPGEN(0x00517680, 0xCB, BITSET_XINV, Bitset9)

VA_COMPGEN(0x004044e0, 0x159, IMPLICIT_COPY_CTOR, logic_error)

VA_COMPGEN(0x0041bc10, 0x1D, EXCEPTION_DORAISE, runtime_error)

VA_COMPGEN(0x0041bc30, 0x159, IMPLICIT_COPY_CTOR, runtime_error)

VA_COMPGEN(0x00404640, 0x1D, EXCEPTION_DORAISE, logic_error)

// The map editor's /OPT:ICF folds out_of_range's and invalid_argument's
// deleting destructors onto this one (their vtables' slot 1).
VA_COMPGEN(0x00404660, 0x21, SCALAR_DELETING_DTOR, logic_error)
VA_COMPGEN_AT(h3maped, 0x004916dd, 0x1c, SCALAR_DELETING_DTOR, logic_error)

VA_COMPGEN(0x00404690, 0x4B, IMPLICIT_DTOR, logic_error)

VA_COMPGEN(0x004046e0, 0x1D, EXCEPTION_DORAISE, out_of_range)

VA_COMPGEN(0x004b6be0, 0x4B, IMPLICIT_DTOR, runtime_error)

// The TImageInfo single-element insert; its count-insert twin belongs to
// cmbtmgr's TObstacle specialization.
VA_COMPGEN(0x00516c10, 0x20A, VECTOR_INSERT_SINGLE, _TImageInfo)

// This insertion and SetupAndLoadObstacles both call this folded size
// helper.
VA_COMPGEN(0x00517750, 0x21, VECTOR_SIZE, _TImageInfo)

VA_COMPGEN(0x00515260, 0xF, IMPLICIT_DTOR, basic_istream)
VA_COMPGEN_AT(h3maped, 0x00490e57, 0xf, IMPLICIT_DTOR, basic_istream)

VA_COMPGEN(0x00515270, 0x207, ISTREAM_EXTRACT_INT, char)

VA_COMPGEN(0x00517830, 0x2BE, ISTREAM_EXTRACT_STRING, char)

VA_COMPGEN(0x0054C910, 0x21, VECTOR_SIZE, TObjectType)
