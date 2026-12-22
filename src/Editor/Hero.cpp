// Hero.cpp - the heroes (h3maped 0x449dec..0x44cc85; Loki h3maped object
// 15): the hero prototypes and their binary form, the hero, class and
// secondary skill tables, and the heroes on the map: placeholders, random
// heroes, specific heroes and prisons.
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
// <iostream>'s two header statics (ios_base::Init _Ios_init, _Winit
// _Wios_init) are constructed at 0x449fdd and 0x449ffd,
// behind the ten terrain.h masks (0x449e25..) and ahead of this file's own initializers (0x44a01d).
#include <iostream>

#include "va.h"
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
DATA(0x0059e690) TObjectTypeTable aHeroObjType(kNumHeroClasses + 1);

DATA(0x0059e6a0) THero::TTraits aHeroTraitsImp[kNumHeroes];
VA_COMPGEN(0x0044a077, 0x1c, STATIC_CTOR, aHeroTraitsImp)
// The row's implicit destructor, a tail jump to its prototype handle's, which
// the table's vector destructor and the unwind funclets name.
VA_COMPGEN(0x0044a0c5, 0x5, IMPLICIT_DTOR, TTraits)

DATA(0x0059f060) THero::TClassTraits aHeroClassTraitsImp[kNumHeroClasses + 1] = {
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
VA_COMPGEN(0x0044a0db, 0x1af, STATIC_CTOR, aHeroClassTraitsImp)
// The class row's implicit destructor destroys its hero set (+0xc).
VA_COMPGEN(0x0044a29e, 0x8, IMPLICIT_DTOR, TClassTraits)

DATA(0x0059f274) THero::TSecondarySkillTraits aHeroSecondarySkillTraitsImp[kNumSecSkills];
}

DATA(0x005857d4) THero::TTraits* THero::s_akTraits = aHeroTraitsImp;
DATA(0x005857d8) THero::TClassTraits* THero::s_akClassTraits = aHeroClassTraitsImp;
DATA(0x005857dc) THero::TSecondarySkillTraits* THero::s_akSecondarySkillTraits = aHeroSecondarySkillTraitsImp;

// The count comes through readValue<long>, as the campaign editor's
// Complete-era readers take their counts (h3ccmped GameMapHeader.cpp); Loki's
// direct read into a long local (Loki Hero.cpp 385) is the RoE-era form.
VA(0x0044a2a6, 0x5b)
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

// Loki Hero.cpp:513 writes each pair as two byte casts. Retail's two bytes
// share one home ([ebp-0x1], stored at 0x44a331 and 0x44a346); two cast
// temporaries of one block take [ebp-0x1] and [ebp-0x2] (99.95%). The
// by-value parameter of the editors' writeValue
// (include/Editor/RawStreamWriteValue.h, as QuestLocation.cpp writes its
// bytes) is one home per expansion; a single byte local assigned twice is
// byte-identical.
VA(0x0044a301, 0x66)
void THeroPrototype::TSecondarySkills::write(TRawOStream* pOStream, int version) const
{
    *pOStream << static_cast<long>(size());
    for (const_iterator iter = begin(); iter != end(); ++iter) {
        writeValue<signed char>(*pOStream, iter->first);
        writeValue<signed char>(*pOStream, iter->second);
    }
}

VA(0x0044a367, 0xe)
void THeroPrototype::TArtifactContainer::setSlot(TArtifactSlot slot, TArtifact artifact)
{
    _m_aSlot[slot] = artifact;
}

// The backpack count comes through readValue<short>, the Complete-era read
// form of the campaign editor's header reader; Loki reads it into a short
// local (Loki Hero.cpp 420).
VA(0x0044a375, 0xb1)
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

VA(0x0044a426, 0xaf)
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

VA(0x0044a4d5, 0xf)
void THeroPrototype::TSpells::read(TRawIStream* pIStream, int version)
{
    readBitset(pIStream, *this);
}

VA(0x0044a4e4, 0xf)
void THeroPrototype::TSpells::write(TRawOStream* pOStream, int version) const
{
    writeBitset(pOStream, *this);
}

VA(0x0044a4f3, 0x29)
void THeroPrototype::TPrimarySkills::read(TRawIStream* pIStream, int version)
{
    for (unsigned int i = 0; i < kNumPrimarySkills; i++) {
        unsigned char value;
        *pIStream >> value;
        (*this)[i] = value;
    }
}

VA(0x0044a51c, 0x28)
void THeroPrototype::TPrimarySkills::write(TRawOStream* pOStream, int version) const
{
    for (unsigned int i = 0; i < kNumPrimarySkills; i++)
        *pOStream << static_cast<unsigned char>((*this)[i]);
}

VA(0x0044a544, 0x3e)
void THeroPrototype::setName(const std::string& newName)
{
    assert(newName.size() <= s_kMaxNameLen);
    assert(newName.find('\n') == std::string::npos);
    assert(newName.find('\t') == std::string::npos);
    if (newName != getName())
        _m_pImpl->m_name = newName;
}

VA(0x0044a582, 0x3e)
void THeroPrototype::setBiography(const std::string& newBiography)
{
    if (newBiography != getBiography())
        _m_pImpl->m_biography = newBiography;
}

VA(0x0044a5c0, 0x4e)
void THeroPrototype::setSecondarySkills(const TSecondarySkills& newSecondarySkills)
{
    assert(newSecondarySkills.size() <= s_kMaxSecSkills);
    if (newSecondarySkills != getSecondarySkills())
        *_m_pImpl->m_pSecondarySkills = newSecondarySkills;
}

VA(0x0044a60e, 0x4e)
void THeroPrototype::setArtifacts(const TArtifactContainer& newArtifacts)
{
    assert(newArtifacts.getBackpack().size() <= s_kMaxBackpackSize);
    if (newArtifacts != getArtifacts())
        *_m_pImpl->m_pArtifacts = newArtifacts;
}

VA(0x0044a65c, 0x36)
void THeroPrototype::setSpells(const TSpells& newSpells)
{
    if (newSpells != getSpells())
        _m_pImpl->m_spells = newSpells;
}

// FLAGGED FOR CLEANUP (accepted for 100%): the current skills are bound to
// the named reference `current` before the comparison, where the sibling
// setters compare with the getter directly. The reference keeps the
// editor's registers; nothing native shows it.
VA(0x0044a692, 0x4c)
void THeroPrototype::setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills)
{
    const TArray<unsigned int, kNumPrimarySkills>& current = getPrimarySkills();
    if (!(newPrimarySkills == current))
        _m_pImpl->m_aPrimarySkill = newPrimarySkills;
}

VA(0x0044a6de, 0x23)
void THeroPrototype::setSex(int newSex)
{
    if (newSex != getSex())
        _m_pImpl->m_sex = newSex;
}

VA(0x0044a701, 0x23)
void THeroPrototype::setPortrait(int newPortrait)
{
    if (newPortrait != getPortrait())
        _m_pImpl->m_portrait = newPortrait;
}

VA(0x0044a724, 0x23)
void THeroPrototype::setExperience(int newExperience)
{
    if (newExperience != getExperience())
        _m_pImpl->m_experience = newExperience;
}

VA(0x0044a747, 0x33)
void THeroPrototype::setAvailability(const TPlayerMask& newAvailability)
{
    if (newAvailability != getAvailability())
        _m_pImpl->m_availability = newAvailability;
}

VA(0x0044a77a, 0x108)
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
// HeroBios.txt, and the class tables' names and heroes.
// TPrimarySkills preserves the retained base-array construction and cleanup
// around std::copy. The starting spell and the edition flags go through
// bitset subscript proxies (Loki's bitset idiom): retail stages each edition
// flag in its own bool argument home before the out-of-line set, and keeps
// the first skill-pair and insertion-result constructors out of line.
// Binding the destination row before the source row gives retail's register
// pairing (the loop counter shares the source row's register).
// The counter is a THeroID: the roster insert binds it directly, where an
// int counter needs a converted temporary for set<THeroID> (99.98 -> 91.07).
// Retail expands the class roster's set::insert with its result pair and
// calls _Tree::insert (0x42d20d); the source call is unchanged. That needs
// budget 146 at the insert ((146 - 64) / 2 sites >= the pair's 41).
// Evidence: retail's call target and the inline trace. Not evidence: the two
// spellings that supply the budget. gameVersions is default-constructed
// (no native record of its initializer; bitset<3>(0) charges its 95-tuple
// constructor and leaves the insert 54, 99.98%), and the class bound is
// verified (+11 IL tuples, no code). With the named edition flags
// (m_availableInOriginal/m_availableInExpansion) a plain assert of the bound
// (+2) leaves the insert short (96.02%, insert expanded, pair called); it
// sufficed only with the edition-indexed flag array, whose subscripts
// charged the rest. A two-term range verify (cb 864) flips the skill pairs
// (92.61%). Indexing aHeroTraitsImp directly reaches the insert but
// recomputes the row (74.49%).
// 2026-12-12 (lane FV): Loki's h3maped keeps `aHeroObjType.size() ==
// kNumHeroClasses + 1` as an assert string between "heroes.txt" and
// "priskill.txt" (in its THero::initialize, which holds this body); the
// assert is restored behind the load. It is 2 tuples: in place of the
// verify it leaves 96.02% again, with the verify the body stays exact.
// FLAGGED FOR CLEANUP (accepted for 100%): the default-constructed
// gameVersions and the class-bound verify supply inline budget only.
VA(0x0044a8b5, 0x3b0)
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
        HOMM3_RELEASE_VERIFY(heroTraits.m_class < kNumHeroClasses);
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

VA(0x0044ac65, 0x7c)
TBasicHero::TBasicHero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TPlayableObject(objType, owner)
{
}

VA(0x0044ace1, 0x7f)
TBasicHero::TBasicHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TPlayableObject(objType, pIStream, version)
{
}

VA(0x0044ad60, 0x4)
THeroID TBasicHero::getHeroID() const
{
    return eHeroNone;
}

VA(0x0044ad64, 0x81)
THeroPlaceholder::THeroPlaceholder(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TBasicHero(objType, owner), _m_powerRank(s_kMinPowerRank), _m_heroID(eHeroNone)
{
}

// hasHeroID preserves the virtual query retail makes after storing the ID;
// a direct getHeroID call inside this constructor is devirtualized by VC6.
VA(0x0044ade5, 0xbc)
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

VA(0x0044aea1, 0x4)
THeroID THeroPlaceholder::getHeroID() const
{
    return _m_heroID;
}

// Retail folds the hero-ID store onto TScholar::setSpell (0x48f45c):
// both write a four-byte argument at offset 0x10 and return with ret 4.
void THeroPlaceholder::setHeroID(THeroID newHeroID)
{
    _m_heroID = newHeroID;
}

void THeroPlaceholder::setPowerRank(unsigned int newPowerRank)
{
    _m_powerRank = newPowerRank;
}

VA(0x0044aea5, 0x1f)
bool THeroPlaceholder::isCustomized() const
{
    return getHeroID() != eHeroNone || _m_powerRank != s_kMinPowerRank;
}

VA(0x0044aec4, 0x4d)
void THeroPlaceholder::write(TRawOStream* pOStream, int version) const
{
    TPlayableObject::write(pOStream, version);
    *pOStream << static_cast<unsigned char>(_m_heroID);
    if (getHeroID() == eHeroNone)
        *pOStream << static_cast<signed char>(_m_powerRank);
}

VA(0x0044af11, 0x2b)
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

// Retail copies both pointers in ONE initializer, 0x44af3c behind
// initialize(): `mov eax, akHeroPrimarySkillTraits; mov s_akPrimarySkillTraits,
// eax; mov eax, akHeroSkillMasteryTraits; mov s_akSkillMasteryTraits, eax;
// ret` (21 bytes). VC6 emits one function per declaration, so the two members
// are defined by one declaration with two declarators, which also says their
// row types are one type (Hero.h). Two declarations give two 11-byte functions.
THero::TPrimarySkillTraits* THero::s_akPrimarySkillTraits DATA(0x0059f2e8) = akHeroPrimarySkillTraits,
                          * THero::s_akSkillMasteryTraits DATA(0x0059e66c) = akHeroSkillMasteryTraits;

VA(0x0044af51, 0x149)
THero::THero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), TLinkableObject(objType), TBasicHero(objType, owner),
      _m_bCustomName(false), _m_bCustomPortrait(false), _m_bCustomSecondarySkills(false),
      _m_bCustomArmy(false), _m_bCustomArtifacts(false), _m_bCustomBiography(false),
      _m_bCustomSpells(false), _m_bCustomPrimarySkills(false), _m_bCustomExperience(false),
      _m_portrait(0), _m_aPrimarySkill(0), _m_experience(0), _m_bGroupedFormation(false),
      _m_patrolRadius(MAP_HERO_NO_PATROL), _m_sex(MAP_HERO_DEFAULT_SEX)
{
}

// Loki 0x815f53c retains the field setters. Complete's secondary-skills
// temporary has an EH state during construction and another before assignment.
// The experience and sex come through readValue, the Complete-era read form
// of the campaign editor's header reader (h3ccmped GameMapHeader.cpp) and of
// the map's hero settings; Loki's reads into locals (Loki Hero.cpp 371) are
// RoE-era. The inline replay fits the lighter, free-helper reads: the direct
// reads' charges leave no budget for the empty primary-array constructor
// that retail expands. Each custom flag is assigned in its own condition.
//
// Evidence: Loki's -O0 reader (THero::THero(int, const TObjectType&,
// TRawIStream*, int), 0x815f53c) stores each flag straight into its bitfield
// (no setBCustom... call, though Loki exports the setters) and its `if`
// tests the bitfield it has just stored, not the flag byte. Retail tests the
// merged byte still in AL; VC6 gives that only for the assignment inside the
// condition. As a separate store and `if (_m_bCustom...)` it measures 95.22%,
// through the setters and getters 96.17%.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the eleven custom flags are
// assigned inside their `if` conditions. Loki shows the direct bitfield
// stores and the tests of the stored field, which a separate store before
// the test gives as well; the assignment in the condition is chosen because
// only it makes VC6 test the byte still in AL.
VA(0x0044b09a, 0x470)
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
    if (_m_bCustomName = flag != 0) {
        std::string name;
        *pIStream >> name;
        setName(name);
    }
    if (version >= MAP_FORMAT_HERO_EXPERIENCE_FLAG) {
        *pIStream >> flag;
        if (_m_bCustomExperience = flag != 0) {
            long experience = readValue<long>(*pIStream);
            setExperience(experience);
        } else if (version == MAP_FORMAT_HERO_EXPERIENCE_FLAG) {
            // Only format 23 keeps the experience field when the flag is clear.
            long experience = readValue<long>(*pIStream);
        }
    } else {
        long experience = readValue<long>(*pIStream);
        if (_m_bCustomExperience = experience != 0)
            setExperience(experience);
    }
    *pIStream >> flag;
    if (_m_bCustomPortrait = flag != 0) {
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
    if (_m_bCustomSecondarySkills = flag != 0)
        setSecondarySkills(THeroPrototype::TSecondarySkills(pIStream, version));
    *pIStream >> flag;
    if (_m_bCustomArmy = flag != 0)
        setArmy(TArmy(pIStream, version));
    signed char bGroupedFormation;
    *pIStream >> bGroupedFormation;
    setBGroupedFormation(bGroupedFormation != 0);
    *pIStream >> flag;
    if (_m_bCustomArtifacts = flag != 0)
        setArtifacts(THeroPrototype::TArtifactContainer(pIStream, version));
    signed char patrolRadius;
    *pIStream >> patrolRadius;
    setPatrol(patrolRadius);
    if (version >= MAP_FORMAT_HERO_PROFILE) {
        *pIStream >> flag;
        if (_m_bCustomBiography = flag != 0) {
            std::string biography;
            *pIStream >> biography;
            setBiography(biography);
        }
        setSex(readValue<signed char>(*pIStream));
        if (version >= MAP_FORMAT_HERO_SPELLS_AND_SKILLS) {
            *pIStream >> flag;
            if (_m_bCustomSpells = flag != 0) {
                std::bitset<kNumSpells> spells;
                readBitset(pIStream, spells);
                setSpells(spells);
            }
        } else {
            signed char spell;
            *pIStream >> spell;
            int startingSpell = spell;
            if (_m_bCustomSpells = startingSpell != MAP_HERO_DEFAULT_SPELL) {
                std::bitset<kNumSpells> spells;
                if (startingSpell != eSpellNone)
                    spells.set(startingSpell);
                setSpells(spells);
            }
        }
    }
    if (version >= MAP_FORMAT_HERO_SPELLS_AND_SKILLS) {
        *pIStream >> flag;
        if (_m_bCustomPrimarySkills = flag != 0)
            setPrimarySkills(THeroPrototype::TPrimarySkills(pIStream, version));
    }
    signed char aReserved[kNumHeroReserved];
    *pIStream >> aReserved;
}

VA(0x0044b50a, 0x17)
void THero::setName(const std::string& newName)
{
    _m_name = newName;
}

VA(0x0044b521, 0xa)
void THero::setPortrait(int newPortrait)
{
    _m_portrait = newPortrait;
}

VA(0x0044b52b, 0xf)
void THero::setSecondarySkills(const THeroPrototype::TSecondarySkills& newSecondarySkills)
{
    _m_secondarySkills = newSecondarySkills;
}

VA(0x0044b53a, 0x2c)
void THero::setArmy(const TArmy& newArmy)
{
    _m_army = newArmy;
}

VA(0x0044b566, 0xf)
void THero::setArtifacts(const THeroPrototype::TArtifactContainer& newArtifacts)
{
    _m_artifacts = newArtifacts;
}

VA(0x0044b575, 0x1a)
void THero::setBiography(const std::string& newBiography)
{
    _m_biography = newBiography;
}

VA(0x0044b58f, 0x14)
void THero::setSpells(const std::bitset<kNumSpells>& newSpells)
{
    _m_spells = newSpells;
}

VA(0x0044b5a3, 0x28)
void THero::setPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& newPrimarySkills)
{
    _m_aPrimarySkill = newPrimarySkills;
}

VA(0x0044b5cb, 0xd)
void THero::setExperience(int newExperience)
{
    assert(newExperience >= 0 && newExperience <= s_kMaxExperience);
    _m_experience = newExperience;
}

VA(0x0044b5d8, 0xd)
void THero::setSex(int newSex)
{
    _m_sex = newSex;
}

VA(0x0044b5e5, 0x321)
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

VA(0x0044b91e, 0x59)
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

VA(0x0044b977, 0x2a)
bool THero::isCustomized() const
{
    return _m_bCustomName || _m_bCustomPortrait || _m_bCustomSecondarySkills || _m_bCustomArmy
           || _m_bCustomArtifacts || _m_bCustomBiography || _m_bCustomSpells || _m_bCustomPrimarySkills
           || _m_bCustomExperience || _m_bGroupedFormation
           || _m_patrolRadius != MAP_HERO_NO_PATROL || _m_sex != MAP_HERO_DEFAULT_SEX;
}

VA(0x0044b9a1, 0x311)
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

VA(0x0044bcb2, 0x136)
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

VA(0x0044bde8, 0x8d)
TRandomHero::TRandomHero(const TObjectType& objType, TPlayer owner)
    : TGameObject(objType), THero(objType, owner)
{
}

VA(0x0044be75, 0x9d)
TRandomHero::TRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), THero(objType, ePlayerNone)
{
    read(pIStream, version);
}

// A random hero has no stored id to take.
//
// Evidence: Folded by /OPT:ICF onto the out-of-line `ret 4` at 0x45726f
// (THeroPrototypePropsSecSkillsPage's DoDataExchange), which the random
// heroes' vtable slots reach; LINK folds an inline definition with inline
// ones only.
void TRandomHero::setStoredHeroID(unsigned char heroID)
{
}

VA(0x0044bf12, 0x3)
unsigned char TRandomHero::getStoredHeroID() const
{
    return HERO_ID_NONE_BYTE;
}

VA(0x0044bf15, 0x93)
TIdentifiedHero::TIdentifiedHero(const TObjectType& objType)
    : TGameObject(objType), THero(objType, ePlayerNone), _m_heroID(eHeroNone)
{
}

VA(0x0044bfa8, 0x96)
TIdentifiedHero::TIdentifiedHero(const TObjectType& objType, TPlayer owner, THeroID heroID)
    : TGameObject(objType), THero(objType, owner), _m_heroID(heroID)
{
}

VA(0x0044c03e, 0x7)
THeroID TIdentifiedHero::getHeroID() const
{
    return _m_heroID;
}

VA(0x0044c045, 0xe)
void TIdentifiedHero::setStoredHeroID(unsigned char heroID)
{
    setHeroID(THeroID(heroID));
}

VA(0x0044c053, 0x7)
unsigned char TIdentifiedHero::getStoredHeroID() const
{
    return _m_heroID;
}

VA(0x0044c05a, 0xb8)
TNonRandomHero::TNonRandomHero(const TObjectType& objType, TPlayer owner, THeroID heroID)
    : TGameObject(objType), TIdentifiedHero(objType, owner, heroID)
{
    setPortrait(*getClassTraits().m_heroes.begin());
}

VA(0x0044c112, 0xc9)
TNonRandomHero::TNonRandomHero(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TIdentifiedHero(objType)
{
    read(pIStream, version);
    if (!getBCustomPortrait())
        setPortrait(*getClassTraits().m_heroes.begin());
}

VA(0x0044c1db, 0xd)
void TIdentifiedHero::setHeroID(THeroID newHeroID)
{
    _m_heroID = newHeroID;
}

VA(0x0044c1e8, 0x50)
std::string TNonRandomHero::getTypeName() const
{
    return getClassTraits().m_name;
}

VA(0x0044c238, 0x8f)
TPrison::TPrison(const TObjectType& objType, THeroID heroID)
    : TGameObject(objType), TIdentifiedHero(objType, ePlayerNone, heroID)
{
}

VA(0x0044c2c7, 0x9b)
TPrison::TPrison(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TIdentifiedHero(objType)
{
    read(pIStream, version);
}
