// The creature generators: the plain dwellings and the Armageddon's Blade
// random dwellings, whose alignment follows a town or a set of town types
// and whose level is drawn from a range. The name tables are filled at
// start-up: the generators' from crgen1.txt and crgen4.txt, the random
// dwellings' from the editor's format strings.
#include "Editor/common.h"
#include "terrain.h"

#include <string.h>
#include <algorithm>

#include "va.h"
#include "autoarrayptr.h"
#include "mapformat.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/BitsetIterator.h"
#include "Editor/FormattedStdString.h"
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
    {
        static TAutoArrayPtr<char> apGenerator1Names;
        TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("crgen1.txt"));
        if (!pTextResource.get())
            throw TRuntimeError();
        unsigned int namesSize = 0;
        unsigned int i;
        for (i = 0; i < s_kNumGenerator1Types; ++i)
            namesSize += strlen(pTextResource->GetText(i)) + 1;
        apGenerator1Names = TAutoArrayPtr<char>(new char[namesSize]);
        if (!apGenerator1Names.get())
            throw TAllocationFailure();
        char* pName = apGenerator1Names.get();
        for (i = 0; i < s_kNumGenerator1Types; ++i) {
            const char* pText = pTextResource->GetText(i);
            size_t len = strlen(pText) + 1;
            memcpy(pName, pText, len);
            aGenerator1TypeTraitsImp[i].m_name = pName;
            pName += len;
        }
    }
    {
        static TAutoArrayPtr<char> apGenerator4Names;
        TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("crgen4.txt"));
        if (!pTextResource.get())
            throw TRuntimeError();
        unsigned int namesSize = 0;
        unsigned int i;
        for (i = 0; i < s_kNumGenerator4Types; ++i)
            namesSize += strlen(pTextResource->GetText(i)) + 1;
        apGenerator4Names = TAutoArrayPtr<char>(new char[namesSize]);
        if (!apGenerator4Names.get())
            throw TAllocationFailure();
        char* pName = apGenerator4Names.get();
        for (i = 0; i < s_kNumGenerator4Types; ++i) {
            const char* pText = pTextResource->GetText(i);
            size_t len = strlen(pText) + 1;
            memcpy(pName, pText, len);
            aGenerator4TypeTraitsImp[i].m_name = pName;
            pName += len;
        }
    }
}

TGenerator::TGenerator(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner)
{
    if (!getGeneratorTypeTraits().m_bFlaggable)
        setOwner(ePlayerNone);
}

TGenerator::TGenerator(const TObjectType& objType, TRawIStream* pIStream, int version)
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

std::string TGenerator::getTypeName() const
{
    return getGeneratorTypeTraits().m_name;
}

TAbstractRandomlyAlignedGenerator::TAbstractRandomlyAlignedGenerator(const TObjectType& objType)
    : TGameObject(objType), _m_townLinkID(TLinkableObject::s_kNoLinkID),
      _m_alignments(std::bitset<kNumTownTypes>().set())
{
}

TAbstractRandomlyAlignedGenerator::TAbstractRandomlyAlignedGenerator(const TObjectType& objType,
                                                                     TRawIStream* pIStream, int version)
    : TGameObject(objType), _m_alignments(std::bitset<kNumTownTypes>().set())
{
    unsigned int townLinkID;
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

void TAbstractRandomlyAlignedGenerator::write(TRawOStream* pOStream, int version) const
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
    static TAutoArrayPtr<char> apAlignedNames;
    unsigned int namesSize = 0;
    int level;
    for (level = 0; level < s_kNumTypes; ++level)
        namesSize += TFormattedStdString(kRandomDwellingFmtStr, level + 1).length() + 1;
    apAlignedNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apAlignedNames.get())
        throw TAllocationFailure();
    char* pName = apAlignedNames.get();
    for (level = 0; level < s_kNumTypes; ++level) {
        TFormattedStdString name(kRandomDwellingFmtStr, level + 1);
        memcpy(pName, name.c_str(), name.length() + 1);
        aRandomlyAlignedTypeTraitsImp[level].m_name = pName;
        pName += name.length() + 1;
    }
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

TRandomlyAlignedGenerator::TRandomlyAlignedGenerator(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyAlignedGenerator(objType, pIStream, version)
{
}

void TRandomlyAlignedGenerator::write(TRawOStream* pOStream, int version) const
{
    TFlaggableObject::write(pOStream, version);
    TAbstractRandomlyAlignedGenerator::write(pOStream, version);
}

TAbstractRandomlyLeveledGenerator::TAbstractRandomlyLeveledGenerator(const TObjectType& objType)
    : TGameObject(objType), _m_minLevel(0), _m_maxLevel(s_kNumLevels - 1)
{
}

TAbstractRandomlyLeveledGenerator::TAbstractRandomlyLeveledGenerator(const TObjectType& objType,
                                                                     TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    signed char minLevel;
    signed char maxLevel;
    *pIStream >> minLevel >> maxLevel;
    _m_minLevel = minLevel;
    _m_maxLevel = maxLevel;
}

void TAbstractRandomlyLeveledGenerator::write(TRawOStream* pOStream, int version) const
{
    *pOStream << static_cast<signed char>(_m_minLevel) << static_cast<signed char>(_m_maxLevel);
}

void TAbstractRandomlyLeveledGenerator::setMinLevel(int newMinLevel)
{
    _m_minLevel = newMinLevel;
}

void TAbstractRandomlyLeveledGenerator::setMaxLevel(int newMaxLevel)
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
    static TAutoArrayPtr<char> apLeveledNames;
    unsigned int namesSize = 0;
    int type;
    for (type = 0; type < kNumTownTypes; ++type)
        namesSize += TFormattedStdString(kRandomTownDwellingFmtStr, TTown::s_akTypeTraits[type].m_pName).length() + 1;
    apLeveledNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apLeveledNames.get())
        throw TAllocationFailure();
    char* pName = apLeveledNames.get();
    for (type = 0; type < kNumTownTypes; ++type) {
        TFormattedStdString name(kRandomTownDwellingFmtStr, TTown::s_akTypeTraits[type].m_pName);
        memcpy(pName, name.c_str(), name.length() + 1);
        aRandomlyLeveledTypeTraitsImp[type].m_name = pName;
        pName += name.length() + 1;
    }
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

TRandomlyLeveledGenerator::TRandomlyLeveledGenerator(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyLeveledGenerator(objType, pIStream, version)
{
}

void TRandomlyLeveledGenerator::write(TRawOStream* pOStream, int version) const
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

TRandomGenerator::TRandomGenerator(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version),
      TAbstractRandomlyAlignedGenerator(objType, pIStream, version),
      TAbstractRandomlyLeveledGenerator(objType, pIStream, version)
{
}

void TRandomGenerator::write(TRawOStream* pOStream, int version) const
{
    TFlaggableObject::write(pOStream, version);
    TAbstractRandomlyAlignedGenerator::write(pOStream, version);
    TAbstractRandomlyLeveledGenerator::write(pOStream, version);
}

bool TRandomGenerator::isCustomized() const
{
    return TAbstractRandomlyAlignedGenerator::isCustomized() || TAbstractRandomlyLeveledGenerator::isCustomized();
}
