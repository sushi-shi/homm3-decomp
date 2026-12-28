// EditStartingBonusDlg.cpp - one bonus of a scenario's bonus starting
// option. Each bonus type has its own panel in the bonus dialog's frame; the
// hero bonuses share a recipient combo (the player's most
// powerful hero, the hero generated at the main town when the map makes
// one, or one of the player's heroes).
#include "CampaignEditor/common.h"

#include <stdio.h>

#include "armygrp.h"
#include "artifact.h"
#include "herospec.h"
#include "sskilltraits.h"
#include "town_type.h"
#include "Editor/Army.h"
#include "Editor/Array.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameResource.h"
#include "CampaignEditor/Hero.h"
#include "CampaignEditor/Town.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/EditStartingBonusDlg.h"

TStartingBonusTypeDlg::TStartingBonusTypeDlg(i32 id, TClient* pClient, bool bValid)
    : Dialog(id), _m_pClient(pClient), _m_bValid(bValid)
{
}

void TStartingBonusTypeDlg::setBValid(bool bValid)
{
    if (bValid != _m_bValid) {
        _m_bValid = bValid;
        _m_pClient->onBValidChange(this, bValid);
    }
}

namespace {
// A bonus a hero receives: the recipient combo.
class TStartingHeroBonusDlg : public TStartingBonusTypeDlg {
public:
    TStartingHeroBonusDlg(i32 id, TClient* pClient, bool bValid, const TCampaignScenarioMap* pMap, i32 player);

    void setBonus(const TScenarioHeroBonus& bonus);

    void onOK() override;

protected:
    void onInit() override;

    // The chosen recipient, for the bonuses that the derived panels make.
    i32 getHero() const { return _m_hero; }

private:
    const TCampaignScenarioMap* _m_pMap;
    i32 _m_player;
    i32 _m_hero;
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_RECIPIENT_COMBO);
};

// A spell for the hero to learn.
class TStartingBonusSpellDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_SPELL };

    TStartingBonusSpellDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusSpell& bonus);

    void onOK() override;

protected:
    void onInit() override;

private:
    i32 _m_spell;
    dialogs::Combo& _m_spellCombo = get<dialogs::Combo>(IDC_SCROLL_SPELL_COMBO);
};

// A creature stack for the hero's army.
class TStartingBonusCreatureDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_CREATURE };

    TStartingBonusCreatureDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusCreature& bonus);

    void onOK() override;

protected:
    void onInit() override;
    void OnKillFocusQuantityEdit();

private:
    TCreatureStack _m_stack;
    dialogs::Combo& _m_creatureCombo = get<dialogs::Combo>(IDC_CREATURE_COMBO);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_STACK_QUANTITY_EDIT);
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_STACK_QUANTITY_SPIN);
};

// A building of the player's main town; only a player with a main town of
// a known type can take one.
class TStartingBonusBuildingDlg : public TStartingBonusTypeDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_BUILDING };

    TStartingBonusBuildingDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    bool isAvailable() const override;
    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusBuilding& bonus);

    void onOK() override;

protected:
    void onInit() override;

private:
    const TCampaignScenarioMap* _m_pMap;
    i32 _m_player;
    i32 _m_building;
    dialogs::Combo& _m_buildingCombo = get<dialogs::Combo>(IDC_BUILDING_COMBO);
};

// An artifact for the hero: the campaign version's artifacts, the war
// machines among the special ones.
class TStartingBonusArtifactDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_ARTIFACT };

    TStartingBonusArtifactDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player, i32 campaignVersion);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusArtifact& bonus);

    void onOK() override;

protected:
    void onInit() override;

private:
    i32 _m_campaignVersion;
    i32 _m_artifact;
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);
};

// A spell scroll for the hero (the spell dialog's template).
class TStartingBonusSpellScrollDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_SPELL };

    TStartingBonusSpellScrollDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusSpellScroll& bonus);

    void onOK() override;

protected:
    void onInit() override;

private:
    i32 _m_spell;
    dialogs::Combo& _m_spellCombo = get<dialogs::Combo>(IDC_SCROLL_SPELL_COMBO);
};

// Points for the hero's primary skills, each 0..s_kMaxSkill; a bonus
// needs one skill above 0.
class TStartingBonusPrimarySkillDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_PRIMARY_SKILL };
    enum { s_kMaxSkill = 99 };

    TStartingBonusPrimarySkillDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusPrimarySkill& bonus);

protected:
    void onInit() override;
    void OnChangeAttackEdit();
    void OnChangeDefenseEdit();
    void OnChangeSpellPowerEdit();
    void OnChangeKnowledgeEdit();
    void OnKillFocusAttackEdit();
    void OnKillFocusDefenseEdit();
    void OnKillFocusSpellPowerEdit();
    void OnKillFocusKnowledgeEdit();

private:
    void _onChangeSkillEdit(u32 skill);
    void _onKillFocusSkillEdit(u32 skill);

    TArray<u32, kNumPrimarySkills> _m_skills;
    // The skills above 0.
    u32 _m_numSkills;
    dialogs::Edit* _m_apSkillEdits[kNumPrimarySkills];
};

// A secondary skill for the hero, at a mastery.
class TStartingBonusSecondarySkillDlg : public TStartingHeroBonusDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_SECONDARY_SKILL };

    TStartingBonusSecondarySkillDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusSecondarySkill& bonus);

    void onOK() override;

protected:
    void onInit() override;

private:
    i32 _m_skill;
    i32 _m_mastery;
    dialogs::Combo& _m_skillCombo = get<dialogs::Combo>(IDC_SECONDARY_SKILL_COMBO);
    dialogs::Combo& _m_masteryCombo = get<dialogs::Combo>(IDC_MASTERY_COMBO);
};

// An amount of a resource, of wood and ore, or of the rare resources.
class TStartingBonusResourceDlg : public TStartingBonusTypeDlg {
public:
    enum { IDD = IDD_STARTING_BONUS_RESOURCE };
    // The spin counts to the largest number of a Windows spin.
    enum { s_kMaxAmount = 999999, s_kMaxSpin = 0x7FFF };

    TStartingBonusResourceDlg(TClient* pClient);

    std::auto_ptr<TScenarioStartingBonus> getBonus() const override;
    void setBonus(const TScenarioBonusResource& bonus);

    void onOK() override;

protected:
    void onInit() override;
    void OnKillFocusAmountEdit();

private:
    i32 _m_resource;
    i32 _m_amount;
    dialogs::Combo& _m_resourceCombo = get<dialogs::Combo>(IDC_RESOURCE_COMBO);
    dialogs::Edit& _m_amountEdit = get<dialogs::Edit>(IDC_AMOUNT_EDIT);
    dialogs::Spin& _m_amountSpin = get<dialogs::Spin>(IDC_AMOUNT_SPIN);
};
}

// The panels, in TScenarioBonusType order.
struct TEditStartingBonusDlg::_TTypeDlgs {
    _TTypeDlgs(TStartingBonusTypeDlg::TClient* pClient, const TCampaignScenarioMap* pMap, i32 player,
               i32 campaignVersion);

    TStartingBonusSpellDlg m_spellDlg;
    TStartingBonusCreatureDlg m_creatureDlg;
    TStartingBonusBuildingDlg m_buildingDlg;
    TStartingBonusArtifactDlg m_artifactDlg;
    TStartingBonusSpellScrollDlg m_spellScrollDlg;
    TStartingBonusPrimarySkillDlg m_primarySkillDlg;
    TStartingBonusSecondarySkillDlg m_secondarySkillDlg;
    TStartingBonusResourceDlg m_resourceDlg;
    TStartingBonusTypeDlg* m_apDlg[kNumBonusTypes];
};

TStartingHeroBonusDlg::TStartingHeroBonusDlg(i32 id, TClient* pClient, bool bValid, const TCampaignScenarioMap* pMap,
                                             i32 player)
    : TStartingBonusTypeDlg(id, pClient, bValid), _m_pMap(pMap), _m_player(player)
{
}

void TStartingHeroBonusDlg::onInit()
{
    control(IDC_RECIPIENT_STATIC).setText(SAddStartingBonusDlgText::kRecipientHeroStaticStr);
    _m_hero = kMostPowerfulHero;
    Dialog::onInit();
    _m_heroCombo.setItemData(_m_heroCombo.add(kMostPowerfulHeroStr), kMostPowerfulHero);
    const TCampaignScenarioMap::TPlayerInfo& info = _m_pMap->getPlayer(_m_player);
    if (info.getBGenerateHeroAtMainTown())
        _m_heroCombo.setItemData(_m_heroCombo.add(kGeneratedHeroStr), kGeneratedHero);
    for (map<i32, string>::const_iterator it = info.getHeroes().begin(); it != info.getHeroes().end(); ++it)
        _m_heroCombo.setItemData(_m_heroCombo.add(it->second), it->first);
    _m_heroCombo.select(_m_heroCombo.itemWith(_m_hero));
}

void TStartingHeroBonusDlg::setBonus(const TScenarioHeroBonus& bonus)
{
    _m_hero = bonus.getHero();
    _m_heroCombo.select(_m_heroCombo.itemWith(_m_hero));
}

void TStartingHeroBonusDlg::onOK()
{
    TStartingBonusTypeDlg::onOK();
    _m_hero = _m_heroCombo.selectedData(_m_hero);
}

TStartingBonusSpellDlg::TStartingBonusSpellDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player)
    : TStartingHeroBonusDlg(IDD, pClient, true, pMap, player)
{
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusSpellDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusSpell(getHero(), _m_spell));
    return pBonus;
}

void TStartingBonusSpellDlg::setBonus(const TScenarioBonusSpell& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_spell = bonus.getSpell();
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

void TStartingBonusSpellDlg::onInit()
{
    control(IDC_SPELL_STATIC).setText(SAddStartingBonusDlgText::kSpellStaticStr);
    _m_spell = eSpellMagicBolt;
    TStartingHeroBonusDlg::onInit();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellCombo.setItemData(_m_spellCombo.add(akSpellTraits[spell].m_name), spell);
    }
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

void TStartingBonusSpellDlg::onOK()
{
    TStartingHeroBonusDlg::onOK();
    _m_spell = _m_spellCombo.selectedData(_m_spell);
}

TStartingBonusCreatureDlg::TStartingBonusCreatureDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player)
    : TStartingHeroBonusDlg(IDD, pClient, true, pMap, player)
{
    onFocusLost(IDC_STACK_QUANTITY_EDIT, &TStartingBonusCreatureDlg::OnKillFocusQuantityEdit);
}

// The creature list's order: by town (the neutrals last), then level, then
// id.
static bool isCreatureBefore(TCreatureType lhs, TCreatureType rhs)
{
    const TCreatureTypeTraits& lhsTraits = akCreatureTypeTraits[lhs];
    const TCreatureTypeTraits& rhsTraits = akCreatureTypeTraits[rhs];
    i32 lhsTown = lhsTraits.townType == eTownNeutral ? kNumTownTypes : lhsTraits.townType;
    i32 rhsTown = rhsTraits.townType == eTownNeutral ? kNumTownTypes : rhsTraits.townType;
    if (lhsTown != rhsTown)
        return lhsTown < rhsTown;
    if (lhsTraits.level != rhsTraits.level)
        return lhsTraits.level < rhsTraits.level;
    return lhs < rhs;
}

// Inserts a creature in the list's order, its item data the creature.
static void addCreature(dialogs::Combo& combo, TCreatureType creature)
{
    i32 index = combo.count();
    while (index > 0 && isCreatureBefore(creature, TCreatureType(combo.itemData(index - 1))))
        index--;
    combo.insert(index, akCreatureTypeTraits[creature].m_name);
    combo.setItemData(index, creature);
}

void TStartingBonusCreatureDlg::setBonus(const TScenarioBonusCreature& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_stack = bonus.getStack();
    _m_creatureCombo.select(_m_creatureCombo.itemWith(_m_stack.getCreatureType()));
    _m_quantityEdit.setText(to_string(_m_stack.getQuantity()));
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusCreatureDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(
        new TScenarioBonusCreature(getHero(), _m_stack));
    return pBonus;
}

void TStartingBonusCreatureDlg::onInit()
{
    control(IDC_CREATURE_TYPE_STATIC).setText(SAddStartingBonusDlgText::kHeroCreaturesStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SAddStartingBonusDlgText::kNumCreaturesStaticStr);
    TStartingHeroBonusDlg::onInit();
    for (u32 creature = 0; creature < kNumCreatureTypes; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0)
            addCreature(_m_creatureCombo, TCreatureType(creature));
    }
    _m_creatureCombo.select(0);
    _m_quantityEdit.setText("1");
    _m_quantityEdit.setLimit(TDigits<TCreatureStack::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.setRange(1, TCreatureStack::s_kMaxQuantity);
}

void TStartingBonusCreatureDlg::onOK()
{
    TStartingHeroBonusDlg::onOK();
    _m_stack.setCreatureType(TCreatureType(_m_creatureCombo.selectedData(_m_stack.getCreatureType())));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    _m_stack.setQuantity(::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity)));
}

void TStartingBonusCreatureDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity < 1 || quantity > TCreatureStack::s_kMaxQuantity) {
        quantity = ::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity));
        _m_quantityEdit.setText(to_string(quantity));
    }
}

TStartingBonusBuildingDlg::TStartingBonusBuildingDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player)
    : TStartingBonusTypeDlg(IDD, pClient, true), _m_pMap(pMap), _m_player(player)
{
}

void TStartingBonusBuildingDlg::setBonus(const TScenarioBonusBuilding& bonus)
{
    _m_building = bonus.getBuilding();
    _m_buildingCombo.select(_m_buildingCombo.itemWith(_m_building));
}

bool TStartingBonusBuildingDlg::isAvailable() const
{
    const TCampaignScenarioMap::TPlayerInfo& info = _m_pMap->getPlayer(_m_player);
    return info.m_bHasMainTown && info.m_mainTownType != eTownNeutral;
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusBuildingDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusBuilding(_m_building));
    return pBonus;
}

void TStartingBonusBuildingDlg::onInit()
{
    control(IDC_BUILDING_STATIC).setText(SAddStartingBonusDlgText::kTownBuildingStr);
    Dialog::onInit();
    i32 townType = _m_pMap->getPlayer(_m_player).getMainTownType();
    if (townType != eTownNeutral) {
        const TTown::TBuildingTraits (&akBuildingTraits)[TTown::s_kNumBuildings] =
            akTownTypeTraits[townType].m_akBuildingTraits;
        for (u32 building = 0; building < TTown::s_kNumBuildings; building++) {
            if (!akBuildingTraits[building].isDisallowed())
                _m_buildingCombo.setItemData(_m_buildingCombo.add(akBuildingTraits[building].m_pName),
                                             building);
        }
        _m_buildingCombo.select(0);
    }
}

void TStartingBonusBuildingDlg::onOK()
{
    TStartingBonusTypeDlg::onOK();
    _m_building = _m_buildingCombo.selectedData(_m_building);
}

TStartingBonusArtifactDlg::TStartingBonusArtifactDlg(TClient* pClient, const TCampaignScenarioMap* pMap, i32 player,
                                                     i32 campaignVersion)
    : TStartingHeroBonusDlg(IDD, pClient, true, pMap, player), _m_campaignVersion(campaignVersion)
{
}

void TStartingBonusArtifactDlg::setBonus(const TScenarioBonusArtifact& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_artifact = bonus.getArtifact();
    _m_artifactCombo.select(_m_artifactCombo.itemWith(_m_artifact));
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusArtifactDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusArtifact(getHero(), _m_artifact));
    return pBonus;
}

void TStartingBonusArtifactDlg::onInit()
{
    control(IDC_ARTIFACT_STATIC).setText(SAddStartingBonusDlgText::kSelectArtifactsStaticStr);
    TStartingHeroBonusDlg::onInit();
    i32 numArtifacts;
    if (_m_campaignVersion >= eCampaignVersionShadowOfDeath)
        numArtifacts = kNumArtifacts;
    else
        numArtifacts = _m_campaignVersion >= eCampaignVersionArmageddonsBlade
            ? kNumABArtifacts : kNumRoEArtifacts;
    for (i32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled
            && (!(akArtifactTraits[artifact].m_class & ArtifactClassSpecial) || artifact == eArtifactCatapult
                || artifact == eArtifactBallista || artifact == eArtifactAmmoCart
                || artifact == eArtifactFirstAidTent))
            _m_artifactCombo.setItemData(_m_artifactCombo.add(akArtifactTraits[artifact].m_name), artifact);
    }
    _m_artifactCombo.select(0);
}

void TStartingBonusArtifactDlg::onOK()
{
    TStartingHeroBonusDlg::onOK();
    _m_artifact = _m_artifactCombo.selectedData(_m_artifact);
}

TStartingBonusSpellScrollDlg::TStartingBonusSpellScrollDlg(TClient* pClient, const TCampaignScenarioMap* pMap,
                                                           i32 player)
    : TStartingHeroBonusDlg(IDD, pClient, true, pMap, player)
{
}

void TStartingBonusSpellScrollDlg::setBonus(const TScenarioBonusSpellScroll& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_spell = bonus.getSpell();
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusSpellScrollDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusSpellScroll(getHero(), _m_spell));
    return pBonus;
}

void TStartingBonusSpellScrollDlg::onInit()
{
    control(IDC_SPELL_STATIC).setText(SAddStartingBonusDlgText::kSpellStaticStr);
    _m_spell = eSpellMagicBolt;
    TStartingHeroBonusDlg::onInit();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellCombo.setItemData(_m_spellCombo.add(akSpellTraits[spell].m_name), spell);
    }
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

void TStartingBonusSpellScrollDlg::onOK()
{
    TStartingHeroBonusDlg::onOK();
    _m_spell = _m_spellCombo.selectedData(_m_spell);
}

void TStartingBonusPrimarySkillDlg::OnChangeAttackEdit()
{
    _onChangeSkillEdit(ePriSkillAttack);
}

void TStartingBonusPrimarySkillDlg::OnChangeDefenseEdit()
{
    _onChangeSkillEdit(ePriSkillDefense);
}

void TStartingBonusPrimarySkillDlg::OnChangeSpellPowerEdit()
{
    _onChangeSkillEdit(ePriSkillPower);
}

void TStartingBonusPrimarySkillDlg::OnChangeKnowledgeEdit()
{
    _onChangeSkillEdit(ePriSkillKnowledge);
}

void TStartingBonusPrimarySkillDlg::OnKillFocusAttackEdit()
{
    _onKillFocusSkillEdit(ePriSkillAttack);
}

void TStartingBonusPrimarySkillDlg::OnKillFocusDefenseEdit()
{
    _onKillFocusSkillEdit(ePriSkillDefense);
}

void TStartingBonusPrimarySkillDlg::OnKillFocusSpellPowerEdit()
{
    _onKillFocusSkillEdit(ePriSkillPower);
}

void TStartingBonusPrimarySkillDlg::OnKillFocusKnowledgeEdit()
{
    _onKillFocusSkillEdit(ePriSkillKnowledge);
}

static const i32 g_bonusSkillControlIds[kNumPrimarySkills][2] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

TStartingBonusPrimarySkillDlg::TStartingBonusPrimarySkillDlg(TClient* pClient, const TCampaignScenarioMap* pMap,
                                                             i32 player)
    : TStartingHeroBonusDlg(IDD, pClient, false, pMap, player), _m_skills(0), _m_numSkills(0)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++)
        _m_apSkillEdits[skill] = &get<dialogs::Edit>(g_bonusSkillControlIds[skill][0]);
    onChange(IDC_ATTACK_EDIT, &TStartingBonusPrimarySkillDlg::OnChangeAttackEdit);
    onChange(IDC_DEFENSE_EDIT, &TStartingBonusPrimarySkillDlg::OnChangeDefenseEdit);
    onChange(IDC_SPELL_POWER_EDIT, &TStartingBonusPrimarySkillDlg::OnChangeSpellPowerEdit);
    onChange(IDC_KNOWLEDGE_EDIT, &TStartingBonusPrimarySkillDlg::OnChangeKnowledgeEdit);
    onFocusLost(IDC_ATTACK_EDIT, &TStartingBonusPrimarySkillDlg::OnKillFocusAttackEdit);
    onFocusLost(IDC_DEFENSE_EDIT, &TStartingBonusPrimarySkillDlg::OnKillFocusDefenseEdit);
    onFocusLost(IDC_SPELL_POWER_EDIT, &TStartingBonusPrimarySkillDlg::OnKillFocusSpellPowerEdit);
    onFocusLost(IDC_KNOWLEDGE_EDIT, &TStartingBonusPrimarySkillDlg::OnKillFocusKnowledgeEdit);
}

void TStartingBonusPrimarySkillDlg::setBonus(const TScenarioBonusPrimarySkill& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_numSkills = 0;
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_skills[skill] = bonus.getSkills()[skill];
        _m_apSkillEdits[skill]->setText(to_string(_m_skills[skill]));
        if (_m_skills[skill] > 0)
            _m_numSkills++;
    }
    setBValid(_m_numSkills > 0);
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusPrimarySkillDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusPrimarySkill(getHero(), _m_skills));
    return pBonus;
}

void TStartingBonusPrimarySkillDlg::_onChangeSkillEdit(u32 skill)
{
    i32 value = 0;
    sscanf(_m_apSkillEdits[skill]->text().c_str(), "%d", &value);
    value = ::clamp(0, value, i32(s_kMaxSkill));
    i32 oldValue = _m_skills[skill];
    _m_skills[skill] = value;
    if (value > 0) {
        if (oldValue == 0 && _m_numSkills++ == 0)
            setBValid(true);
    } else if (oldValue > 0 && --_m_numSkills == 0) {
        setBValid(false);
    }
}

void TStartingBonusPrimarySkillDlg::_onKillFocusSkillEdit(u32 skill)
{
    dialogs::Edit& edit = *_m_apSkillEdits[skill];
    i32 value = 0;
    sscanf(edit.text().c_str(), "%d", &value);
    if (value < 0 || value > s_kMaxSkill) {
        value = ::clamp(0, value, i32(s_kMaxSkill));
        edit.setText(to_string(value));
    }
}

void TStartingBonusPrimarySkillDlg::onInit()
{
    control(IDC_ATTACK_STATIC).setText(SAddStartingBonusDlgText::kStartingAttackSkillStaticStr);
    control(IDC_DEFENSE_STATIC).setText(SAddStartingBonusDlgText::kStartingDefenseSkillStaticStr);
    control(IDC_SPELL_POWER_STATIC).setText(SAddStartingBonusDlgText::kStartingSpellPowerSkillStr);
    control(IDC_KNOWLEDGE_STATIC).setText(SAddStartingBonusDlgText::kStartingKnowledgeStaticStr);
    TStartingHeroBonusDlg::onInit();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_apSkillEdits[skill]->setLimit(TDigits<s_kMaxSkill>::getDigits());
        get<dialogs::Spin>(g_bonusSkillControlIds[skill][1]).setRange(0, s_kMaxSkill);
        _m_apSkillEdits[skill]->setText(to_string(_m_skills[skill]));
    }
    setBValid(_m_numSkills > 0);
}

TStartingBonusSecondarySkillDlg::TStartingBonusSecondarySkillDlg(TClient* pClient, const TCampaignScenarioMap* pMap,
                                                                 i32 player)
    : TStartingHeroBonusDlg(IDD, pClient, true, pMap, player)
{
}

void TStartingBonusSecondarySkillDlg::setBonus(const TScenarioBonusSecondarySkill& bonus)
{
    TStartingHeroBonusDlg::setBonus(bonus);
    _m_skill = bonus.getSkill();
    _m_mastery = bonus.getLevel();
    _m_skillCombo.select(_m_skillCombo.itemWith(_m_skill));
    _m_masteryCombo.select(_m_masteryCombo.itemWith(_m_mastery));
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusSecondarySkillDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusSecondarySkill(getHero(), _m_skill, _m_mastery));
    return pBonus;
}

void TStartingBonusSecondarySkillDlg::onInit()
{
    control(IDC_SECONDARY_SKILL_STATIC).setText(SAddStartingBonusDlgText::kSecondarySkillStr);
    control(IDC_MASTERY_STATIC).setText(SAddStartingBonusDlgText::kSkillMasteryStaticStr);
    TStartingHeroBonusDlg::onInit();
    for (u32 skill = 0; skill < kNumSecSkills; skill++)
        _m_skillCombo.setItemData(_m_skillCombo.add(akSSkillTraits[skill].m_name), skill);
    _m_skillCombo.select(0);
    for (u32 mastery = eMasteryBasic; mastery < eMasteryBasic + kNumMasteries; mastery++)
        _m_masteryCombo.setItemData(_m_masteryCombo.add(akHeroSkillMasteryTraits[mastery - eMasteryBasic].m_name),
                                    mastery);
    _m_masteryCombo.select(0);
}

void TStartingBonusSecondarySkillDlg::onOK()
{
    TStartingHeroBonusDlg::onOK();
    _m_skill = _m_skillCombo.selectedData(_m_skill);
    _m_mastery = _m_masteryCombo.selectedData(_m_mastery);
}

TStartingBonusResourceDlg::TStartingBonusResourceDlg(TClient* pClient)
    : TStartingBonusTypeDlg(IDD, pClient, true), _m_resource(eResourceGold), _m_amount(1)
{
    onFocusLost(IDC_AMOUNT_EDIT, &TStartingBonusResourceDlg::OnKillFocusAmountEdit);
}

void TStartingBonusResourceDlg::setBonus(const TScenarioBonusResource& bonus)
{
    _m_resource = bonus.getResource();
    _m_amount = bonus.getAmount();
    _m_resourceCombo.select(_m_resourceCombo.itemWith(_m_resource));
    _m_amountEdit.setText(to_string(_m_amount));
}

std::auto_ptr<TScenarioStartingBonus> TStartingBonusResourceDlg::getBonus() const
{
    std::auto_ptr<TScenarioStartingBonus> pBonus(new TScenarioBonusResource(_m_resource, _m_amount));
    return pBonus;
}

void TStartingBonusResourceDlg::onInit()
{
    control(IDC_RESOURCE_STATIC).setText(SAddStartingBonusDlgText::kResourceStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SAddStartingBonusDlgText::kNumCreaturesStaticStr);
    Dialog::onInit();
    for (u32 resource = 0; resource < kNumGameResourceTypes; resource++)
        _m_resourceCombo.setItemData(_m_resourceCombo.add(akGameResourceTypeTraits[resource].m_name), resource);
    {
        TFormattedStdString name("%s %s %s", akGameResourceTypeTraits[eResourceWood].m_name, kAndStr,
                              akGameResourceTypeTraits[eResourceOre].m_name);
        _m_resourceCombo.setItemData(_m_resourceCombo.add(name), kWoodAndOre);
    }
    {
        TFormattedStdString name("%s, %s, %s %s %s", akGameResourceTypeTraits[eResourceMercury].m_name,
                              akGameResourceTypeTraits[eResourceSulfur].m_name,
                              akGameResourceTypeTraits[eResourceCrystal].m_name, kAndStr,
                              akGameResourceTypeTraits[eResourceGems].m_name);
        _m_resourceCombo.setItemData(_m_resourceCombo.add(name), kRareResources);
    }
    _m_resourceCombo.select(_m_resourceCombo.itemWith(_m_resource));
    _m_amountEdit.setLimit(TDigits<s_kMaxAmount>::getDigits());
    _m_amountSpin.setRange(1, s_kMaxSpin);
    _m_amountEdit.setText(to_string(_m_amount));
}

void TStartingBonusResourceDlg::onOK()
{
    TStartingBonusTypeDlg::onOK();
    _m_resource = _m_resourceCombo.selectedData(_m_resource);
    i32 amount = 0;
    sscanf(_m_amountEdit.text().c_str(), "%d", &amount);
    _m_amount = ::clamp(1, amount, i32(s_kMaxAmount));
}

void TStartingBonusResourceDlg::OnKillFocusAmountEdit()
{
    i32 amount = 0;
    sscanf(_m_amountEdit.text().c_str(), "%d", &amount);
    if (amount < 1 || amount > s_kMaxAmount) {
        amount = ::clamp(1, amount, i32(s_kMaxAmount));
        _m_amountEdit.setText(to_string(amount));
    }
}

TEditStartingBonusDlg::_TTypeDlgs::_TTypeDlgs(TStartingBonusTypeDlg::TClient* pClient,
                                              const TCampaignScenarioMap* pMap, i32 player, i32 campaignVersion)
    : m_spellDlg(pClient, pMap, player), m_creatureDlg(pClient, pMap, player), m_buildingDlg(pClient, pMap, player),
      m_artifactDlg(pClient, pMap, player, campaignVersion), m_spellScrollDlg(pClient, pMap, player),
      m_primarySkillDlg(pClient, pMap, player), m_secondarySkillDlg(pClient, pMap, player),
      m_resourceDlg(pClient)
{
    m_apDlg[eBonusSpell] = &m_spellDlg;
    m_apDlg[eBonusCreature] = &m_creatureDlg;
    m_apDlg[eBonusBuilding] = &m_buildingDlg;
    m_apDlg[eBonusArtifact] = &m_artifactDlg;
    m_apDlg[eBonusSpellScroll] = &m_spellScrollDlg;
    m_apDlg[eBonusPrimarySkill] = &m_primarySkillDlg;
    m_apDlg[eBonusSecondarySkill] = &m_secondarySkillDlg;
    m_apDlg[eBonusResource] = &m_resourceDlg;
}

static const i32 g_bonusTypeRadioIds[kNumBonusTypes] = {
    IDC_SPELL_RADIO,
    IDC_CREATURE_RADIO,
    IDC_BUILDING_RADIO,
    IDC_ARTIFACT_RADIO,
    IDC_SPELL_SCROLL_RADIO,
    IDC_PRIMARY_SKILL_RADIO,
    IDC_SECONDARY_SKILL_RADIO,
    IDC_RESOURCE_RADIO
};

TEditStartingBonusDlg::TEditStartingBonusDlg(const TCampaignScenarioMap* pMap, i32 player, i32 campaignVersion,
                                             const TScenarioStartingBonus* pBonus)
    : Dialog(TEditStartingBonusDlg::IDD), _m_type(-1),
      _m_pTypeDlgs(new _TTypeDlgs(this, pMap, player, campaignVersion)), _m_bInactive(true)
{
    if (pBonus != NULL)
        _m_pBonus = pBonus->clone();
    else
        _m_pBonus = std::auto_ptr<TScenarioStartingBonus>(
            new TScenarioBonusSpell(kMostPowerfulHero, eSpellMagicBolt));
    bindRadio(IDC_SPELL_RADIO, _m_type);
    for (i32 id : g_bonusTypeRadioIds)
        onClick(id, &TEditStartingBonusDlg::OnTypeRadio);
}

TEditStartingBonusDlg::~TEditStartingBonusDlg()
{
}

std::auto_ptr<TScenarioStartingBonus> TEditStartingBonusDlg::releaseBonus()
{
    return _m_pBonus;
}

void TEditStartingBonusDlg::_setType(i32 type)
{
    _m_pTypeDlgs->m_apDlg[_m_type]->show(false);
    _m_type = type;
    showValues();
    TStartingBonusTypeDlg* pDlg = _m_pTypeDlgs->m_apDlg[_m_type];
    pDlg->show();
    _m_okButton.enable(pDlg->getBValid());
}

void TEditStartingBonusDlg::visit(const TScenarioBonusSpell& bonus)
{
    _m_pTypeDlgs->m_spellDlg.setBonus(bonus);
    _setType(eBonusSpell);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusCreature& bonus)
{
    _m_pTypeDlgs->m_creatureDlg.setBonus(bonus);
    _setType(eBonusCreature);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusBuilding& bonus)
{
    _m_pTypeDlgs->m_buildingDlg.setBonus(bonus);
    _setType(eBonusBuilding);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusArtifact& bonus)
{
    _m_pTypeDlgs->m_artifactDlg.setBonus(bonus);
    _setType(eBonusArtifact);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusSpellScroll& bonus)
{
    _m_pTypeDlgs->m_spellScrollDlg.setBonus(bonus);
    _setType(eBonusSpellScroll);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusPrimarySkill& bonus)
{
    _m_pTypeDlgs->m_primarySkillDlg.setBonus(bonus);
    _setType(eBonusPrimarySkill);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusSecondarySkill& bonus)
{
    _m_pTypeDlgs->m_secondarySkillDlg.setBonus(bonus);
    _setType(eBonusSecondarySkill);
}

void TEditStartingBonusDlg::visit(const TScenarioBonusResource& bonus)
{
    _m_pTypeDlgs->m_resourceDlg.setBonus(bonus);
    _setType(eBonusResource);
}

void TEditStartingBonusDlg::onInit()
{
    setText(SAddStartingBonusDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(IDC_TYPE_STATIC).setText(SAddStartingBonusDlgText::kSelectBonusTypeStaticStr);
    control(IDC_SPELL_RADIO).setText(SAddStartingBonusDlgText::kSpellRadioStr);
    control(IDC_CREATURE_RADIO).setText(SAddStartingBonusDlgText::kCreatureRadioStr);
    control(IDC_BUILDING_RADIO).setText(SAddStartingBonusDlgText::kBuildingRadioStr);
    control(IDC_ARTIFACT_RADIO).setText(SAddStartingBonusDlgText::kArtifactRadioStr);
    control(IDC_SPELL_SCROLL_RADIO).setText(SAddStartingBonusDlgText::kSpellScrollRadioStr);
    control(IDC_PRIMARY_SKILL_RADIO).setText(SAddStartingBonusDlgText::kPriSkillRadioStr);
    control(IDC_SECONDARY_SKILL_RADIO).setText(SAddStartingBonusDlgText::kSecSkillRadioStr);
    control(IDC_RESOURCE_RADIO).setText(SAddStartingBonusDlgText::kResourceRadioStr);
    _m_type = eBonusSpell;
    Dialog::onInit();
    // Each panel goes right behind the frame, so the first one comes last.
    for (u32 type = kNumBonusTypes; type > 0;) {
        TStartingBonusTypeDlg* pDlg = _m_pTypeDlgs->m_apDlg[--type];
        pDlg->create(*this);
        pDlg->placeAt(control(IDC_BONUS_FRAME));
        control(g_bonusTypeRadioIds[type]).enable(pDlg->isAvailable());
    }
    control(IDC_BONUS_FRAME).remove();
    _m_pTypeDlgs->m_apDlg[eBonusSpell]->show();
    _m_pBonus->accept(*this);
    _m_bInactive = false;
}

void TEditStartingBonusDlg::onOK()
{
    Dialog::onOK();
    TStartingBonusTypeDlg* pDlg = _m_pTypeDlgs->m_apDlg[_m_type];
    pDlg->onOK();
    _m_pBonus = pDlg->getBonus();
}

void TEditStartingBonusDlg::OnTypeRadio()
{
    _m_pTypeDlgs->m_apDlg[_m_type]->show(false);
    takeValues();
    TStartingBonusTypeDlg* pDlg = _m_pTypeDlgs->m_apDlg[_m_type];
    pDlg->show();
    _m_okButton.enable(pDlg->getBValid());
}

void TEditStartingBonusDlg::onBValidChange(TStartingBonusTypeDlg* pDlg, bool bValid)
{
    if (!_m_bInactive)
        _m_okButton.enable(bValid);
}
