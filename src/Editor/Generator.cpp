// The creature generators: the plain dwellings and the Armageddon's Blade
// random dwellings, whose alignment follows a town or a set of town types
// and whose level is drawn from a range. The name tables are filled at
// start-up: the generators' from crgen1.txt and crgen4.txt, the random
// dwellings' from the editor's format strings.
#include "Editor/common.h"
#include "terrain.h"

#include <string.h>
#include <algorithm>

#include "Editor/TraitNames.h"
#include "mapformat.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/BitsetIterator.h"
#include "messages.h"
#include "Editor/Generator.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "Editor/Town.h"

namespace {
TGenerator::TGeneratorTypeTraits aGenerator1TypeTraitsImp[TGenerator::s_kNumGenerator1Types] = {
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 0-7
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 8-15
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 16-23
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 24-31
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 32-39
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 40-47
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 48-55
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 56-63
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true },  // 64-71
    { true }, { true }, { true }, { true }, { true }, { true }, { true }, { true }   // 72-79
};
TGenerator::TGeneratorTypeTraits aGenerator4TypeTraitsImp[TGenerator::s_kNumGenerator4Types] = {
    { true }, { true }
};
}

const TGenerator::TGeneratorTypeTraits* TGenerator::s_akGenerator1TypeTraits = aGenerator1TypeTraitsImp;
const TGenerator::TGeneratorTypeTraits* TGenerator::s_akGenerator4TypeTraits = aGenerator4TypeTraitsImp;

void TGenerator::initializeTypeTraitsTables()
{
    loadTraitNames("crgen1.txt", aGenerator1TypeTraitsImp);
    loadTraitNames("crgen4.txt", aGenerator4TypeTraitsImp);
}

TGenerator::TGenerator(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner)
{
    if (!getGeneratorTypeTraits().m_bFlaggable)
        setOwner(ePlayerNone);
}

TGenerator::TGenerator(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version)
{
    if (!getGeneratorTypeTraits().m_bFlaggable)
        setOwner(ePlayerNone);
}

const TGenerator::TGeneratorTypeTraits& TGenerator::getGeneratorTypeTraits() const
{
    if (getType() == CREATURE_GENERATOR_1)
        return s_akGenerator1TypeTraits[getGenerator1Type()];
    return s_akGenerator4TypeTraits[getGenerator4Type()];
}

utf8::Text TGenerator::getTypeName() const
{
    return getGeneratorTypeTraits().m_name;
}

TAbstractRandomlyAlignedGenerator::TAbstractRandomlyAlignedGenerator(const TObjectType& objType)
    : TGameObject(objType), _m_townLinkID(TLinkableObject::s_kNoLinkID),
      _m_alignments(std::bitset<kNumTownTypes>().set())
{
}

TAbstractRandomlyAlignedGenerator::TAbstractRandomlyAlignedGenerator(const TObjectType& objType,
                                                                     TRawIStream* pIStream, i32 version)
    : TGameObject(objType), _m_alignments(std::bitset<kNumTownTypes>().set())
{
    u32 townLinkID;
    *pIStream >> townLinkID;
    _m_townLinkID = townLinkID;
    if (_m_townLinkID != TLinkableObject::s_kNoLinkID) {
        _m_alignments.set();
    } else if (version >= MAP_FORMAT_EXPANDED_MASKS) {
        readBitset(pIStream, _m_alignments);
    } else {
        std::bitset<kNumRoETownTypes> alignments;
        readBitset(pIStream, alignments);
        std::copy(TBitsetIterator<kNumRoETownTypes>(alignments, 0),
                  TBitsetIterator<kNumRoETownTypes>(alignments, kNumRoETownTypes),
                  TBitsetIterator<kNumTownTypes>(_m_alignments, 0));
    }
}

void TAbstractRandomlyAlignedGenerator::setAlignments(const std::bitset<kNumTownTypes>& newAlignments)
{
    _m_alignments = newAlignments;
}

void TAbstractRandomlyAlignedGenerator::write(TRawOStream* pOStream, i32 version) const
{
    *pOStream << _m_townLinkID;
    if (_m_townLinkID == TLinkableObject::s_kNoLinkID)
        writeBitset(pOStream, _m_alignments);
}

bool TAbstractRandomlyAlignedGenerator::isCustomized() const
{
    return _m_townLinkID != TLinkableObject::s_kNoLinkID || _m_alignments != ~std::bitset<kNumTownTypes>();
}

namespace {
TRandomlyAlignedGenerator::TTypeTraits aRandomlyAlignedTypeTraitsImp[TRandomlyAlignedGenerator::s_kNumTypes];
}

const TRandomlyAlignedGenerator::TTypeTraits* TRandomlyAlignedGenerator::s_akTypeTraits
    = aRandomlyAlignedTypeTraitsImp;

void TRandomlyAlignedGenerator::initializeTypeTraitsTable()
{
    for (i32 level = 0; level < s_kNumTypes; ++level)
        aRandomlyAlignedTypeTraitsImp[level].m_name =
            ResourceManager::KeepText(language::FormatText(kRandomDwellingFmtStr, level + 1));
}

TRandomlyAlignedGenerator::TRandomlyAlignedGenerator(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner), TAbstractRandomlyAlignedGenerator(objType)
{
}

TFlaggableObject* TRandomlyAlignedGenerator::getPFlaggableObject()
{
    return this;
}

const TFlaggableObject* TRandomlyAlignedGenerator::getPFlaggableObject() const
{
    return this;
}

TRandomlyAlignedGenerator::TRandomlyAlignedGenerator(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyAlignedGenerator(objType, pIStream, version)
{
}

void TRandomlyAlignedGenerator::write(TRawOStream* pOStream, i32 version) const
{
    TFlaggableObject::write(pOStream, version);
    TAbstractRandomlyAlignedGenerator::write(pOStream, version);
}

TAbstractRandomlyLeveledGenerator::TAbstractRandomlyLeveledGenerator(const TObjectType& objType)
    : TGameObject(objType), _m_minLevel(0), _m_maxLevel(s_kNumLevels - 1)
{
}

TAbstractRandomlyLeveledGenerator::TAbstractRandomlyLeveledGenerator(const TObjectType& objType,
                                                                     TRawIStream* pIStream, i32 version)
    : TGameObject(objType)
{
    i8 minLevel;
    i8 maxLevel;
    *pIStream >> minLevel >> maxLevel;
    _m_minLevel = minLevel;
    _m_maxLevel = maxLevel;
}

void TAbstractRandomlyLeveledGenerator::write(TRawOStream* pOStream, i32 version) const
{
    *pOStream << static_cast<i8>(_m_minLevel) << static_cast<i8>(_m_maxLevel);
}

void TAbstractRandomlyLeveledGenerator::setMinLevel(i32 newMinLevel)
{
    _m_minLevel = newMinLevel;
}

void TAbstractRandomlyLeveledGenerator::setMaxLevel(i32 newMaxLevel)
{
    _m_maxLevel = newMaxLevel;
}

namespace {
TRandomlyLeveledGenerator::TTypeTraits aRandomlyLeveledTypeTraitsImp[kNumTownTypes];
}

const TRandomlyLeveledGenerator::TTypeTraits* TRandomlyLeveledGenerator::s_akTypeTraits
    = aRandomlyLeveledTypeTraitsImp;

void TRandomlyLeveledGenerator::initializeTypeTraitsTable()
{
    for (i32 type = 0; type < kNumTownTypes; ++type)
        aRandomlyLeveledTypeTraitsImp[type].m_name =
            ResourceManager::KeepText(language::FormatText(kRandomTownDwellingFmtStr, TTown::s_akTypeTraits[type].m_pName));
}

TRandomlyLeveledGenerator::TRandomlyLeveledGenerator(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner), TAbstractRandomlyLeveledGenerator(objType)
{
}

TFlaggableObject* TRandomlyLeveledGenerator::getPFlaggableObject()
{
    return this;
}

const TFlaggableObject* TRandomlyLeveledGenerator::getPFlaggableObject() const
{
    return this;
}

TRandomlyLeveledGenerator::TRandomlyLeveledGenerator(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyLeveledGenerator(objType, pIStream, version)
{
}

void TRandomlyLeveledGenerator::write(TRawOStream* pOStream, i32 version) const
{
    TFlaggableObject::write(pOStream, version);
    TAbstractRandomlyLeveledGenerator::write(pOStream, version);
}

TRandomGenerator::TRandomGenerator(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner), TAbstractRandomlyAlignedGenerator(objType),
      TAbstractRandomlyLeveledGenerator(objType)
{
}

TFlaggableObject* TRandomGenerator::getPFlaggableObject()
{
    return this;
}

const TFlaggableObject* TRandomGenerator::getPFlaggableObject() const
{
    return this;
}

TRandomGenerator::TRandomGenerator(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyAlignedGenerator(objType, pIStream, version),
      TAbstractRandomlyLeveledGenerator(objType, pIStream, version)
{
}

void TRandomGenerator::write(TRawOStream* pOStream, i32 version) const
{
    TFlaggableObject::write(pOStream, version);
    TAbstractRandomlyAlignedGenerator::write(pOStream, version);
    TAbstractRandomlyLeveledGenerator::write(pOStream, version);
}

bool TRandomGenerator::isCustomized() const
{
    return TAbstractRandomlyAlignedGenerator::isCustomized() || TAbstractRandomlyLeveledGenerator::isCustomized();
}
