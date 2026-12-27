// The reward editor: a radio per reward kind and the kind's page. The bonus
// pages clamp their edits to the reward's range, the morale and luck pages
// take a radio per bonus, and the lists offer the map version's artifacts and
// creatures, the spells a scroll may hold and every resource and skill.
//
// Another program's map can have a reward that the lists do not offer, such
// as an artifact that no map may place. Its page then shows nothing for it,
// and OK keeps it until another is chosen. The original never stopped looking
// for it.
#include "Editor/common.h"

#include <stdio.h>

#include <algorithm>
#include <memory>

#include "artifact.h"
#include "Editor/Army.h"
#include "Editor/Clamp.h"
#include "Editor/CreatureCombo.h"
#include "Editor/Digits.h"
#include "Editor/EditRewardDlg.h"
#include "Editor/GameMap.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"

// The highest number that the arrows of an edit reach, that of Windows' own; a
// higher one can be typed.
static const i32 kMaxSpinQuantity = 0x7fff;

namespace {
// A page of the reward editor: it builds the reward of its kind.
class TRewardTypeDlg : public dialogs::Dialog {
public:
    using Dialog::Dialog;

    virtual std::auto_ptr<TSeersHut::TReward> getReward() const = 0;
};

// No reward: an empty page.
class TRewardNoneDlg : public TRewardTypeDlg {
public:
    TRewardNoneDlg() : TRewardTypeDlg(dialogs::kEmptyPanel) {}

    std::auto_ptr<TSeersHut::TReward> getReward() const override { return std::auto_ptr<TSeersHut::TReward>(); }
};

// Experience, 1..s_kMaxBonus.
class TRewardExperienceDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_EXPERIENCE, s_kMaxBonus = TSeersHut::TRewardExperience::s_kMaxBonus };

    TRewardExperienceDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardExperience& reward);

protected:
    void onInit() override;
    void OnKillFocusBonusEdit();

private:
    dialogs::Edit& _m_bonusEdit = get<dialogs::Edit>(IDC_EXPERIENCE_BONUS_EDIT);
    dialogs::Spin& _m_bonusSpin = get<dialogs::Spin>(IDC_EXPERIENCE_BONUS_SPIN);
    i32 _m_bonus;
};

// Spell points, 1..s_kMaxBonus.
class TRewardManaDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_MANA, s_kMaxBonus = TSeersHut::TRewardMana::s_kMaxBonus };

    TRewardManaDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardMana& reward);

protected:
    void onInit() override;
    void OnKillFocusBonusEdit();

private:
    dialogs::Edit& _m_bonusEdit = get<dialogs::Edit>(IDC_MANA_BONUS_EDIT);
    dialogs::Spin& _m_bonusSpin = get<dialogs::Spin>(IDC_MANA_BONUS_SPIN);
    i32 _m_bonus;
};

enum {
    kNumMoraleBonuses = TSeersHut::TRewardMorale::s_kMaxBonus,
    kNumLuckBonuses = TSeersHut::TRewardLuck::s_kMaxBonus
};

// Morale, +1..+3: a radio per bonus.
class TRewardMoraleDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_MORALE };

    TRewardMoraleDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardMorale& reward);

protected:
    void onInit() override;

private:
    i32 _m_bonusIndex;
    i32 _m_bonus;
};

// Luck, +1..+3: a radio per bonus.
class TRewardLuckDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_LUCK };

    TRewardLuckDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardLuck& reward);

protected:
    void onInit() override;

private:
    i32 _m_bonusIndex;
    i32 _m_bonus;
};

// A resource and its quantity, 1..TRewardResource::s_kMaxQuantity.
class TRewardResourceDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_RESOURCE };

    TRewardResourceDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardResource& reward);

protected:
    void onInit() override;
    void OnKillFocusQuantityEdit();

private:
    dialogs::Combo& _m_typeCombo = get<dialogs::Combo>(IDC_RESOURCE_COMBO);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_REWARD_QUANTITY_EDIT);
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_REWARD_QUANTITY_SPIN);
    TGameResourceType _m_type;
    u32 _m_quantity;
};

// A primary skill and its bonus, 1..s_kMaxBonus.
class TRewardPrimarySkillDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_PRIMARY_SKILL, s_kMaxBonus = TSeersHut::TRewardPrimarySkill::s_kMaxBonus };

    TRewardPrimarySkillDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardPrimarySkill& reward);

protected:
    void onInit() override;
    void OnKillFocusBonusEdit();

private:
    dialogs::Combo& _m_skillCombo = get<dialogs::Combo>(IDC_REWARD_PRIMARY_SKILL_COMBO);
    dialogs::Edit& _m_bonusEdit = get<dialogs::Edit>(IDC_REWARD_BONUS_EDIT);
    dialogs::Spin& _m_bonusSpin = get<dialogs::Spin>(IDC_REWARD_BONUS_SPIN);
    TPrimarySkill _m_skill;
    i32 _m_bonus;
};

// A secondary skill and its mastery.
class TRewardSecondarySkillDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_SECONDARY_SKILL };

    TRewardSecondarySkillDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardSecondarySkill& reward);

protected:
    void onInit() override;

private:
    dialogs::Combo& _m_skillCombo = get<dialogs::Combo>(IDC_REWARD_SECONDARY_SKILL_COMBO);
    dialogs::Combo& _m_masteryCombo = get<dialogs::Combo>(IDC_REWARD_MASTERY_COMBO);
    TSecondarySkill _m_skill;
    TSkillMastery _m_mastery;
};

// An artifact of the map's version.
class TRewardArtifactDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_ARTIFACT };

    explicit TRewardArtifactDlg(EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardArtifact& reward);

protected:
    void onInit() override;

private:
    EGameVersion _m_mapVersion;
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);
    TArtifact _m_artifact;
};

// A spell a scroll may hold.
class TRewardSpellDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_SPELL };

    TRewardSpellDlg();

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardSpell& reward);

protected:
    void onInit() override;

private:
    dialogs::Combo& _m_spellCombo = get<dialogs::Combo>(IDC_SCROLL_SPELL_COMBO);
    SpellID _m_spell;
};

// A creature stack of the map's version, 1..TCreatureStack::s_kMaxQuantity.
class TRewardCreatureDlg : public TRewardTypeDlg {
public:
    enum { IDD = IDD_REWARD_CREATURE };

    explicit TRewardCreatureDlg(EGameVersion mapVersion);

    void onOK() override;
    std::auto_ptr<TSeersHut::TReward> getReward() const override;
    void setReward(const TSeersHut::TRewardCreature& reward);

protected:
    void onInit() override;
    void OnKillFocusQuantityEdit();

private:
    EGameVersion _m_mapVersion;
    dialogs::Combo& _m_creatureCombo = get<dialogs::Combo>(IDC_CREATURE_COMBO);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_STACK_QUANTITY_EDIT);
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_STACK_QUANTITY_SPIN);
    TCreatureStack _m_creatureStack;
};
}

// The editor's pages, allocated together, one per reward kind in radio
// order.
struct TEditRewardDlg::_TPages {
    explicit _TPages(EGameVersion mapVersion);

    TRewardNoneDlg m_noneDlg;
    TRewardExperienceDlg m_experienceDlg;
    TRewardManaDlg m_manaDlg;
    TRewardMoraleDlg m_moraleDlg;
    TRewardLuckDlg m_luckDlg;
    TRewardResourceDlg m_resourceDlg;
    TRewardPrimarySkillDlg m_primarySkillDlg;
    TRewardSecondarySkillDlg m_secondarySkillDlg;
    TRewardArtifactDlg m_artifactDlg;
    TRewardSpellDlg m_spellDlg;
    TRewardCreatureDlg m_creatureDlg;
    TRewardTypeDlg* m_apDlg[s_kNumRewardTypes];
};

TRewardExperienceDlg::TRewardExperienceDlg() : TRewardTypeDlg(TRewardExperienceDlg::IDD)
{
    onFocusLost(IDC_EXPERIENCE_BONUS_EDIT, &TRewardExperienceDlg::OnKillFocusBonusEdit);
}

void TRewardExperienceDlg::setReward(const TSeersHut::TRewardExperience& reward)
{
    _m_bonusEdit.setText(std::to_string(reward.getBonus()));
}

std::auto_ptr<TSeersHut::TReward> TRewardExperienceDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardExperience(_m_bonus));
}

void TRewardExperienceDlg::onInit()
{
    control(IDC_REWARD_EXPERIENCE_STATIC).setText(SEditRewardDlgText::kExperienceBonusStaticStr);
    _m_bonus = 1;
    Dialog::onInit();
    _m_bonusEdit.setText("1");
    _m_bonusEdit.setLimit(TDigits<s_kMaxBonus>::getDigits());
    _m_bonusSpin.setRange(1, kMaxSpinQuantity);
}

void TRewardExperienceDlg::onOK()
{
    Dialog::onOK();
    _m_bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &_m_bonus);
    _m_bonus = ::clamp(1, _m_bonus, i32(s_kMaxBonus));
}

void TRewardExperienceDlg::OnKillFocusBonusEdit()
{
    i32 bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &bonus);
    if (bonus < 1 || bonus >= s_kMaxBonus) {
        bonus = ::clamp(1, bonus, i32(s_kMaxBonus));
        _m_bonusEdit.setText(std::to_string(bonus));
    }
}

TRewardManaDlg::TRewardManaDlg() : TRewardTypeDlg(TRewardManaDlg::IDD)
{
    onFocusLost(IDC_MANA_BONUS_EDIT, &TRewardManaDlg::OnKillFocusBonusEdit);
}

void TRewardManaDlg::setReward(const TSeersHut::TRewardMana& reward)
{
    _m_bonusEdit.setText(std::to_string(reward.getBonus()));
}

std::auto_ptr<TSeersHut::TReward> TRewardManaDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardMana(_m_bonus));
}

void TRewardManaDlg::onInit()
{
    control(IDC_REWARD_MANA_STATIC).setText(SEditRewardDlgText::kManaBonusStaticStr);
    Dialog::onInit();
    _m_bonusEdit.setText("1");
    _m_bonusEdit.setLimit(TDigits<s_kMaxBonus>::getDigits());
    _m_bonusSpin.setRange(1, s_kMaxBonus);
}

void TRewardManaDlg::onOK()
{
    Dialog::onOK();
    _m_bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &_m_bonus);
    _m_bonus = ::clamp(1, _m_bonus, i32(s_kMaxBonus));
}

void TRewardManaDlg::OnKillFocusBonusEdit()
{
    i32 bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &bonus);
    if (bonus < 1 || bonus >= s_kMaxBonus) {
        bonus = ::clamp(1, bonus, i32(s_kMaxBonus));
        _m_bonusEdit.setText(std::to_string(bonus));
    }
}

// The bonus of each radio, in radio order.
static const i32 g_moraleBonuses[kNumMoraleBonuses] = { 1, 2, 3 };

static const i32 g_luckBonuses[kNumLuckBonuses] = { 1, 2, 3 };

// The radio of a bonus, -1 for one that has none.
template <size_t numBonuses>
static i32 getBonusIndex(const i32 (&bonuses)[numBonuses], i32 bonus)
{
    const i32* const pFound = std::find(std::begin(bonuses), std::end(bonuses), bonus);
    return pFound == std::end(bonuses) ? -1 : i32(pFound - bonuses);
}

TRewardMoraleDlg::TRewardMoraleDlg() : TRewardTypeDlg(TRewardMoraleDlg::IDD)
{
    bindRadio(IDC_PLUS_ONE_RADIO, _m_bonusIndex);
}

void TRewardMoraleDlg::setReward(const TSeersHut::TRewardMorale& reward)
{
    _m_bonus = reward.getBonus();
    _m_bonusIndex = getBonusIndex(g_moraleBonuses, _m_bonus);
    showValues();
}

std::auto_ptr<TSeersHut::TReward> TRewardMoraleDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardMorale(_m_bonus));
}

void TRewardMoraleDlg::onInit()
{
    control(IDC_REWARD_MORALE_STATIC).setText(SEditRewardDlgText::kMoraleBonusStaticStr);
    _m_bonusIndex = 0;
    Dialog::onInit();
}

void TRewardMoraleDlg::onOK()
{
    Dialog::onOK();
    if (_m_bonusIndex != -1)
        _m_bonus = g_moraleBonuses[_m_bonusIndex];
}

TRewardLuckDlg::TRewardLuckDlg() : TRewardTypeDlg(TRewardLuckDlg::IDD)
{
    bindRadio(IDC_PLUS_ONE_RADIO, _m_bonusIndex);
}

void TRewardLuckDlg::setReward(const TSeersHut::TRewardLuck& reward)
{
    _m_bonus = reward.getBonus();
    _m_bonusIndex = getBonusIndex(g_luckBonuses, _m_bonus);
    showValues();
}

std::auto_ptr<TSeersHut::TReward> TRewardLuckDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardLuck(_m_bonus));
}

void TRewardLuckDlg::onInit()
{
    control(IDC_REWARD_LUCK_STATIC).setText(SEditRewardDlgText::kLuckBonusStaticStr);
    _m_bonusIndex = 0;
    Dialog::onInit();
}

void TRewardLuckDlg::onOK()
{
    Dialog::onOK();
    if (_m_bonusIndex != -1)
        _m_bonus = g_luckBonuses[_m_bonusIndex];
}

TRewardResourceDlg::TRewardResourceDlg() : TRewardTypeDlg(TRewardResourceDlg::IDD)
{
    onFocusLost(IDC_REWARD_QUANTITY_EDIT, &TRewardResourceDlg::OnKillFocusQuantityEdit);
}

void TRewardResourceDlg::setReward(const TSeersHut::TRewardResource& reward)
{
    _m_type = reward.getType();
    _m_typeCombo.select(_m_typeCombo.itemWith(_m_type));
    _m_quantityEdit.setText(std::to_string(reward.getQuantity()));
}

std::auto_ptr<TSeersHut::TReward> TRewardResourceDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardResource(_m_type, _m_quantity));
}

void TRewardResourceDlg::onInit()
{
    control(IDC_REWARD_RESOURCE_TYPE_STATIC).setText(SEditRewardDlgText::kResourceTypeStaticStr);
    control(IDC_QUEST_QUANTITY_STATIC).setText(SEditRewardDlgText::kQuantityStaticStr);
    Dialog::onInit();
    for (u32 type = 0; type < kNumGameResourceTypes; type++)
        _m_typeCombo.setItemData(_m_typeCombo.add(akGameResourceTypeTraits[type].m_name), type);
    _m_type = eResourceGold;
    _m_typeCombo.select(_m_typeCombo.itemWith(_m_type));
    _m_quantityEdit.setText("1");
    _m_quantityEdit.setLimit(TDigits<TSeersHut::TRewardResource::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.setRange(1, kMaxSpinQuantity);
}

void TRewardResourceDlg::onOK()
{
    Dialog::onOK();
    _m_type = TGameResourceType(_m_typeCombo.selectedData(_m_type));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    _m_quantity = ::clamp(1, quantity, i32(TSeersHut::TRewardResource::s_kMaxQuantity));
}

void TRewardResourceDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity < 1 || quantity > TSeersHut::TRewardResource::s_kMaxQuantity) {
        quantity = ::clamp(1, quantity, i32(TSeersHut::TRewardResource::s_kMaxQuantity));
        _m_quantityEdit.setText(std::to_string(quantity));
    }
}

TRewardPrimarySkillDlg::TRewardPrimarySkillDlg() : TRewardTypeDlg(TRewardPrimarySkillDlg::IDD)
{
    onFocusLost(IDC_REWARD_BONUS_EDIT, &TRewardPrimarySkillDlg::OnKillFocusBonusEdit);
}

void TRewardPrimarySkillDlg::setReward(const TSeersHut::TRewardPrimarySkill& reward)
{
    _m_skill = reward.getSkill();
    _m_skillCombo.select(_m_skillCombo.itemWith(_m_skill));
    _m_bonusEdit.setText(std::to_string(reward.getBonus()));
}

std::auto_ptr<TSeersHut::TReward> TRewardPrimarySkillDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardPrimarySkill(_m_skill, _m_bonus));
}

void TRewardPrimarySkillDlg::onInit()
{
    control(IDC_REWARD_PRIMARY_SKILL_STATIC).setText(SEditRewardDlgText::kPrimarySkillStaticStr);
    control(IDC_REWARD_BONUS_STATIC).setText(SEditRewardDlgText::kBonusStaticStr);
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++)
        _m_skillCombo.setItemData(_m_skillCombo.add(THero::s_akPrimarySkillTraits[skill].m_name), skill);
    _m_skill = ePriSkillAttack;
    _m_skillCombo.select(_m_skillCombo.itemWith(_m_skill));
    _m_bonusEdit.setText("1");
    _m_bonusEdit.setLimit(TDigits<s_kMaxBonus>::getDigits());
    _m_bonusSpin.setRange(1, s_kMaxBonus);
}

void TRewardPrimarySkillDlg::onOK()
{
    Dialog::onOK();
    _m_skill = TPrimarySkill(_m_skillCombo.selectedData(_m_skill));
    _m_bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &_m_bonus);
    _m_bonus = ::clamp(1, _m_bonus, i32(s_kMaxBonus));
}

void TRewardPrimarySkillDlg::OnKillFocusBonusEdit()
{
    i32 bonus = 0;
    sscanf(_m_bonusEdit.text().c_str(), "%d", &bonus);
    if (bonus < 1 || bonus > s_kMaxBonus) {
        bonus = ::clamp(1, bonus, i32(s_kMaxBonus));
        _m_bonusEdit.setText(std::to_string(bonus));
    }
}

TRewardSecondarySkillDlg::TRewardSecondarySkillDlg() : TRewardTypeDlg(TRewardSecondarySkillDlg::IDD)
{
}

void TRewardSecondarySkillDlg::setReward(const TSeersHut::TRewardSecondarySkill& reward)
{
    _m_skill = reward.getSkill();
    _m_skillCombo.select(_m_skillCombo.itemWith(_m_skill));
    _m_mastery = reward.getMastery();
    _m_masteryCombo.select(_m_masteryCombo.itemWith(_m_mastery));
}

std::auto_ptr<TSeersHut::TReward> TRewardSecondarySkillDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardSecondarySkill(_m_skill, _m_mastery));
}

void TRewardSecondarySkillDlg::onInit()
{
    control(IDC_REWARD_SECONDARY_SKILL_STATIC).setText(SEditRewardDlgText::kSecondarySkillStaticStr);
    control(IDC_REWARD_MASTERY_STATIC).setText(SEditRewardDlgText::kMasteryStaticStr);
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumSecSkills; skill++)
        _m_skillCombo.setItemData(_m_skillCombo.add(THero::s_akSecondarySkillTraits[skill].m_name), skill);
    _m_skillCombo.select(0);
    _m_skill = TSecondarySkill(_m_skillCombo.itemData(0));
    for (u32 mastery = eMasteryBasic; mastery < eMasteryBasic + kNumMasteries; mastery++)
        _m_masteryCombo.setItemData(
            _m_masteryCombo.add(THero::s_akSkillMasteryTraits[mastery - eMasteryBasic].m_name), mastery);
    _m_mastery = eMasteryBasic;
    _m_masteryCombo.select(_m_masteryCombo.itemWith(_m_mastery));
}

void TRewardSecondarySkillDlg::onOK()
{
    Dialog::onOK();
    _m_skill = TSecondarySkill(_m_skillCombo.selectedData(_m_skill));
    _m_mastery = TSkillMastery(_m_masteryCombo.selectedData(_m_mastery));
}

TRewardArtifactDlg::TRewardArtifactDlg(EGameVersion mapVersion)
    : TRewardTypeDlg(TRewardArtifactDlg::IDD), _m_mapVersion(mapVersion)
{
}

void TRewardArtifactDlg::setReward(const TSeersHut::TRewardArtifact& reward)
{
    _m_artifact = reward.getArtifact();
    _m_artifactCombo.select(_m_artifactCombo.itemWith(_m_artifact));
}

std::auto_ptr<TSeersHut::TReward> TRewardArtifactDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardArtifact(_m_artifact));
}

void TRewardArtifactDlg::onInit()
{
    control(IDC_REWARD_ARTIFACT_STATIC).setText(SEditRewardDlgText::kArtifactStaticStr);
    Dialog::onInit();
    u32 numArtifacts;
    if (_m_mapVersion >= GAME_VERSION_SOD)
        numArtifacts = kNumArtifacts;
    else
        numArtifacts = _m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts;
    for (u32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial))
            _m_artifactCombo.setItemData(_m_artifactCombo.add(akArtifactTraits[artifact].m_name), artifact);
    }
    _m_artifactCombo.select(0);
    _m_artifact = TArtifact(_m_artifactCombo.itemData(0));
}

void TRewardArtifactDlg::onOK()
{
    Dialog::onOK();
    _m_artifact = TArtifact(_m_artifactCombo.selectedData(_m_artifact));
}

TRewardSpellDlg::TRewardSpellDlg() : TRewardTypeDlg(TRewardSpellDlg::IDD)
{
}

void TRewardSpellDlg::setReward(const TSeersHut::TRewardSpell& reward)
{
    _m_spell = reward.getSpell();
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

std::auto_ptr<TSeersHut::TReward> TRewardSpellDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardSpell(_m_spell));
}

void TRewardSpellDlg::onInit()
{
    control(IDC_REWARD_SPELL_STATIC).setText(SEditRewardDlgText::kSpellStaticStr);
    Dialog::onInit();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
            && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellCombo.setItemData(_m_spellCombo.add(akSpellTraits[spell].m_name), spell);
    }
    _m_spell = eSpellMagicBolt;
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

void TRewardSpellDlg::onOK()
{
    Dialog::onOK();
    _m_spell = SpellID(_m_spellCombo.selectedData(_m_spell));
}

TRewardCreatureDlg::TRewardCreatureDlg(EGameVersion mapVersion)
    : TRewardTypeDlg(TRewardCreatureDlg::IDD), _m_mapVersion(mapVersion)
{
    onFocusLost(IDC_STACK_QUANTITY_EDIT, &TRewardCreatureDlg::OnKillFocusQuantityEdit);
}

void TRewardCreatureDlg::setReward(const TSeersHut::TRewardCreature& reward)
{
    _m_creatureStack = reward.getCreatureStack();
    _m_creatureCombo.select(_m_creatureCombo.itemWith(_m_creatureStack.getCreatureType()));
    _m_quantityEdit.setText(std::to_string(_m_creatureStack.getQuantity()));
}

std::auto_ptr<TSeersHut::TReward> TRewardCreatureDlg::getReward() const
{
    return std::auto_ptr<TSeersHut::TReward>(new TSeersHut::TRewardCreature(_m_creatureStack));
}

void TRewardCreatureDlg::onInit()
{
    control(IDC_QUEST_CREATURE_TYPE_STATIC).setText(SEditRewardDlgText::kCreatureTypeStaticStr);
    control(IDC_QUEST_QUANTITY_STATIC).setText(SEditRewardDlgText::kQuantityStaticStr);
    Dialog::onInit();
    u32 numCreatures = _m_mapVersion >= GAME_VERSION_AB ? kNumCreatureTypes : eCreaturePixie;
    for (u32 creature = 0; creature < numCreatures; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0)
            insertCreature(_m_creatureCombo, TCreatureType(creature));
    }
    _m_creatureCombo.select(0);
    _m_quantityEdit.setText("1");
    _m_quantityEdit.setLimit(TDigits<TCreatureStack::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.setRange(1, TCreatureStack::s_kMaxQuantity);
}

void TRewardCreatureDlg::onOK()
{
    Dialog::onOK();
    _m_creatureStack.setCreatureType(
        TCreatureType(_m_creatureCombo.selectedData(_m_creatureStack.getCreatureType())));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    _m_creatureStack.setQuantity(::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity)));
}

void TRewardCreatureDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity < 1 || quantity > TCreatureStack::s_kMaxQuantity) {
        quantity = ::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity));
        _m_quantityEdit.setText(std::to_string(quantity));
    }
}

TEditRewardDlg::_TPages::_TPages(EGameVersion mapVersion) : m_artifactDlg(mapVersion), m_creatureDlg(mapVersion)
{
    m_apDlg[eRewardNone] = &m_noneDlg;
    m_apDlg[eRewardExperience] = &m_experienceDlg;
    m_apDlg[eRewardMana] = &m_manaDlg;
    m_apDlg[eRewardMorale] = &m_moraleDlg;
    m_apDlg[eRewardLuck] = &m_luckDlg;
    m_apDlg[eRewardResource] = &m_resourceDlg;
    m_apDlg[eRewardPrimarySkill] = &m_primarySkillDlg;
    m_apDlg[eRewardSecondarySkill] = &m_secondarySkillDlg;
    m_apDlg[eRewardArtifact] = &m_artifactDlg;
    m_apDlg[eRewardSpell] = &m_spellDlg;
    m_apDlg[eRewardCreature] = &m_creatureDlg;
}

// Each reward kind's radio.
static const i32 g_rewardTypeRadioIds[TEditRewardDlg::s_kNumRewardTypes] = {
    IDC_NONE_RADIO,
    IDC_EXPERIENCE_RADIO,
    IDC_MANA_RADIO,
    IDC_MORALE_RADIO,
    IDC_LUCK_RADIO,
    IDC_RESOURCE_RADIO,
    IDC_PRIMARY_SKILL_RADIO,
    IDC_SECONDARY_SKILL_RADIO,
    IDC_ARTIFACT_RADIO,
    IDC_SPELL_RADIO,
    IDC_CREATURES_RADIO
};

// The dialog edits a copy of the reward.
TEditRewardDlg::TEditRewardDlg(const TSeersHut::TReward* pReward, EGameVersion mapVersion)
    : Dialog(TEditRewardDlg::IDD), _m_pPages(std::make_unique<_TPages>(mapVersion))
{
    _m_rewardType = -1;
    if (pReward != NULL)
        _m_pReward = pReward->clone();
    bindRadio(IDC_NONE_RADIO, _m_rewardType);
    for (i32 id : g_rewardTypeRadioIds)
        onClick(id, &TEditRewardDlg::OnRewardTypeRadio);
}

TEditRewardDlg::~TEditRewardDlg() = default;

std::auto_ptr<TSeersHut::TReward> TEditRewardDlg::getReward()
{
    std::auto_ptr<TSeersHut::TReward> pReward(_m_pReward);
    _m_pReward = std::auto_ptr<TSeersHut::TReward>();
    return pReward;
}

void TEditRewardDlg::_showPage(i32 rewardType)
{
    _m_pPages->m_apDlg[_m_rewardType]->show(false);
    _m_rewardType = rewardType;
    showValues();
    _m_pPages->m_apDlg[rewardType]->show();
}

void TEditRewardDlg::visit(const TSeersHut::TRewardExperience& reward)
{
    _m_pPages->m_experienceDlg.setReward(reward);
    _showPage(eRewardExperience);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardMana& reward)
{
    _m_pPages->m_manaDlg.setReward(reward);
    _showPage(eRewardMana);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardMorale& reward)
{
    _m_pPages->m_moraleDlg.setReward(reward);
    _showPage(eRewardMorale);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardLuck& reward)
{
    _m_pPages->m_luckDlg.setReward(reward);
    _showPage(eRewardLuck);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardResource& reward)
{
    _m_pPages->m_resourceDlg.setReward(reward);
    _showPage(eRewardResource);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardPrimarySkill& reward)
{
    _m_pPages->m_primarySkillDlg.setReward(reward);
    _showPage(eRewardPrimarySkill);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardSecondarySkill& reward)
{
    _m_pPages->m_secondarySkillDlg.setReward(reward);
    _showPage(eRewardSecondarySkill);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardArtifact& reward)
{
    _m_pPages->m_artifactDlg.setReward(reward);
    _showPage(eRewardArtifact);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardSpell& reward)
{
    _m_pPages->m_spellDlg.setReward(reward);
    _showPage(eRewardSpell);
}

void TEditRewardDlg::visit(const TSeersHut::TRewardCreature& reward)
{
    _m_pPages->m_creatureDlg.setReward(reward);
    _showPage(eRewardCreature);
}

// Make every page and put it where the frame is, show the none page, and then
// the page of the reward being edited.
void TEditRewardDlg::onInit()
{
    setText(SEditRewardDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_SELECT_REWARD_TYPE_STATIC).setText(SEditRewardDlgText::kSelectRewardTypeStaticStr);
    control(IDC_NONE_RADIO).setText(SEditRewardDlgText::kNoneRadioStr);
    control(IDC_EXPERIENCE_RADIO).setText(SEditRewardDlgText::kExperienceRadioStr);
    control(IDC_MANA_RADIO).setText(SEditRewardDlgText::kManaRadioStr);
    control(IDC_MORALE_RADIO).setText(SEditRewardDlgText::kMoraleRadioStr);
    control(IDC_LUCK_RADIO).setText(SEditRewardDlgText::kLuckRadioStr);
    control(IDC_RESOURCE_RADIO).setText(SEditRewardDlgText::kResourceRadioStr);
    control(IDC_PRIMARY_SKILL_RADIO).setText(SEditRewardDlgText::kPrimarySkillRadioStr);
    control(IDC_SECONDARY_SKILL_RADIO).setText(SEditRewardDlgText::kSecondarySkillRadioStr);
    control(IDC_ARTIFACT_RADIO).setText(SEditRewardDlgText::kArtifactRadioStr);
    control(IDC_SPELL_RADIO).setText(SEditRewardDlgText::kSpellRadioStr);
    control(IDC_CREATURES_RADIO).setText(SEditRewardDlgText::kCreaturesRadioStr);
    _m_rewardType = eRewardNone;
    Dialog::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    // Each page goes right behind the frame, so the first one comes last.
    for (u32 rewardType = s_kNumRewardTypes; rewardType > 0;) {
        TRewardTypeDlg* pDlg = _m_pPages->m_apDlg[--rewardType];
        pDlg->create(*this);
        pDlg->placeAt(frame);
    }
    frame.remove();
    _m_pPages->m_apDlg[eRewardNone]->show();
    if (_m_pReward.get() != NULL)
        _m_pReward->accept(this);
}

// Take the shown page's reward; the none page gives no reward.
void TEditRewardDlg::onOK()
{
    Dialog::onOK();
    TRewardTypeDlg* pDlg = _m_pPages->m_apDlg[_m_rewardType];
    pDlg->onOK();
    _m_pReward = pDlg->getReward();
}

void TEditRewardDlg::OnRewardTypeRadio()
{
    _m_pPages->m_apDlg[_m_rewardType]->show(false);
    takeValues();
    _m_pPages->m_apDlg[_m_rewardType]->show();
}
