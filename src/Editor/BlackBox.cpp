// Pandora's box: its copy-on-write contents, and the primary skill bonuses
// and secondary skill records the box and the heroes share. The box reads
// its treasure part and contents from map version 6 (before it a box held
// one artifact), artifacts as shorts from map version 21, and writes them
// as shorts from Armageddon's Blade on.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "mapformat.h"
#include "adventureobjecttype.h"
#include "Editor/BlackBox.h"
#include "Editor/RawStream.h"

const u32 kNumOldBlackBoxReserved = 3;

void TPrimarySkillBonuses::set(TPrimarySkill primarySkill, u32 newBonus)
{
    assert(primarySkill >= 0 && primarySkill < kNumPrimarySkills);
    assert(newBonus <= s_kMax);
    _m_bonuses[primarySkill] = newBonus;
}

u32 TPrimarySkillBonuses::get(TPrimarySkill primarySkill) const
{
    assert(primarySkill >= 0 && primarySkill < kNumPrimarySkills);
    return _m_bonuses[primarySkill];
}

TRawOStream& operator<<(TRawOStream& stream, const TPrimarySkillBonuses& bonuses)
{
    for (u32 primarySkill = 0; primarySkill < kNumPrimarySkills; ++primarySkill)
        stream << static_cast<i8>(bonuses.get(TPrimarySkill(primarySkill)));
    return stream;
}

TRawIStream& operator>>(TRawIStream& stream, TPrimarySkillBonuses& bonuses)
{
    for (u32 primarySkill = 0; primarySkill < kNumPrimarySkills; ++primarySkill) {
        i8 bonus;
        stream >> bonus;
        bonuses.set(TPrimarySkill(primarySkill), bonus);
    }
    return stream;
}

TSecondarySkillRecord::TSecondarySkillRecord(TSecondarySkill type, TSkillMastery mastery)
    : _m_type(type), _m_mastery(mastery)
{
    assert(type >= 0 && type < kNumSecSkills);
    assert(mastery >= eMasteryBasic && mastery <= eMasteryExpert);
}

void TSecondarySkillRecord::setType(TSecondarySkill newType)
{
    assert(newType >= 0 && newType < kNumSecSkills);
    _m_type = newType;
}

void TSecondarySkillRecord::setMastery(TSkillMastery newMastery)
{
    assert(newMastery >= eMasteryBasic && newMastery <= eMasteryExpert);
    _m_mastery = newMastery;
}

TRawOStream& operator<<(TRawOStream& stream, const TSecondarySkillRecord& record)
{
    stream << static_cast<i8>(record.getType()) << static_cast<i8>(record.getMastery());
    return stream;
}

TRawIStream& operator>>(TRawIStream& stream, TSecondarySkillRecord& record)
{
    i8 type;
    i8 mastery;
    stream >> type >> mastery;
    record = TSecondarySkillRecord(TSecondarySkill(type), TSkillMastery(mastery));
    return stream;
}

TBlackBox::TContents::TContents() : _m_experienceBonus(0), _m_manaBonus(0), _m_moraleBonus(0), _m_luckBonus(0)
{
}

void TBlackBox::TContents::setExperienceBonus(i32 newExperienceBonus)
{
    assert(newExperienceBonus >= 0 && newExperienceBonus <= s_kMaxExperienceBonus);
    _m_experienceBonus = newExperienceBonus;
}

void TBlackBox::TContents::setManaBonus(i32 newManaBonus)
{
    assert(newManaBonus >= s_kMinManaBonus && newManaBonus <= s_kMaxManaBonus);
    _m_manaBonus = newManaBonus;
}

void TBlackBox::TContents::setMoraleBonus(i32 newMoraleBonus)
{
    assert(newMoraleBonus >= s_kMinMoraleBonus && newMoraleBonus <= s_kMaxMoraleBonus);
    _m_moraleBonus = newMoraleBonus;
}

void TBlackBox::TContents::setLuckBonus(i32 newLuckBonus)
{
    assert(newLuckBonus >= s_kMinLuckBonus && newLuckBonus <= s_kMaxLuckBonus);
    _m_luckBonus = newLuckBonus;
}

void TBlackBox::TContents::setSecondarySkills(const std::vector<TSecondarySkillRecord>& aNewSecondarySkill)
{
    assert(aNewSecondarySkill.size() <= s_kMaxSecSkills);
    _m_aSecondarySkill = aNewSecondarySkill;
}

void TBlackBox::TContents::setArtifacts(const std::vector<TArtifact>& aNewArtifact)
{
    assert(aNewArtifact.size() < s_kMaxArtifacts);
    _m_aArtifact = aNewArtifact;
}

void TBlackBox::TContents::setSpells(const std::vector<SpellID>& aNewSpell)
{
    _m_aSpell = aNewSpell;
}

void TBlackBox::TContents::setCreatureStacks(const std::vector<TCreatureStack>& aNewCreatureStack)
{
    assert(aNewCreatureStack.size() <= s_kMaxCreatureStacks);
    _m_aCreatureStack = aNewCreatureStack;
}

bool TBlackBox::TContents::isCustomized() const
{
    return _m_experienceBonus != 0 || _m_manaBonus != 0 || _m_moraleBonus != 0 || _m_luckBonus != 0
           || !_m_aSecondarySkill.empty() || !_m_aArtifact.empty() || !_m_aSpell.empty()
           || !_m_aCreatureStack.empty() || _m_resourceQuantities != TResourceQuantities()
           || _m_primarySkillBonuses != TPrimarySkillBonuses();
}

TBlackBox::TBlackBox(const TObjectType& objType) : TGameObject(objType), TTreasure(objType)
{
    assert(objType.getType() == EVENT || objType.getType() == BLACK_BOX);
}

// A box as the map file has it.
TBlackBox::TBlackBox(const TObjectType& objType, TRawIStream* pIStream, i32 version)
    : TGameObject(objType), TTreasure(objType)
{
    assert(pIStream != NULL);
    assert(objType.getType() == EVENT || objType.getType() == BLACK_BOX);
    if (version >= MAP_FORMAT_SHARED_EVENT_REWARDS) {
        read(pIStream, version);
        i32 experienceBonus;
        i32 manaBonus;
        i8 moraleBonus;
        i8 luckBonus;
        TResourceQuantities resourceQuantities;
        TPrimarySkillBonuses primarySkillBonuses;
        *pIStream >> experienceBonus >> manaBonus >> moraleBonus >> luckBonus >> resourceQuantities
                  >> primarySkillBonuses;
        getPContents()->setExperienceBonus(experienceBonus);
        getPContents()->setManaBonus(manaBonus);
        getPContents()->setMoraleBonus(moraleBonus);
        getPContents()->setLuckBonus(luckBonus);
        getPContents()->setResourceQuantities(resourceQuantities);
        getPContents()->setPrimarySkillBonuses(primarySkillBonuses);

        std::vector<TSecondarySkillRecord> aSecondarySkill;
        i8 numSecondarySkills;
        *pIStream >> numSecondarySkills;
        aSecondarySkill.reserve(numSecondarySkills);
        while (numSecondarySkills > 0) {
            --numSecondarySkills;
            TSecondarySkillRecord record;
            *pIStream >> record;
            aSecondarySkill.push_back(record);
        }
        getPContents()->setSecondarySkills(aSecondarySkill);

        std::vector<TArtifact> aArtifact;
        i8 numArtifacts;
        *pIStream >> numArtifacts;
        aArtifact.reserve(numArtifacts);
        while (numArtifacts > 0) {
            --numArtifacts;
            TArtifact artifact;
            if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
                i16 value;
                *pIStream >> value;
                artifact = TArtifact(value);
            } else {
                i8 value;
                *pIStream >> value;
                artifact = TArtifact(value);
            }
            aArtifact.push_back(artifact);
        }
        getPContents()->setArtifacts(aArtifact);

        std::vector<SpellID> aSpell;
        i8 numSpells;
        *pIStream >> numSpells;
        aSpell.reserve(numSpells);
        while (numSpells > 0) {
            --numSpells;
            i8 spell;
            *pIStream >> spell;
            aSpell.push_back(SpellID(spell));
        }
        getPContents()->setSpells(aSpell);

        std::vector<TCreatureStack> aCreatureStack;
        i8 numCreatureStacks;
        *pIStream >> numCreatureStacks;
        aCreatureStack.reserve(numCreatureStacks);
        while (numCreatureStacks > 0) {
            --numCreatureStacks;
            TCreatureStack stack(pIStream, version);
            aCreatureStack.push_back(stack);
        }
        getPContents()->setCreatureStacks(aCreatureStack);

        i8 aReserved[kNumBlackBoxReserved];
        *pIStream >> aReserved;
    } else {
        if (objType.getType() == BLACK_BOX) {
            i8 artifact;
            *pIStream >> artifact;
            i8 aReserved[kNumOldBlackBoxReserved];
            *pIStream >> aReserved;
            if (artifact >= 0)
                getPContents()->setArtifacts(std::vector<TArtifact>(1, TArtifact(artifact)));
        }
    }
}

void TBlackBox::write(TRawOStream* pOStream, i32 version) const
{
    assert(pOStream != NULL);
    TTreasure::write(pOStream, version);
    *pOStream << static_cast<i32>(_m_pContents->getExperienceBonus())
              << static_cast<i32>(_m_pContents->getManaBonus())
              << static_cast<i8>(_m_pContents->getMoraleBonus())
              << static_cast<i8>(_m_pContents->getLuckBonus())
              << _m_pContents->getResourceQuantities() << _m_pContents->getPrimarySkillBonuses();

    *pOStream << static_cast<i8>(_m_pContents->getSecondarySkills().size());
    for (std::vector<TSecondarySkillRecord>::const_iterator pRecord = _m_pContents->getSecondarySkills().begin();
         pRecord != _m_pContents->getSecondarySkills().end(); ++pRecord)
        *pOStream << *pRecord;

    *pOStream << static_cast<i8>(_m_pContents->getArtifacts().size());
    for (std::vector<TArtifact>::const_iterator pArtifact = _m_pContents->getArtifacts().begin();
         pArtifact != _m_pContents->getArtifacts().end(); ++pArtifact)
        if (version >= GAME_VERSION_AB)
            *pOStream << static_cast<i16>(*pArtifact);
        else
            *pOStream << static_cast<i8>(*pArtifact);

    *pOStream << static_cast<i8>(_m_pContents->getSpells().size());
    for (std::vector<SpellID>::const_iterator pSpell = _m_pContents->getSpells().begin();
         pSpell != _m_pContents->getSpells().end(); ++pSpell)
        *pOStream << static_cast<i8>(*pSpell);

    *pOStream << static_cast<i8>(_m_pContents->getCreatureStacks().size());
    for (std::vector<TCreatureStack>::const_iterator pStack = _m_pContents->getCreatureStacks().begin();
         pStack != _m_pContents->getCreatureStacks().end(); ++pStack)
        pStack->write(pOStream, version);

    i8 aReserved[kNumBlackBoxReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}
