// Hero.cpp - the heroes: the hero prototypes and their binary form, the
// hero, class and secondary skill tables, and the heroes on the map:
// placeholders, random heroes, specific heroes and prisons.
//
// The Windows editors read a hero by the map's version and write it by the
// edition; Armageddon's Blade added the link id, the biography and the
// sex, Shadow of Death the spells and primary skills.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <functional>
// <iostream>'s two header statics (ios_base::Init _Ios_init, _Winit _Wios_init) are constructed,
// behind the ten terrain.h masks and ahead of this file's own initializers.
#include <iostream>

#include "herotraits.h"
#include "resourceptr.h"
#include "sskilltraits.h"
#include "textresource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/RawStream.h"
#include "mapformat.h"
#include "Editor/RawStreamWriteValue.h"

namespace {
TObjectTypeTable aHeroObjType(kNumHeroClasses + 1);

THero::TTraits aHeroTraitsImp[kNumHeroes];
// The row's implicit destructor, a tail jump to its prototype handle's.

THero::TClassTraits aHeroClassTraitsImp[kNumHeroClasses + 1] = {
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassKnight], eTownCastle),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassCleric], eTownCastle),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassRanger], eTownRampart),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassDruid], eTownRampart),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassAlchemist], eTownTower),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassWizard], eTownTower),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassPagan], eTownInferno),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassHeretic], eTownInferno),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassDeathKnight], eTownNecropolis),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassNecromancer], eTownNecropolis),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassOverlord], eTownDungeon),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassWarlock], eTownDungeon),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassBarbarian], eTownStronghold),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassBattleMage], eTownStronghold),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassBeastmaster], eTownFortress),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassWitch], eTownFortress),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassPlaneswalker], eTownConflux),
    THero::TClassTraits(aHeroObjType.m_objectTypes[eClassElementalist], eTownConflux),
    THero::TClassTraits(aHeroObjType.m_objectTypes[kNumHeroClasses], kNumTownTypes)
};
// The class row's implicit destructor destroys its hero set.

THero::TSecondarySkillTraits aHeroSecondarySkillTraitsImp[kNumSecSkills];
}

THero::TTraits* THero::s_akTraits = aHeroTraitsImp;
THero::TClassTraits* THero::s_akClassTraits = aHeroClassTraitsImp;
THero::TSecondarySkillTraits* THero::s_akSecondarySkillTraits = aHeroSecondarySkillTraitsImp;

// The count comes through readValue<long>.
void THeroPrototype::TSecondarySkills::read(TRawIStream* pIStream, int version)
{
    for (unsigned int count = readValue<long>(*pIStream); count > 0; count--) {
        signed char skill;
        signed char mastery;
        *pIStream >> skill;
        *pIStream >> mastery;
        insert(value_type(TSecondarySkill(skill), TSkillMastery(mastery)));
    }
}

void THeroPrototype::TSecondarySkills::write(TRawOStream* pOStream, int version) const
{
    *pOStream << static_cast<long>(size());
    for (const_iterator iter = begin(); iter != end(); ++iter) {
        writeValue<signed char>(*pOStream, iter->first);
        writeValue<signed char>(*pOStream, iter->second);
    }
}

void THeroPrototype::TArtifactContainer::setSlot(TArtifactSlot slot, TArtifact artifact)
{
    _m_aSlot[slot] = artifact;
}

void THeroPrototype::TArtifactContainer::read(TRawIStream* pIStream, int version)
{
    int numSlots = kNumRoEArtifactSlots + (version >= MAP_FORMAT_FIFTH_MISC_SLOT ? 1 : 0);
    for (int slot = 0; slot < numSlots; slot++) {
        int artifact;
        if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
            short value;
            *pIStream >> value;
            artifact = value;
        } else {
            signed char value;
            *pIStream >> value;
            artifact = value;
        }
        if (artifact != eArtifactNone)
            _m_aSlot[slot] = TArtifact(artifact);
    }
    for (unsigned int count = readValue<short>(*pIStream); count > 0; count--) {
        int artifact;
        if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
            short value;
            *pIStream >> value;
            artifact = value;
        } else {
            signed char value;
            *pIStream >> value;
            artifact = value;
        }
        _m_backpack.insert(TArtifact(artifact));
    }
}

void THeroPrototype::TArtifactContainer::write(TRawOStream* pOStream, int version) const
{
    int numSlots = kNumRoEArtifactSlots + (version >= GAME_VERSION_SOD ? 1 : 0);
    for (int slot = 0; slot < numSlots; slot++) {
        TArtifact artifact = _m_aSlot[slot];
        if (version >= GAME_VERSION_AB)
            *pOStream << static_cast<short>(artifact);
        else
            *pOStream << static_cast<signed char>(artifact);
    }
    *pOStream << static_cast<short>(_m_backpack.size());
    for (std::multiset<TArtifact>::const_iterator iter = _m_backpack.begin(); iter != _m_backpack.end(); ++iter) {
        if (version >= GAME_VERSION_AB)
            *pOStream << static_cast<short>(*iter);
        else
            *pOStream << static_cast<signed char>(*iter);
    }
}

void THeroPrototype::TSpells::read(TRawIStream* pIStream, int version)
{
    readBitset(pIStream, *this);
}

void THeroPrototype::TSpells::write(TRawOStream* pOStream, int version) const
{
    writeBitset(pOStream, *this);
}

void THeroPrototype::TPrimarySkills::read(TRawIStream* pIStream, int version)
{
    for (unsigned int i = 0; i < kNumPrimarySkills; i++) {
        unsigned char value;
        *pIStream >> value;
        (*this)[i] = value;
    }
}

void THeroPrototype::TPrimarySkills::write(TRawOStream* pOStream, int version) const
{
    for (unsigned int i = 0; i < kNumPrimarySkills; i++)
        *pOStream << static_cast<unsigned char>((*this)[i]);
}

void THeroPrototype::setName(const std::string& newName)
{
    assert(newName.size() <= s_kMaxNameLen);
    assert(newName.find('\n') == std::string::npos);
    assert(newName.find('\t') == std::string::npos);
    if (newName != getName())
        _m_pImpl->m_name = newName;
}

void THeroPrototype::setBiography(const std::string& newBiography)
{
    if (newBiography != getBiography())
        _m_pImpl->m_biography = newBiography;
}

void THeroPrototype::setSecondarySkills(const TSecondarySkills& newSecondarySkills)
{
    assert(newSecondarySkills.size() <= s_kMaxSecSkills);
    if (newSecondarySkills != getSecondarySkills())
        *_m_pImpl->m_pSecondarySkills = newSecondarySkills;
}

void THeroPrototype::setArtifacts(const TArtifactContainer& newArtifacts)
{
    assert(newArtifacts.getBackpack().size() <= s_kMaxBackpackSize);
    if (newArtifacts != getArtifacts())
        *_m_pImpl->m_pArtifacts = newArtifacts;
}

void THeroPrototype::setSpells(const TSpells& newSpells)
{
    if (newSpells != getSpells())
        _m_pImpl->m_spells = newSpells;
}

void THeroPrototype::setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills)
{
    const TArray<unsigned int, kNumPrimarySkills>& current = getPrimarySkills();
    if (!(newPrimarySkills == current))
        _m_pImpl->m_aPrimarySkill = newPrimarySkills;
}

void THeroPrototype::setSex(int newSex)
{
    if (newSex != getSex())
        _m_pImpl->m_sex = newSex;
}

void THeroPrototype::setPortrait(int newPortrait)
{
    if (newPortrait != getPortrait())
        _m_pImpl->m_portrait = newPortrait;
}

void THeroPrototype::setExperience(int newExperience)
{
    if (newExperience != getExperience())
        _m_pImpl->m_experience = newExperience;
}

void THeroPrototype::setAvailability(const TPlayerMask& newAvailability)
{
    if (newAvailability != getAvailability())
        _m_pImpl->m_availability = newAvailability;
}

bool operator==(const THeroPrototype& lhs, const THeroPrototype& rhs)
{
    return lhs._m_pImpl.get() == rhs._m_pImpl.get()
           || ((lhs._m_pImpl->m_pSecondarySkills.get() == rhs._m_pImpl->m_pSecondarySkills.get()
                || *lhs._m_pImpl->m_pSecondarySkills == *rhs._m_pImpl->m_pSecondarySkills)
               && (lhs._m_pImpl->m_pArtifacts.get() == rhs._m_pImpl->m_pArtifacts.get()
                   || *lhs._m_pImpl->m_pArtifacts == *rhs._m_pImpl->m_pArtifacts)
               && lhs._m_pImpl->m_name == rhs._m_pImpl->m_name
               && lhs._m_pImpl->m_biography == rhs._m_pImpl->m_biography
               && lhs._m_pImpl->m_spells == rhs._m_pImpl->m_spells
               && lhs._m_pImpl->m_aPrimarySkill == rhs._m_pImpl->m_aPrimarySkill
               && lhs._m_pImpl->m_sex == rhs._m_pImpl->m_sex && lhs._m_pImpl->m_portrait == rhs._m_pImpl->m_portrait
               && lhs._m_pImpl->m_experience == rhs._m_pImpl->m_experience
               && lhs._m_pImpl->m_availability == rhs._m_pImpl->m_availability);
}

namespace {
// Each hero's prototype from the game's hero table, its biography from
// HeroBios.txt, and the class tables' names and heroes. TPrimarySkills
// preserves the base-array construction and cleanup around std::copy. The
// starting spell and the edition flags go through bitset subscript proxies.
void initializeTraitsTable()
{
    aHeroObjType.load("heroes.txt");
    assert(aHeroObjType.size() == kNumHeroClasses + 1);
    for (int heroClass = 0; heroClass < kNumHeroClasses; heroClass++)
        aHeroClassTraitsImp[heroClass].m_name = akHeroClassTraits[heroClass].m_name;
    aHeroClassTraitsImp[kNumHeroClasses].m_name = kRandomStr;
    TResourcePtr<TTextResource> pBiographies(ResourceManager::GetText("HeroBios.txt"));
    if (!pBiographies.get())
        throw TRuntimeError();
    for (THeroID heroID = THeroID(0); heroID < kNumHeroes; heroID = THeroID(heroID + 1)) {
        THero::TTraits& traits = aHeroTraitsImp[heroID];
        const THeroTraits& heroTraits = akHeroTraits[heroID];
        static_cast<void>(heroTraits.m_class < kNumHeroClasses);
        traits.m_class = heroTraits.m_class;
        traits.m_prototype.setName(heroTraits.m_name);
        traits.m_prototype.setBiography(pBiographies->GetText(heroID));
        traits.m_prototype.setSex(heroTraits.m_sex);
        traits.m_prototype.setPortrait(heroID);
        traits.m_bSpecial = heroTraits.m_special;
        if (heroTraits.m_1stSkill != eSecSkillNone) {
            THeroPrototype::TSecondarySkills secondarySkills;
            secondarySkills.insert(std::make_pair(heroTraits.m_1stSkill, heroTraits.m_1stSkillLevel));
            if (heroTraits.m_2ndSkill != eSecSkillNone)
                secondarySkills.insert(std::make_pair(heroTraits.m_2ndSkill, heroTraits.m_2ndSkillLevel));
            traits.m_prototype.setSecondarySkills(secondarySkills);
        }
        if (heroTraits.m_startsWithSpellbook) {
            THeroPrototype::TArtifactContainer artifacts;
            artifacts.setSlot(eArtifactSlotSpellbook, eArtifactSpellbook);
            traits.m_prototype.setArtifacts(artifacts);
        }
        if (heroTraits.m_startingSpell != eSpellNone) {
            THeroPrototype::TSpells spells;
            spells[heroTraits.m_startingSpell] = true;
            traits.m_prototype.setSpells(spells);
        }
        {
            const THeroClassTraits& classTraits = akHeroClassTraits[heroTraits.m_class];
            THeroPrototype::TPrimarySkills aPrimarySkill;
            std::copy(classTraits.m_initialPrimarySkill, classTraits.m_initialPrimarySkill + kNumPrimarySkills,
                      aPrimarySkill.begin());
            traits.m_prototype.setPrimarySkills(aPrimarySkill);
        }
        std::bitset<kNumGameVersions> gameVersions;
        gameVersions[GAME_VERSION_ROE] = heroTraits.m_availableInOriginal;
        // The game's table has one expansion flag, for both later editions.
        gameVersions[GAME_VERSION_AB] = heroTraits.m_availableInExpansion;
        gameVersions[GAME_VERSION_SOD] = heroTraits.m_availableInExpansion;
        traits.m_gameVersions = gameVersions;
        aHeroClassTraitsImp[heroTraits.m_class].m_heroes.insert(heroID);
    }
}
}

TBasicHero::TBasicHero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TPlayableObject(objType, owner)
{
}

TBasicHero::TBasicHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TPlayableObject(objType, pIStream, version)
{
}

THeroID TBasicHero::getHeroID() const
{
    return eHeroNone;
}

THeroPlaceholder::THeroPlaceholder(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TBasicHero(objType, owner), _m_powerRank(s_kMinPowerRank), _m_heroID(eHeroNone)
{
}

THeroPlaceholder::THeroPlaceholder(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TBasicHero(objType, pIStream, version)
{
    unsigned char heroID;
    *pIStream >> heroID;
    _m_heroID = heroID != HERO_ID_NONE_BYTE ? THeroID(heroID) : eHeroNone;
    if (!hasHeroID()) {
        signed char powerRank;
        *pIStream >> powerRank;
        _m_powerRank = powerRank;
    }
}

THeroID THeroPlaceholder::getHeroID() const
{
    return _m_heroID;
}

void THeroPlaceholder::setHeroID(THeroID newHeroID)
{
    _m_heroID = newHeroID;
}

void THeroPlaceholder::setPowerRank(unsigned int newPowerRank)
{
    _m_powerRank = newPowerRank;
}

bool THeroPlaceholder::isCustomized() const
{
    return getHeroID() != eHeroNone || _m_powerRank != s_kMinPowerRank;
}

void THeroPlaceholder::write(TRawOStream* pOStream, int version) const
{
    TPlayableObject::write(pOStream, version);
    *pOStream << static_cast<unsigned char>(_m_heroID);
    if (getHeroID() == eHeroNone)
        *pOStream << static_cast<signed char>(_m_powerRank);
}

void THero::initialize()
{
    assert(kRandomStr != NULL);
    assert(kUnknownStr != NULL);
    initializeTraitsTable();
    InitializePrimarySkillTraitsTable();
    for (unsigned int skill = 0; skill < kNumSecSkills; skill++)
        aHeroSecondarySkillTraitsImp[skill].m_name = akSSkillTraits[skill].m_name;
    InitializeSkillMasteryTraitsTable();
}

THero::TPrimarySkillTraits* THero::s_akPrimarySkillTraits = akHeroPrimarySkillTraits,
                          * THero::s_akSkillMasteryTraits = akHeroSkillMasteryTraits;

THero::THero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TLinkableObject(objType), TBasicHero(objType, owner),
      _m_bCustomName(false), _m_bCustomPortrait(false), _m_bCustomSecondarySkills(false),
      _m_bCustomArmy(false), _m_bCustomArtifacts(false), _m_bCustomBiography(false),
      _m_bCustomSpells(false), _m_bCustomPrimarySkills(false), _m_bCustomExperience(false),
      _m_portrait(0), _m_aPrimarySkill(0), _m_experience(0), _m_bGroupedFormation(false),
      _m_patrolRadius(MAP_HERO_NO_PATROL), _m_sex(MAP_HERO_DEFAULT_SEX)
{
}

void THero::read(TRawIStream* pIStream, int version)
{
    if (version >= MAP_FORMAT_OBJECT_LINKS)
        TLinkableObject::read(pIStream, version);
    TPlayableObject::read(pIStream, version);
    unsigned char heroID;
    *pIStream >> heroID;
    setStoredHeroID(heroID);
    signed char flag;
    *pIStream >> flag;
    _m_bCustomName = flag != 0;
    if (_m_bCustomName) {
        std::string name;
        *pIStream >> name;
        setName(name);
    }
    if (version >= MAP_FORMAT_HERO_EXPERIENCE_FLAG) {
        *pIStream >> flag;
        _m_bCustomExperience = flag != 0;
        if (_m_bCustomExperience) {
            long experience = readValue<long>(*pIStream);
            setExperience(experience);
        } else if (version == MAP_FORMAT_HERO_EXPERIENCE_FLAG) {
            // Only format 23 keeps the experience field when the flag is clear.
            long experience = readValue<long>(*pIStream);
        }
    } else {
        long experience = readValue<long>(*pIStream);
        _m_bCustomExperience = experience != 0;
        if (_m_bCustomExperience)
            setExperience(experience);
    }
    *pIStream >> flag;
    _m_bCustomPortrait = flag != 0;
    if (_m_bCustomPortrait) {
        unsigned char portrait;
        *pIStream >> portrait;
        // Conflux heroes took the two RoE campaign slots. write() reverses the mapping.
        if (version < MAP_FORMAT_CONFLUX_PORTRAITS) {
            if (portrait == ROE_CATHERINE_ID)
                portrait = eHeroCatherine;
            else if (portrait == ROE_SECOND_SPECIAL_ID)
                portrait = GENERAL_KENDAL_PORTRAIT;
        }
        setPortrait(portrait);
    }
    *pIStream >> flag;
    _m_bCustomSecondarySkills = flag != 0;
    if (_m_bCustomSecondarySkills)
        setSecondarySkills(THeroPrototype::TSecondarySkills(pIStream, version));
    *pIStream >> flag;
    _m_bCustomArmy = flag != 0;
    if (_m_bCustomArmy)
        setArmy(TArmy(pIStream, version));
    signed char bGroupedFormation;
    *pIStream >> bGroupedFormation;
    setBGroupedFormation(bGroupedFormation != 0);
    *pIStream >> flag;
    _m_bCustomArtifacts = flag != 0;
    if (_m_bCustomArtifacts)
        setArtifacts(THeroPrototype::TArtifactContainer(pIStream, version));
    signed char patrolRadius;
    *pIStream >> patrolRadius;
    setPatrol(patrolRadius);
    if (version >= MAP_FORMAT_HERO_PROFILE) {
        *pIStream >> flag;
        _m_bCustomBiography = flag != 0;
        if (_m_bCustomBiography) {
            std::string biography;
            *pIStream >> biography;
            setBiography(biography);
        }
        setSex(readValue<signed char>(*pIStream));
        if (version >= MAP_FORMAT_HERO_SPELLS_AND_SKILLS) {
            *pIStream >> flag;
            _m_bCustomSpells = flag != 0;
            if (_m_bCustomSpells) {
                std::bitset<kNumSpells> spells;
                readBitset(pIStream, spells);
                setSpells(spells);
            }
        } else {
            signed char spell;
            *pIStream >> spell;
            int startingSpell = spell;
            _m_bCustomSpells = startingSpell != MAP_HERO_DEFAULT_SPELL;
            if (_m_bCustomSpells) {
                std::bitset<kNumSpells> spells;
                if (startingSpell != eSpellNone)
                    spells.set(startingSpell);
                setSpells(spells);
            }
        }
    }
    if (version >= MAP_FORMAT_HERO_SPELLS_AND_SKILLS) {
        *pIStream >> flag;
        _m_bCustomPrimarySkills = flag != 0;
        if (_m_bCustomPrimarySkills)
            setPrimarySkills(THeroPrototype::TPrimarySkills(pIStream, version));
    }
    signed char aReserved[kNumHeroReserved];
    *pIStream >> aReserved;
}

void THero::setName(const std::string& newName)
{
    _m_name = newName;
}

void THero::setPortrait(int newPortrait)
{
    _m_portrait = newPortrait;
}

void THero::setSecondarySkills(const THeroPrototype::TSecondarySkills& newSecondarySkills)
{
    _m_secondarySkills = newSecondarySkills;
}

void THero::setArmy(const TArmy& newArmy)
{
    _m_army = newArmy;
}

void THero::setArtifacts(const THeroPrototype::TArtifactContainer& newArtifacts)
{
    _m_artifacts = newArtifacts;
}

void THero::setBiography(const std::string& newBiography)
{
    _m_biography = newBiography;
}

void THero::setSpells(const std::bitset<kNumSpells>& newSpells)
{
    _m_spells = newSpells;
}

void THero::setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills)
{
    _m_aPrimarySkill = newPrimarySkills;
}

void THero::setExperience(int newExperience)
{
    assert(newExperience >= 0 && newExperience <= s_kMaxExperience);
    _m_experience = newExperience;
}

void THero::setSex(int newSex)
{
    _m_sex = newSex;
}

void THero::importText(std::istream* pIStream, EGameVersion version)
{
    assert(pIStream != NULL);
    std::string line;
    if (_m_bCustomName) {
        getline(*pIStream, line);
        if (line != std::string(kNameStr) + ':')
            throw TImportTextFailure();
        getline(*pIStream, line);
        if (line.size() > THeroPrototype::s_kMaxNameLen)
            line.erase(THeroPrototype::s_kMaxNameLen);
        replace(line.begin(), line.end(), '\t', ' ');
        // Retail bug: isspace receives each char sign-extended (Rumor.cpp).
        if (_m_bCustomName && find_if(line.begin(), line.end(), not1(ptr_fun(isspace))) == line.end())
            throw TImportTextFailure();
        setName(line);
    }
    if (version >= GAME_VERSION_AB && _m_bCustomBiography) {
        getline(*pIStream, line);
        if (line != std::string(kBiographyStr) + ':')
            throw TImportTextFailure();
        getline(*pIStream, line);
        replace(line.begin(), line.end(), '\t', '\n');
        _m_biography = line;
    }
}

bool THero::getBHasArtifact(TArtifact whichArtifact) const
{
    if (!_m_bCustomArtifacts)
        return false;
    const THeroPrototype::TArtifactContainer& artifacts = getArtifacts();
    for (unsigned int slot = 0; slot < kNumArtifactSlots; slot++)
        if (artifacts.getSlot(TArtifactSlot(slot)) == whichArtifact)
            return true;
    const std::multiset<TArtifact>& backpack = artifacts.getBackpack();
    return find(backpack.begin(), backpack.end(), whichArtifact) != backpack.end();
}

bool THero::isCustomized() const
{
    return _m_bCustomName || _m_bCustomPortrait || _m_bCustomSecondarySkills || _m_bCustomArmy
           || _m_bCustomArtifacts || _m_bCustomBiography || _m_bCustomSpells || _m_bCustomPrimarySkills
           || _m_bCustomExperience || _m_bGroupedFormation
           || _m_patrolRadius != MAP_HERO_NO_PATROL || _m_sex != MAP_HERO_DEFAULT_SEX;
}

void THero::write(TRawOStream* pOStream, int version) const
{
    if (version >= GAME_VERSION_AB)
        TLinkableObject::write(pOStream, version);
    TPlayableObject::write(pOStream, version);
    *pOStream << getStoredHeroID();
    *pOStream << static_cast<signed char>(_m_bCustomName);
    if (_m_bCustomName)
        *pOStream << _m_name;
    if (version >= GAME_VERSION_SOD) {
        *pOStream << static_cast<signed char>(_m_bCustomExperience);
        if (_m_bCustomExperience)
            *pOStream << static_cast<long>(_m_experience);
    } else {
        int experience;
        if (_m_bCustomExperience)
            experience = _m_experience;
        else
            experience = 0;
        *pOStream << static_cast<long>(experience);
    }
    *pOStream << static_cast<signed char>(_m_bCustomPortrait);
    if (_m_bCustomPortrait) {
        int portrait = _m_portrait;
        if (version == GAME_VERSION_ROE) {
            if (portrait == eHeroCatherine)
                portrait = ROE_CATHERINE_ID;
            else if (portrait == GENERAL_KENDAL_PORTRAIT)
                portrait = ROE_SECOND_SPECIAL_ID;
        }
        *pOStream << static_cast<unsigned char>(portrait);
    }
    *pOStream << static_cast<signed char>(_m_bCustomSecondarySkills);
    if (_m_bCustomSecondarySkills)
        _m_secondarySkills.write(pOStream, version);
    *pOStream << static_cast<signed char>(_m_bCustomArmy);
    if (_m_bCustomArmy)
        _m_army.write(pOStream, version);
    *pOStream << static_cast<signed char>(_m_bGroupedFormation);
    *pOStream << static_cast<signed char>(_m_bCustomArtifacts);
    if (_m_bCustomArtifacts)
        _m_artifacts.write(pOStream, version);
    *pOStream << static_cast<signed char>(getPatrol());
    if (version >= GAME_VERSION_AB) {
        *pOStream << static_cast<signed char>(_m_bCustomBiography);
        if (_m_bCustomBiography)
            *pOStream << _m_biography;
        *pOStream << static_cast<signed char>(_m_sex);
        if (version >= GAME_VERSION_SOD) {
            *pOStream << static_cast<signed char>(_m_bCustomSpells);
            if (_m_bCustomSpells)
                writeBitset(pOStream, _m_spells);
        } else if (_m_bCustomSpells) {
            if (_m_spells.none()) {
                *pOStream << static_cast<signed char>(eSpellNone);
            } else {
                unsigned int spell = 0;
                while (!_m_spells.test(spell))
                    spell++;
                *pOStream << static_cast<signed char>(spell);
            }
        } else {
            *pOStream << static_cast<signed char>(MAP_HERO_DEFAULT_SPELL);
        }
    }
    if (version >= GAME_VERSION_SOD) {
        *pOStream << static_cast<signed char>(_m_bCustomPrimarySkills);
        if (_m_bCustomPrimarySkills)
            for (unsigned int i = 0; i < kNumPrimarySkills; i++)
                *pOStream << static_cast<unsigned char>(_m_aPrimarySkill[i]);
    }
    signed char aReserved[kNumHeroReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

void THero::exportText(std::ostream* pOStream, EGameVersion version) const
{
    assert(pOStream != NULL);
    if (_m_bCustomName)
        *pOStream << kNameStr << ':' << '\n' << getName() << '\n';
    if (version >= GAME_VERSION_AB && _m_bCustomBiography) {
        std::string biography = _m_biography;
        replace(biography.begin(), biography.end(), '\n', '\t');
        *pOStream << kBiographyStr << ':' << '\n' << biography << '\n';
    }
}

TRandomHero::TRandomHero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), THero(objType, owner)
{
}

TRandomHero::TRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), THero(objType, ePlayerNone)
{
    read(pIStream, version);
}

// A random hero has no stored id to take.
void TRandomHero::setStoredHeroID(unsigned char heroID)
{
}

unsigned char TRandomHero::getStoredHeroID() const
{
    return HERO_ID_NONE_BYTE;
}

TIdentifiedHero::TIdentifiedHero(const TObjectType& objType)
    : TGameObject(objType), THero(objType, ePlayerNone), _m_heroID(eHeroNone)
{
}

TIdentifiedHero::TIdentifiedHero(const TObjectType& objType, TPlayer owner, THeroID heroID)
    : TGameObject(objType), THero(objType, owner), _m_heroID(heroID)
{
}

THeroID TIdentifiedHero::getHeroID() const
{
    return _m_heroID;
}

void TIdentifiedHero::setStoredHeroID(unsigned char heroID)
{
    setHeroID(THeroID(heroID));
}

unsigned char TIdentifiedHero::getStoredHeroID() const
{
    return _m_heroID;
}

TNonRandomHero::TNonRandomHero(const TObjectType& objType, TPlayer owner, THeroID heroID)
    : TGameObject(objType), TIdentifiedHero(objType, owner, heroID)
{
    setPortrait(*getClassTraits().m_heroes.begin());
}

TNonRandomHero::TNonRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TIdentifiedHero(objType)
{
    read(pIStream, version);
    if (!getBCustomPortrait())
        setPortrait(*getClassTraits().m_heroes.begin());
}

void TIdentifiedHero::setHeroID(THeroID newHeroID)
{
    _m_heroID = newHeroID;
}

std::string TNonRandomHero::getTypeName() const
{
    return getClassTraits().m_name;
}

TPrison::TPrison(const TObjectType& objType, THeroID heroID)
    : TGameObject(objType), TIdentifiedHero(objType, ePlayerNone, heroID)
{
}

TPrison::TPrison(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TIdentifiedHero(objType)
{
    read(pIStream, version);
}
