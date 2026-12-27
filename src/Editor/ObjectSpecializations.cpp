// The specialized map objects: generic, flaggable, mine, abandoned mine,
// garrison, playable, treasure, artifact, spell scroll, resource, sign,
// scholar, grail, shrine and witch hut, and the creature bank, monolith,
// keymaster's tent, mine and garrison name tables, filled from the game's
// text resources at start-up.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <ctype.h>
#include <string.h>
#include <algorithm>

#include "va.h"
#include "mapformat.h"
#include "artifact.h"
#include "autoarrayptr.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "retailobjecttype.h"
#include "textresource.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/RawStream.h"

const unsigned int kNumOldAbandonedMineReserved = 4;

namespace {
TCreatureBankTypeTraits aCreatureBankTypeTraitsImp[kNumCreatureBankTypes];
TMonolithTypeTraits aMonolithTypeTraitsImp[kNumMonolithTypes];
TMonolithTypeTraits aOneWayMonolithTypeTraitsImp[kNumOneWayMonolithTypes];
TMine::TTypeTraits aMineTypeTraitsImp[TMine::s_kNumMineTypes];
TGarrison::TTypeTraits aGarrisonTypeTraitsImp[TGarrison::s_kNumTypes];
TKeymasterTentTypeTraits aKeymasterTentTypeTraitsImp[kNumKeymasterTentTypes];
}

const TCreatureBankTypeTraits* akCreatureBankTypeTraits = aCreatureBankTypeTraitsImp;
const TMonolithTypeTraits* akMonolithTypeTraits = aMonolithTypeTraitsImp;
const TMonolithTypeTraits* akOneWayMonolithTypeTraits = aOneWayMonolithTypeTraitsImp;
const TKeymasterTentTypeTraits* akKeymasterTentTypeTraits = aKeymasterTentTypeTraitsImp;

void InitializeCreatureBankTypeTraitsTable()
{
    static TAutoArrayPtr<char> apCreatureBankNames;
    TResourcePtr<TSpreadsheetResource> pSpreadsheet(ResourceManager::GetSpreadsheet("crbanks.txt"));
    if (!pSpreadsheet.get())
        throw TRuntimeError();
    int row = 2;
    unsigned int namesSize = 0;
    unsigned int i;
    for (i = 0; i < kNumCreatureBankTypes; ++i) {
        namesSize += strlen(pSpreadsheet->GetRow(row)[0]) + 1;
        row += 4;
    }
    apCreatureBankNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apCreatureBankNames.get())
        throw TAllocationFailure();
    row = 2;
    char* pName = apCreatureBankNames.get();
    for (i = 0; i < kNumCreatureBankTypes; ++i) {
        const char* pText = pSpreadsheet->GetRow(row)[0];
        size_t len = strlen(pText) + 1;
        memcpy(pName, pText, len);
        aCreatureBankTypeTraitsImp[i].m_name = pName;
        pName += len;
        row += 4;
    }
}

void InitializeMonolithTypeTraitsTables()
{
    static TAutoArrayPtr<char> apMonolithNames;
    {
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("monolith.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    unsigned int namesSize = 0;
    unsigned int i;
    for (i = 0; i < kNumMonolithTypes + kNumOneWayMonolithTypes; ++i)
        namesSize += strlen(pTextResource->GetText(i)) + 1;
    apMonolithNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apMonolithNames.get())
        throw TAllocationFailure();
    char* pName = apMonolithNames.get();
    for (i = 0; i < kNumMonolithTypes + kNumOneWayMonolithTypes; ++i) {
        const char* pText = pTextResource->GetText(i);
        size_t len = strlen(pText) + 1;
        memcpy(pName, pText, len);
        pName += len;
    }
    }
    const char* pNext = apMonolithNames.get();
    unsigned int type;
    for (type = 0; type < kNumMonolithTypes; ++type) {
        aMonolithTypeTraitsImp[type].m_name = pNext;
        pNext += strlen(pNext) + 1;
    }
    for (type = 0; type < kNumOneWayMonolithTypes; ++type) {
        aOneWayMonolithTypeTraitsImp[type].m_name = pNext;
        pNext += strlen(pNext) + 1;
    }
}

void InitializeKeymasterTentTypeTraitsTable()
{
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("TentColr.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    unsigned int namesSize = 0;
    unsigned int i;
    for (i = 0; i < kNumKeymasterTentTypes; ++i)
        namesSize += strlen(pTextResource->GetText(i)) + 1;
    static TAutoArrayPtr<char> apTentColorNames(new char[namesSize]);
    if (!apTentColorNames.get())
        throw TAllocationFailure();
    char* pName = apTentColorNames.get();
    for (i = 0; i < kNumKeymasterTentTypes; ++i) {
        const char* pText = pTextResource->GetText(i);
        size_t len = strlen(pText) + 1;
        memcpy(pName, pText, len);
        aKeymasterTentTypeTraitsImp[i].m_name = pName;
        for (size_t j = 0; j < len; ++j, ++pName)
            *pName = tolower(*pName);
    }
}

TGenericObject::TGenericObject(const TObjectType& objType) : TGameObject(objType)
{
}

TGenericObject::TGenericObject(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    assert(pIStream != NULL);
}

void TGenericObject::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
}

std::string TGenericObject::getTypeName() const
{
    if (getType() == CREATURE_BANK)
        return akCreatureBankTypeTraits[getExtra()].m_name;
    return TGameObject::getTypeName();
}

TFlaggableObject::TFlaggableObject(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), _m_owner(owner)
{
    assert(_m_owner >= ePlayerNone && _m_owner < kNumPlayers);
}

TFlaggableObject::TFlaggableObject(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    assert(pIStream != NULL);
    if ((objType.getType() == GARRISON && version < MAP_FORMAT_GARRISON_DATA)
        || (objType.getType() == SHIPYARD && version < MAP_FORMAT_SHIPYARD_OWNER)) {
        _m_owner = ePlayerNone;
        return;
    }
    signed char owner;
    *pIStream >> owner;
    signed char aReserved[kNumFlaggableObjectReserved];
    *pIStream >> aReserved;
    _m_owner = TPlayer(owner);
    assert(_m_owner >= ePlayerNone && _m_owner < kNumPlayers);
}

void TFlaggableObject::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    *pOStream << static_cast<signed char>(_m_owner);
    signed char aReserved[kNumFlaggableObjectReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

const TMine::TTypeTraits* TMine::s_akMineTypeTraits = aMineTypeTraitsImp;

void TMine::initializeTypeTraitsTable()
{
    static TAutoArrayPtr<char> apMineNames;
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("minename.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    unsigned int namesSize = 0;
    unsigned int i;
    for (i = 0; i < s_kNumMineTypes; ++i)
        namesSize += strlen(pTextResource->GetText(i)) + 1;
    apMineNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apMineNames.get())
        throw TAllocationFailure();
    char* pName = apMineNames.get();
    for (i = 0; i < s_kNumMineTypes; ++i) {
        const char* pText = pTextResource->GetText(i);
        size_t len = strlen(pText) + 1;
        memcpy(pName, pText, len);
        aMineTypeTraitsImp[i].m_name = pName;
        pName += len;
    }
}

TMine::TMine(const TObjectType& objType, TPlayer owner) : TGameObject(objType), TFlaggableObject(objType, owner)
{
    assert(objType.getType() == MINE || objType.getType() == ABANDONED_MINE || objType.getType() == LIGHTHOUSE);
}

TMine::TMine(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version)
{
    assert(objType.getType() == MINE || objType.getType() == ABANDONED_MINE || objType.getType() == LIGHTHOUSE);
}

std::string TMine::getTypeName() const
{
    if (getType() == MINE || getType() == ABANDONED_MINE)
        return s_akMineTypeTraits[getExtra()].m_name;
    return TGameObject::getTypeName();
}

const std::bitset<kNumGameResourceTypes> TAbandonedMine::_s_kabDefaultPotentialResource
    = ~std::bitset<kNumGameResourceTypes>(1 << eResourceWood);

TAbandonedMine::TAbandonedMine(const TObjectType& objType)
    : TGameObject(objType), TMine(objType, ePlayerNone), _m_abPotentialResource(_s_kabDefaultPotentialResource)
{
    assert((objType.getType() == MINE || objType.getType() == ABANDONED_MINE)
           && objType.getExtra() == kNumGameResourceTypes);
}

TAbandonedMine::TAbandonedMine(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TMine(objType, ePlayerNone)
{
    assert((objType.getType() == MINE || objType.getType() == ABANDONED_MINE)
           && objType.getExtra() == kNumGameResourceTypes);
    if (version < MAP_FORMAT_ABANDONED_MINE_RESOURCES) {
        _m_abPotentialResource = _s_kabDefaultPotentialResource;
        signed char aReserved[kNumOldAbandonedMineReserved];
        *pIStream >> aReserved;
        return;
    }
    unsigned char potentialResources;
    *pIStream >> potentialResources;
    for (unsigned int type = 0; type < kNumGameResourceTypes; ++type)
        _m_abPotentialResource[type] = (potentialResources & (1 << type)) != 0;
    signed char aReserved[kNumAbandonedMineReserved];
    *pIStream >> aReserved;
}

void TAbandonedMine::setBIsPotentialResource(TGameResourceType type, bool bIsPotential)
{
    assert(type >= 0 && type < kNumGameResourceTypes && type != eResourceWood);
    _m_abPotentialResource[type] = bIsPotential;
    assert(_m_abPotentialResource.count() > 0);
}

bool TAbandonedMine::getBIsPotentialResource(TGameResourceType type) const
{
    assert(type >= 0 && type < kNumGameResourceTypes && type != eResourceWood);
    return _m_abPotentialResource[type];
}

void TAbandonedMine::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    unsigned char potentialResources = 0;
    for (unsigned int type = 0; type < kNumGameResourceTypes; ++type)
        if (_m_abPotentialResource[type])
            potentialResources |= 1 << type;
    *pOStream << potentialResources;
    signed char aReserved[kNumAbandonedMineReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

const TGarrison::TTypeTraits* TGarrison::s_akTypeTraits = aGarrisonTypeTraitsImp;

void TGarrison::initializeTypeTraitsTable()
{
    static TAutoArrayPtr<char> apGarrisonNames;
    TResourcePtr<TTextResource> pTextResource(ResourceManager::GetText("garrison.txt"));
    if (!pTextResource.get())
        throw TRuntimeError();
    unsigned int namesSize = 0;
    unsigned int i;
    for (i = 0; i < s_kNumTypes; ++i)
        namesSize += strlen(pTextResource->GetText(i)) + 1;
    apGarrisonNames = TAutoArrayPtr<char>(new char[namesSize]);
    if (!apGarrisonNames.get())
        throw TAllocationFailure();
    char* pName = apGarrisonNames.get();
    for (i = 0; i < s_kNumTypes; ++i) {
        const char* pText = pTextResource->GetText(i);
        size_t len = strlen(pText) + 1;
        memcpy(pName, pText, len);
        aGarrisonTypeTraitsImp[i].m_name = pName;
        pName += len;
    }
}

TGarrison::TGarrison(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TFlaggableObject(objType, owner), _m_bRemovableUnits(true)
{
}

TGarrison::TGarrison(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TFlaggableObject(objType, pIStream, version)
{
    assert(objType.getType() == GARRISON || objType.getType() == GARRISON2);
    if (version < MAP_FORMAT_GARRISON_DATA)
        return;
    setArmy(TArmy(pIStream, version));
    if (version >= MAP_FORMAT_GARRISON_REMOVAL_FLAG) {
        signed char bRemovableUnits;
        *pIStream >> bRemovableUnits;
        _m_bRemovableUnits = bRemovableUnits != 0;
    } else {
        _m_bRemovableUnits = true;
    }
    signed char aReserved[kNumGarrisonReserved];
    *pIStream >> aReserved;
}

void TGarrison::setArmy(const TArmy& newArmy)
{
    _m_army = newArmy;
}

bool TGarrison::isCustomized() const
{
    return !_m_bRemovableUnits
           || find_if(_m_army.begin(), _m_army.end(), bind2nd(not_equal_to<TCreatureStack>(), TCreatureStack()))
              != _m_army.end();
}

void TGarrison::write(TRawOStream* pOStream, int version) const
{
    TFlaggableObject::write(pOStream, version);
    _m_army.write(pOStream, version);
    if (version >= GAME_VERSION_AB)
        *pOStream << static_cast<signed char>(_m_bRemovableUnits);
    signed char aReserved[kNumGarrisonReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

std::string TGarrison::getTypeName() const
{
    return getTypeTraits().m_name;
}

TPlayableObject::TPlayableObject(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), _m_owner(owner)
{
    assert(_m_owner >= ePlayerNone && _m_owner < kNumPlayers);
}

TPlayableObject::TPlayableObject(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    assert(pIStream != NULL);
    signed char owner;
    *pIStream >> owner;
    _m_owner = TPlayer(owner);
    assert(_m_owner >= ePlayerNone && _m_owner < kNumPlayers);
}

void TPlayableObject::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    *pOStream << static_cast<signed char>(_m_owner);
}

void TPlayableObject::read(TRawIStream* pIStream, int version)
{
    signed char owner;
    *pIStream >> owner;
    _m_owner = TPlayer(owner);
}

TTreasure::TTreasure(const TObjectType& objType) : TGameObject(objType), _m_bCustomGuardians(false)
{
}

TTreasure::TTreasure(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), _m_bCustomGuardians(false)
{
    read(pIStream, version);
}

void TTreasure::read(TRawIStream* pIStream, int version)
{
    assert(pIStream != NULL);
    if (version < MAP_FORMAT_TREASURE_DATA)
        return;
    signed char flag;
    *pIStream >> flag;
    if (!flag)
        return;
    std::string message;
    *pIStream >> message;
    if (version <= akMapFileVersion[GAME_VERSION_ROE] && message.size() > s_kMaxMessageLen)
        message.erase(s_kMaxMessageLen);
    setMessage(message);
    *pIStream >> flag;
    if (flag) {
        _m_bCustomGuardians = true;
        setGuardians(TArmy(pIStream, version));
    }
    signed char aReserved[kNumTreasureReserved];
    *pIStream >> aReserved;
}

// Only the messages of a Restoration of Erathia map are limited to
// s_kMaxMessageLen; its readers and the dialog see to that.
void TTreasure::setMessage(const std::string& newMessage)
{
    _m_message = newMessage;
}

void TTreasure::setGuardians(const TArmy& newGuardians)
{
    _m_guardians = newGuardians;
}

void TTreasure::importText(std::istream* pIStream, EGameVersion version)
{
    assert(pIStream != NULL);
    std::string line;
    getline(*pIStream, line);
    if (line != std::string(kMessageStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (version == GAME_VERSION_ROE && line.size() > s_kMaxMessageLen)
        line.erase(s_kMaxMessageLen);
    replace(line.begin(), line.end(), '\t', '\n');
    setMessage(line);
}

bool TTreasure::isCustomized() const
{
    return !getMessage().empty() || getBCustomGuardians();
}

void TTreasure::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    if (!getMessage().empty() || getBCustomGuardians()) {
        *pOStream << static_cast<signed char>(1) << _m_message << static_cast<signed char>(_m_bCustomGuardians);
        if (_m_bCustomGuardians)
            _m_guardians.write(pOStream, version);
        signed char aReserved[kNumTreasureReserved];
        fill_n(aReserved, sizeof(aReserved), 0);
        *pOStream << aReserved;
    } else {
        *pOStream << static_cast<signed char>(0);
    }
}

void TTreasure::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    std::string message = getMessage();
    replace(message.begin(), message.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << message << '\n';
}

TGameArtifact::TGameArtifact(const TObjectType& objType) : TGameObject(objType), TTreasure(objType)
{
    assert(objType.getType() == ARTIFACT || objType.getType() == RANDOM_ARTIFACT || objType.getType() == RANDOM_ARTIFACT_1 || objType.getType() == RANDOM_ARTIFACT_2 || objType.getType() == RANDOM_ARTIFACT_3 || objType.getType() == RANDOM_ARTIFACT_4);
}

TGameArtifact::TGameArtifact(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TTreasure(objType, pIStream, version)
{
    assert(pIStream != NULL);
    assert(objType.getType() == ARTIFACT || objType.getType() == RANDOM_ARTIFACT || objType.getType() == RANDOM_ARTIFACT_1 || objType.getType() == RANDOM_ARTIFACT_2 || objType.getType() == RANDOM_ARTIFACT_3 || objType.getType() == RANDOM_ARTIFACT_4);
}

std::string TGameArtifact::getTypeName() const
{
    if (getType() == ARTIFACT)
        return akArtifactTraits[getArtifactType()].m_name;
    return TGameObject::getTypeName();
}

TSpellScroll::TSpellScroll(const TObjectType& objType)
    : TGameObject(objType), TTreasure(objType), _m_spell(eSpellMagicBolt)
{
}

TSpellScroll::TSpellScroll(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TTreasure(objType, pIStream, version)
{
    assert(objType.getType() == SPELL_SCROLL);
    assert(pIStream != NULL);
    signed char spell;
    *pIStream >> spell;
    setSpell(SpellID(spell));
    signed char aReserved[kNumSpellScrollReserved];
    *pIStream >> aReserved;
}

void TSpellScroll::setSpell(SpellID newSpell)
{
    _m_spell = newSpell;
}

bool TSpellScroll::isCustomized() const
{
    return TTreasure::isCustomized() || _m_spell != eSpellMagicBolt;
}

void TSpellScroll::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    TTreasure::write(pOStream, version);
    *pOStream << static_cast<signed char>(_m_spell);
    signed char aReserved[kNumSpellScrollReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

TGameResource::TGameResource(const TObjectType& objType)
    : TGameObject(objType), TTreasure(objType), _m_quantity(0)
{
    assert(objType.getType() == RESOURCE || objType.getType() == RANDOM_RESOURCE);
}

TGameResource::TGameResource(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TTreasure(objType, pIStream, version)
{
    assert(pIStream != NULL);
    assert(objType.getType() == RESOURCE || objType.getType() == RANDOM_RESOURCE);
    if (version >= MAP_FORMAT_TREASURE_DATA) {
        long quantity;
        *pIStream >> quantity;
        setQuantity(quantity);
        signed char aReserved[kNumGameResourceReserved];
        *pIStream >> aReserved;
    } else {
        _m_quantity = 0;
    }
}

void TGameResource::setQuantity(unsigned int newQuantity)
{
    assert(newQuantity <= s_kMaxQuantity);
    _m_quantity = newQuantity;
}

bool TGameResource::isCustomized() const
{
    return TTreasure::isCustomized() || _m_quantity != 0;
}

void TGameResource::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    TTreasure::write(pOStream, version);
    *pOStream << static_cast<long>(_m_quantity);
    signed char aReserved[kNumGameResourceReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

std::string TGameResource::getTypeName() const
{
    if (getType() == RESOURCE)
        return akGameResourceTypeTraits[getResourceType()].m_name;
    return TGameObject::getTypeName();
}

TSign::TSign(const TObjectType& objType) : TGameObject(objType)
{
    assert(objType.getType() == SIGN || objType.getType() == OCEAN_BOTTLE);
}

TSign::TSign(const TObjectType& objType, TRawIStream* pIStream, int version) : TGameObject(objType)
{
    assert(objType.getType() == SIGN || objType.getType() == OCEAN_BOTTLE);
    assert(pIStream != NULL);
    *pIStream >> _m_text;
    if (_m_text.size() > s_kMaxTextLen)
        _m_text.erase(s_kMaxTextLen);
    signed char aReserved[kNumSignReserved];
    *pIStream >> aReserved;
}

void TSign::setText(const std::string& newText)
{
    assert(newText.size() <= s_kMaxTextLen);
    _m_text = newText;
}

void TSign::importText(std::istream* pIStream, EGameVersion version)
{
    assert(pIStream != NULL);
    std::string line;
    getline(*pIStream, line);
    if (line != std::string(kMessageStr) + ':')
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line.size() > s_kMaxTextLen)
        line.erase(s_kMaxTextLen);
    replace(line.begin(), line.end(), '\t', '\n');
    setText(line);
}

void TSign::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    *pOStream << _m_text;
    signed char aReserved[kNumSignReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

void TSign::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    std::string text = getText();
    replace(text.begin(), text.end(), '\n', '\t');
    *pOStream << kMessageStr << ':' << '\n' << text << '\n';
}

TScholar::TScholar(const TObjectType& objType)
    : TGameObject(objType), _m_rewardType(eRewardRandom), _m_primarySkill(ePriSkillAttack),
      _m_secondarySkill(eSecSkillPathfinding), _m_spell(eSpellMagicBolt)
{
}

TScholar::TScholar(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), _m_primarySkill(ePriSkillAttack), _m_secondarySkill(eSecSkillPathfinding),
      _m_spell(eSpellMagicBolt)
{
    signed char rewardType;
    signed char reward;
    *pIStream >> rewardType >> reward;
    setRewardType(TRewardType(rewardType));
    switch (_m_rewardType) {
    case eRewardPrimarySkill:
        setPrimarySkill(TPrimarySkill(reward));
        break;
    case eRewardSecondarySkill:
        setSecondarySkill(TSecondarySkill(reward));
        break;
    case eRewardSpell:
        setSpell(SpellID(reward));
        break;
    }
    signed char aReserved[kNumScholarReserved];
    *pIStream >> aReserved;
}

void TScholar::setRewardType(TRewardType newRewardType)
{
    assert((newRewardType >= 0 && newRewardType < s_kNumRewardTypes) || newRewardType == eRewardRandom);
    _m_rewardType = newRewardType;
}

void TScholar::setPrimarySkill(TPrimarySkill newPrimarySkill)
{
    assert(newPrimarySkill >= 0 && newPrimarySkill < kNumPrimarySkills);
    _m_primarySkill = newPrimarySkill;
}

void TScholar::setSecondarySkill(TSecondarySkill newSecondarySkill)
{
    assert(newSecondarySkill >= 0 && newSecondarySkill < kNumSecSkills);
    _m_secondarySkill = newSecondarySkill;
}

void TScholar::setSpell(SpellID newSpell)
{
    _m_spell = newSpell;
}

void TScholar::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    signed char reward = 0;
    switch (_m_rewardType) {
    case eRewardPrimarySkill:
        reward = _m_primarySkill;
        break;
    case eRewardSecondarySkill:
        reward = _m_secondarySkill;
        break;
    case eRewardSpell:
        reward = _m_spell;
        break;
    }
    *pOStream << static_cast<signed char>(_m_rewardType) << reward;
    signed char aReserved[kNumScholarReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

THolyGrail::THolyGrail(const TObjectType& objType) : TGameObject(objType), _m_radius(0)
{
    assert(objType.getType() == HOLY_GRAIL);
}

void THolyGrail::setRadius(unsigned int newRadius)
{
    assert(newRadius <= s_kMaxRadius);
    _m_radius = newRadius;
}

THolyGrail::THolyGrail(const TObjectType& objType, TRawIStream* pIStream, int version) : TGameObject(objType)
{
    assert(objType.getType() == HOLY_GRAIL);
    assert(pIStream != NULL);
    if (version < MAP_FORMAT_GRAIL_RADIUS) {
        _m_radius = 0;
    } else {
        signed char radius;
        *pIStream >> radius;
        setRadius(radius);
        signed char aReserved[kNumHolyGrailReserved];
        *pIStream >> aReserved;
    }
}

void THolyGrail::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    *pOStream << static_cast<signed char>(_m_radius);
    signed char aReserved[kNumHolyGrailReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

TShrine::TShrine(const TObjectType& objType) : TGameObject(objType), _m_spell(eSpellNone)
{
}

void TShrine::setSpell(SpellID newSpell)
{
    assert(newSpell >= eSpellNone && newSpell < kNumSpells);
    _m_spell = newSpell;
}

TShrine::TShrine(const TObjectType& objType, TRawIStream* pIStream, int version) : TGameObject(objType)
{
    assert(objType.getType() == SHRINE1 || objType.getType() == SHRINE2 || objType.getType() == SHRINE3);
    assert(pIStream != NULL);
    if (version < MAP_FORMAT_SHRINE_SPELL) {
        _m_spell = eSpellNone;
    } else {
        signed char spell;
        *pIStream >> spell;
        assert(spell >= eSpellNone && spell < kNumSpells);
        int newSpell = spell;
        if (newSpell != eSpellNone
            && (akSpellTraits[newSpell].m_level != getSpellLevel()
                || (akSpellTraits[newSpell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
                || akSpellTraits[newSpell].m_school == const_invalid_school))
            newSpell = eSpellNone;
        setSpell(SpellID(newSpell));
        signed char aReserved[kNumShrineReserved];
        *pIStream >> aReserved;
    }
}

int TShrine::getSpellLevel() const
{
    switch (getType()) {
    case SHRINE1:
        return 1;
    case SHRINE2:
        return 2;
    case SHRINE3:
        return 3;
    }
    return 0;
}

bool TShrine::isCustomized() const
{
    return _m_spell != eSpellNone;
}

void TShrine::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    *pOStream << static_cast<signed char>(_m_spell);
    signed char aReserved[kNumShrineReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

const std::bitset<kNumSecSkills> TWitchHut::_s_kabDefaultPotentialSkill
    = ~(std::bitset<kNumSecSkills>(1) << eSecSkillNecromancy)
    & ~(std::bitset<kNumSecSkills>(1) << eSecSkillLeadership);

TWitchHut::TWitchHut(const TObjectType& objType)
    : TGameObject(objType), _m_abPotentialSkill(_s_kabDefaultPotentialSkill)
{
}

TWitchHut::TWitchHut(const TObjectType& objType, TRawIStream* pIStream, int version) : TGameObject(objType)
{
    if (version >= MAP_FORMAT_WITCH_HUT_SKILLS)
        readBitset(pIStream, _m_abPotentialSkill);
    else
        _m_abPotentialSkill = _s_kabDefaultPotentialSkill;
}

void TWitchHut::setPotentialSkills(const std::bitset<kNumSecSkills>& newSkills)
{
    _m_abPotentialSkill = newSkills;
}

bool TWitchHut::isCustomized() const
{
    return _m_abPotentialSkill != _s_kabDefaultPotentialSkill;
}

void TWitchHut::write(TRawOStream* pOStream, int version) const
{
    if (version >= GAME_VERSION_AB) {
        unsigned char aByte[(kNumSecSkills + 7) / 8];
        std::fill_n(aByte, sizeof(aByte), 0);
        for (unsigned int i = 0; i < kNumSecSkills; i++)
            if (_m_abPotentialSkill.test(i))
                aByte[i / 8] |= 1 << (i % 8);
        *pOStream << aByte;
    }
}
