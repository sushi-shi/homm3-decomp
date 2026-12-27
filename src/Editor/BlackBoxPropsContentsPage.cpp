// The contents page of the black box and event property sheets. Each
// category's panel edits a copy of the box's contents; the list panels
// add, edit and remove entries (Delete removes the selected one) and keep
// their add buttons enabled while there is room. A new entry goes before
// the selected one, or last when none is selected.
#include "Editor/common.h"

#include <stdio.h>

#include <algorithm>
#include <bitset>

#include "artifact.h"
#include "Editor/BlackBoxPropsContentsPage.h"
#include "Editor/Digits.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"
#include "Editor/SelectArtifactDlg.h"

namespace {
// The experience a box gives.
class TExperienceBonusDlg : public dialogs::Dialog {
public:
    explicit TExperienceBonusDlg(const TBlackBox* pBlackBox);

    i32 getExperienceBonus() const { return _m_experienceBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_EXPERIENCE_BONUS };

    void onOK() override;

protected:
    void onInit() override;

private:
    const TBlackBox* _m_pBlackBox;
    dialogs::Edit& _m_experienceBonusEdit = get<dialogs::Edit>(IDC_EXPERIENCE_BONUS_EDIT);
    dialogs::Spin& _m_experienceBonusSpin = get<dialogs::Spin>(IDC_EXPERIENCE_BONUS_SPIN);
    i32 _m_experienceBonus;
    bool _m_bModified;
};

// The mana a box gives or takes.
class TManaBonusDlg : public dialogs::Dialog {
public:
    explicit TManaBonusDlg(const TBlackBox* pBlackBox);

    i32 getManaBonus() const { return _m_manaBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MANA_BONUS };

    void onOK() override;

protected:
    void onInit() override;

private:
    const TBlackBox* _m_pBlackBox;
    dialogs::Edit& _m_manaBonusEdit = get<dialogs::Edit>(IDC_MANA_BONUS_EDIT);
    dialogs::Spin& _m_manaBonusSpin = get<dialogs::Spin>(IDC_MANA_BONUS_SPIN);
    i32 _m_take;
    i32 _m_manaBonus;
    bool _m_bModified;
};

// The morale a box gives or takes: one radio per bonus.
class TMoraleBonusDlg : public dialogs::Dialog {
public:
    explicit TMoraleBonusDlg(const TBlackBox* pBlackBox);

    i32 getMoraleBonus() const { return _m_moraleBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MORALE_BONUS };

    void onOK() override;

protected:
    void onInit() override;

private:
    static const i32 _s_kaBonus[TBlackBox::TContents::s_kMaxMoraleBonus - TBlackBox::TContents::s_kMinMoraleBonus + 1];

    const TBlackBox* _m_pBlackBox;
    i32 _m_bonusIndex;
    i32 _m_moraleBonus;
    bool _m_bModified;
};

// The luck a box gives or takes: one radio per bonus.
class TLuckBonusDlg : public dialogs::Dialog {
public:
    explicit TLuckBonusDlg(const TBlackBox* pBlackBox);

    i32 getLuckBonus() const { return _m_luckBonus; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_LUCK_BONUS };

    void onOK() override;

protected:
    void onInit() override;

private:
    static const i32 _s_kaBonus[TBlackBox::TContents::s_kMaxLuckBonus - TBlackBox::TContents::s_kMinLuckBonus + 1];

    const TBlackBox* _m_pBlackBox;
    i32 _m_bonusIndex;
    i32 _m_luckBonus;
    bool _m_bModified;
};

// The resources a box gives or takes: the resource quantities dialog in
// place of a frame control.
class TResourcesDlg : public dialogs::Dialog {
public:
    explicit TResourcesDlg(const TBlackBox* pBlackBox);

    const TResourceQuantities& getResourceQuantities() const
    {
        return _m_resourceQuantitiesDlg.getResourceQuantities();
    }
    bool wasModified() const { return _m_resourceQuantitiesDlg.wasModified(); }

    enum { IDD = IDD_RESOURCES_CONTENTS };

    void onOK() override;

protected:
    void onInit() override;

private:
    TResourceQuantitiesDlg _m_resourceQuantitiesDlg;
};

// The primary skill bonuses a box gives.
class TPrimarySkillBonusesDlg : public dialogs::Dialog {
public:
    explicit TPrimarySkillBonusesDlg(const TBlackBox* pBlackBox);

    const TPrimarySkillBonuses& getPrimarySkillBonuses() const { return _m_primarySkillBonuses; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_PRIMARY_SKILL_BONUSES };

    void onOK() override;

protected:
    void onInit() override;

private:
    // One skill's edit and spin.
    struct _TSkillControls {
        dialogs::Edit* m_pEdit;
        dialogs::Spin* m_pSpin;
    };

    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    TPrimarySkillBonuses _m_primarySkillBonuses;
    _TSkillControls _m_aSkillControls[kNumPrimarySkills];
};

// A secondary skill and its mastery, the skill among the available ones.
class TEditSecondarySkillDlg : public dialogs::Dialog {
public:
    // A new skill: the first available one, basic.
    explicit TEditSecondarySkillDlg(const std::bitset<kNumSecSkills>& abAvailableSkill);
    TEditSecondarySkillDlg(const std::bitset<kNumSecSkills>& abAvailableSkill, const TSecondarySkillRecord& record);

    const TSecondarySkillRecord& getRecord() const { return _m_record; }

    enum { IDD = IDD_EDIT_SECONDARY_SKILL };

protected:
    void onInit() override;
    void onOK() override;

private:
    TSecondarySkillRecord _m_record;
    std::bitset<kNumSecSkills> _m_abAvailableSkill;
    dialogs::Combo& _m_typeCombo = get<dialogs::Combo>(IDC_TYPE_COMBO);
    i32 _m_masteryIndex;
};

// The secondary skills a box gives, at most s_kMaxSecSkills.
class TSecondarySkillsDlg : public dialogs::Dialog {
public:
    explicit TSecondarySkillsDlg(const TBlackBox* pBlackBox);

    const std::vector<TSecondarySkillRecord>& getSecondarySkills() const { return _m_aSecondarySkill; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SECONDARY_SKILLS_CONTENTS };

    void onOK() override;

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnListKey(dialogs::KeyPress press);

private:
    std::bitset<kNumSecSkills> _getAvailableSkills() const;

    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    std::vector<TSecondarySkillRecord> _m_aSecondarySkill;
    dialogs::List& _m_list = get<dialogs::List>(IDC_SEC_SKILLS_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_SEC_SKILLS_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_SEC_SKILLS_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_SEC_SKILLS_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_SEC_SKILLS_REMOVE_ALL_BUTTON);
};

// The artifacts a box gives, at most s_kMaxArtifacts.
class TArtifactsDlg : public dialogs::Dialog {
public:
    TArtifactsDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    const std::vector<TArtifact>& getArtifacts() const { return _m_aArtifact; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ARTIFACTS_CONTENTS };

    void onOK() override;

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnListKey(dialogs::KeyPress press);

private:
    const TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::vector<TArtifact> _m_aArtifact;
    dialogs::List& _m_list = get<dialogs::List>(IDC_ARTIFACT_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_ARTIFACTS_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_ARTIFACTS_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_ARTIFACTS_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_ARTIFACTS_REMOVE_ALL_BUTTON);
};

// Picks a spell among the available ones.
class TSelectSpellDlg : public dialogs::Dialog {
public:
    TSelectSpellDlg(const std::bitset<kNumSpells>& abAvailableSpell, SpellID spell);

    SpellID getSpell() const { return _m_spell; }

    enum { IDD = IDD_SELECT_SPELL };

protected:
    void onInit() override;
    void onOK() override;
    void OnSelChangeList();
    void OnDblclkList();

private:
    SpellID _m_spell;
    std::bitset<kNumSpells> _m_abAvailableSpell;
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    dialogs::List& _m_list = get<dialogs::List>(IDC_SPELL_LIST);
};

// The spells a box gives, each at most once.
class TSpellsDlg : public dialogs::Dialog {
public:
    explicit TSpellsDlg(const TBlackBox* pBlackBox);

    const std::vector<SpellID>& getSpells() const { return _m_aSpell; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SPELLS_CONTENTS };

    void onOK() override;

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnListKey(dialogs::KeyPress press);

private:
    const TBlackBox* _m_pBlackBox;
    bool _m_bModified;
    std::vector<SpellID> _m_aSpell;
    std::bitset<kNumSpells> _m_abAvailableSpell;
    dialogs::List& _m_list = get<dialogs::List>(IDC_SPELL_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_SPELLS_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_SPELLS_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_SPELLS_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_SPELLS_REMOVE_ALL_BUTTON);
};

// The creatures a box gives, at most s_kMaxCreatureStacks stacks.
class TCreaturesDlg : public dialogs::Dialog {
public:
    TCreaturesDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    const std::vector<TCreatureStack>& getCreatureStacks() const { return _m_aCreatureStack; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_CREATURES_CONTENTS };

    void onOK() override;

protected:
    void onInit() override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnSelChangeList();
    void OnDblclkList();
    bool OnListKey(dialogs::KeyPress press);

private:
    const TBlackBox* _m_pBlackBox;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::vector<TCreatureStack> _m_aCreatureStack;
    dialogs::List& _m_list = get<dialogs::List>(IDC_CREATURES_LIST);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_CREATURES_ADD_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_CREATURES_EDIT_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_CREATURES_REMOVE_BUTTON);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_CREATURES_REMOVE_ALL_BUTTON);
};

// The item data of a row that shows a skill and its mastery, or a creature
// and its quantity:
//
//      31            16 15             0
//     +----------------+----------------+
//     | mastery or     | skill or       |
//     | quantity       | creature       |
//     +----------------+----------------+
intptr_t rowData(u32 type, u32 amount)
{
    return type | amount << 16;
}

u32 typeOf(intptr_t data)
{
    return data & 0xffff;
}

u32 amountOf(intptr_t data)
{
    return data >> 16 & 0xffff;
}

// The highest experience that the arrows reach; more can be typed.
const i32 kMaxSpinExperience = 0x7fff;

// The tab stop of the second column in the lists of skills and creatures, in
// dialog units.
const i32 kSecondColumnTabStop = 171;
}

// The page's panels, allocated together.
struct TBlackBoxPropsContentsPage::_TDialogs {
    _TDialogs(const TBlackBox* pBlackBox, EGameVersion mapVersion);

    TExperienceBonusDlg m_experienceBonusDlg;
    TManaBonusDlg m_manaBonusDlg;
    TMoraleBonusDlg m_moraleBonusDlg;
    TLuckBonusDlg m_luckBonusDlg;
    TResourcesDlg m_resourcesDlg;
    TPrimarySkillBonusesDlg m_primarySkillBonusesDlg;
    TSecondarySkillsDlg m_secondarySkillsDlg;
    TArtifactsDlg m_artifactsDlg;
    TSpellsDlg m_spellsDlg;
    TCreaturesDlg m_creaturesDlg;
};

TExperienceBonusDlg::TExperienceBonusDlg(const TBlackBox* pBlackBox)
    : Dialog(TExperienceBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_experienceBonus(0),
      _m_bModified(false)
{
}

void TExperienceBonusDlg::onInit()
{
    control(IDC_EXPERIENCE_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kExperienceBonusStaticStr);
    _m_bModified = false;
    _m_experienceBonus = _m_pBlackBox->getContents().getExperienceBonus();
    Dialog::onInit();
    _m_experienceBonusEdit.setLimit(TDigits<TBlackBox::TContents::s_kMaxExperienceBonus>::getDigits());
    _m_experienceBonusSpin.setRange(0, kMaxSpinExperience);
    _m_experienceBonusEdit.setText(to_string(_m_experienceBonus));
}

// An empty edit leaves the bonus as it was.
void TExperienceBonusDlg::onOK()
{
    Dialog::onOK();
    sscanf(_m_experienceBonusEdit.text().c_str(), "%d", &_m_experienceBonus);
    _m_bModified = _m_bModified || _m_experienceBonus != _m_pBlackBox->getContents().getExperienceBonus();
}

TManaBonusDlg::TManaBonusDlg(const TBlackBox* pBlackBox)
    : Dialog(TManaBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_take(0),
      _m_manaBonus(0),
      _m_bModified(false)
{
    bindRadio(IDC_GIVE_MANA_RADIO, _m_take);
}

// The give and take radios hold the bonus's sign, the edit its amount.
void TManaBonusDlg::onInit()
{
    control(IDC_MANA_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kManaBonusStaticStr);
    control(IDC_GIVE_MANA_RADIO).setText(SBlackBoxPropsContentsPageText::kGiveRadioStr);
    control(IDC_TAKE_MANA_RADIO).setText(SBlackBoxPropsContentsPageText::kTakeRadioStr);
    _m_bModified = false;
    _m_manaBonus = _m_pBlackBox->getContents().getManaBonus();
    _m_take = _m_manaBonus < 0;
    Dialog::onInit();
    _m_manaBonusEdit.setLimit(TDigits<TBlackBox::TContents::s_kMaxManaBonus>::getDigits());
    _m_manaBonusSpin.setRange(0, TBlackBox::TContents::s_kMaxManaBonus);
    _m_manaBonusEdit.setText(to_string(_m_manaBonus < 0 ? -_m_manaBonus : _m_manaBonus));
}

void TManaBonusDlg::onOK()
{
    Dialog::onOK();
    _m_manaBonus = 0;
    sscanf(_m_manaBonusEdit.text().c_str(), "%d", &_m_manaBonus);
    if (_m_take)
        _m_manaBonus = -_m_manaBonus;
    _m_bModified = _m_bModified || _m_manaBonus != _m_pBlackBox->getContents().getManaBonus();
}

// The bonus of each radio, in the dialog's order: none, +1 to +3, then -1
// to -3.
const i32 TMoraleBonusDlg::_s_kaBonus[] = { 0, 1, 2, 3, -1, -2, -3 };

TMoraleBonusDlg::TMoraleBonusDlg(const TBlackBox* pBlackBox)
    : Dialog(TMoraleBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bonusIndex(-1),
      _m_moraleBonus(0),
      _m_bModified(false)
{
    bindRadio(IDC_NONE_RADIO, _m_bonusIndex);
}

void TMoraleBonusDlg::onInit()
{
    control(IDC_MORALE_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kMoraleBonusStaticStr);
    control(IDC_NONE_RADIO).setText(SBlackBoxPropsContentsPageText::kNoneRadioStr);
    control(IDC_PLUS_ONE_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusOneRadioStr);
    control(IDC_PLUS_TWO_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusTwoRadioStr);
    control(IDC_PLUS_THREE_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusThreeRadioStr);
    control(IDC_MINUS_ONE_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusOneRadioStr);
    control(IDC_MINUS_TWO_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusTwoRadioStr);
    control(IDC_MINUS_THREE_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusThreeRadioStr);
    _m_bModified = false;
    _m_moraleBonus = _m_pBlackBox->getContents().getMoraleBonus();
    _m_bonusIndex = std::find(std::begin(_s_kaBonus), std::end(_s_kaBonus), _m_moraleBonus) - _s_kaBonus;
    Dialog::onInit();
}

// A bonus without a radio, which only another program gives a box, stays.
void TMoraleBonusDlg::onOK()
{
    Dialog::onOK();
    if (_m_bonusIndex != -1)
        _m_moraleBonus = _s_kaBonus[_m_bonusIndex];
    _m_bModified = _m_bModified || _m_moraleBonus != _m_pBlackBox->getContents().getMoraleBonus();
}

// The bonus of each radio, as for morale.
const i32 TLuckBonusDlg::_s_kaBonus[] = { 0, 1, 2, 3, -1, -2, -3 };

TLuckBonusDlg::TLuckBonusDlg(const TBlackBox* pBlackBox)
    : Dialog(TLuckBonusDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bonusIndex(-1),
      _m_luckBonus(0),
      _m_bModified(false)
{
    bindRadio(IDC_NONE_RADIO, _m_bonusIndex);
}

void TLuckBonusDlg::onInit()
{
    control(IDC_LUCK_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kLuckBonusStaticStr);
    control(IDC_NONE_RADIO).setText(SBlackBoxPropsContentsPageText::kNoneRadioStr);
    control(IDC_PLUS_ONE_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusOneRadioStr);
    control(IDC_PLUS_TWO_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusTwoRadioStr);
    control(IDC_PLUS_THREE_RADIO).setText(SBlackBoxPropsContentsPageText::kPlusThreeRadioStr);
    control(IDC_MINUS_ONE_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusOneRadioStr);
    control(IDC_MINUS_TWO_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusTwoRadioStr);
    control(IDC_MINUS_THREE_RADIO).setText(SBlackBoxPropsContentsPageText::kMinusThreeRadioStr);
    _m_bModified = false;
    _m_luckBonus = _m_pBlackBox->getContents().getLuckBonus();
    _m_bonusIndex = std::find(std::begin(_s_kaBonus), std::end(_s_kaBonus), _m_luckBonus) - _s_kaBonus;
    Dialog::onInit();
}

// A bonus without a radio stays, as for morale.
void TLuckBonusDlg::onOK()
{
    Dialog::onOK();
    if (_m_bonusIndex != -1)
        _m_luckBonus = _s_kaBonus[_m_bonusIndex];
    _m_bModified = _m_bModified || _m_luckBonus != _m_pBlackBox->getContents().getLuckBonus();
}

TResourcesDlg::TResourcesDlg(const TBlackBox* pBlackBox)
    : Dialog(TResourcesDlg::IDD),
      _m_resourceQuantitiesDlg(pBlackBox->getContents().getResourceQuantities())
{
}

// Move the resource quantities dialog to the frame control's place, behind
// it in the tab order, and remove the frame.
void TResourcesDlg::onInit()
{
    _m_resourceQuantitiesDlg.create(*this);
    Dialog::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    _m_resourceQuantitiesDlg.placeAt(frame);
    frame.remove();
}

void TResourcesDlg::onOK()
{
    Dialog::onOK();
    _m_resourceQuantitiesDlg.onOK();
}

// Each primary skill's edit and spin.
static const i32 g_rewardSkillControlIds[kNumPrimarySkills][2] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

TPrimarySkillBonusesDlg::TPrimarySkillBonusesDlg(const TBlackBox* pBlackBox)
    : Dialog(TPrimarySkillBonusesDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_pEdit = &get<dialogs::Edit>(g_rewardSkillControlIds[skill][0]);
        _m_aSkillControls[skill].m_pSpin = &get<dialogs::Spin>(g_rewardSkillControlIds[skill][1]);
    }
}

void TPrimarySkillBonusesDlg::onInit()
{
    control(IDC_ATTACK_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kAttackSkillStaticStr);
    control(IDC_DEFENSE_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kDefenseSkillStaticStr);
    control(IDC_SPELL_POWER_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kSpellPowerStaticStr);
    control(IDC_KNOWLEDGE_BONUS_STATIC).setText(SBlackBoxPropsContentsPageText::kKnowledgeStaticStr);
    _m_bModified = false;
    _m_primarySkillBonuses = _m_pBlackBox->getContents().getPrimarySkillBonuses();
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_pEdit->setLimit(TDigits<TPrimarySkillBonuses::s_kMax>::getDigits());
        _m_aSkillControls[skill].m_pEdit->setText(to_string(_m_primarySkillBonuses.get(TPrimarySkill(skill))));
        _m_aSkillControls[skill].m_pSpin->setRange(0, TPrimarySkillBonuses::s_kMax);
    }
}

void TPrimarySkillBonusesDlg::onOK()
{
    Dialog::onOK();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        i32 bonus = 0;
        sscanf(_m_aSkillControls[skill].m_pEdit->text().c_str(), "%d", &bonus);
        _m_primarySkillBonuses.set(TPrimarySkill(skill), bonus);
    }
    _m_bModified = _m_bModified || _m_primarySkillBonuses != _m_pBlackBox->getContents().getPrimarySkillBonuses();
}

static TSecondarySkillRecord getFirstAvailableSkill(const std::bitset<kNumSecSkills>& abAvailableSkill);

TEditSecondarySkillDlg::TEditSecondarySkillDlg(const std::bitset<kNumSecSkills>& abAvailableSkill)
    : TEditSecondarySkillDlg(abAvailableSkill, getFirstAvailableSkill(abAvailableSkill))
{
}

// An existing skill, which stays available to itself.
TEditSecondarySkillDlg::TEditSecondarySkillDlg(const std::bitset<kNumSecSkills>& abAvailableSkill,
                                               const TSecondarySkillRecord& record)
    : Dialog(TEditSecondarySkillDlg::IDD),
      _m_record(record),
      _m_abAvailableSkill(abAvailableSkill),
      _m_masteryIndex(0)
{
    _m_abAvailableSkill[record.getType()] = true;
    bindRadio(IDC_BASIC_RADIO, _m_masteryIndex);
}

// The first available skill at basic mastery. Some skill must be available.
static TSecondarySkillRecord getFirstAvailableSkill(const std::bitset<kNumSecSkills>& abAvailableSkill)
{
    u32 skill = 0;
    while (!abAvailableSkill.test(skill))
        skill++;
    return TSecondarySkillRecord(TSecondarySkill(skill), eMasteryBasic);
}

// The type combo lists the available skills; the mastery radios run from
// basic to expert.
void TEditSecondarySkillDlg::onInit()
{
    setText(kEditSecondarySkillCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_TYPE_STATIC).setText(SEditSecondarySkillDlgText::kTypeStaticStr);
    control(IDC_MASTERY_STATIC).setText(SEditSecondarySkillDlgText::kMasteryStaticStr);
    control(IDC_BASIC_RADIO).setText(SEditSecondarySkillDlgText::kBasicRadioStr);
    control(IDC_ADVANCED_RADIO).setText(SEditSecondarySkillDlgText::kAdvancedRadioStr);
    control(IDC_EXPERT_RADIO).setText(SEditSecondarySkillDlgText::kExpertRadioStr);
    _m_masteryIndex = _m_record.getMastery() - eMasteryBasic;
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumSecSkills; skill++) {
        if (_m_abAvailableSkill[skill])
            _m_typeCombo.setItemData(_m_typeCombo.add(THero::s_akSecondarySkillTraits[skill].m_name), skill);
    }
    _m_typeCombo.select(_m_typeCombo.itemWith(_m_record.getType()));
}

void TEditSecondarySkillDlg::onOK()
{
    Dialog::onOK();
    _m_record = TSecondarySkillRecord(TSecondarySkill(_m_typeCombo.itemData(_m_typeCombo.selected())),
                                      TSkillMastery(_m_masteryIndex + eMasteryBasic));
}

// A list row: the skill's name, a tab, then its mastery.
static string getSecondarySkillText(TSecondarySkill skill, TSkillMastery mastery)
{
    return string(THero::s_akSecondarySkillTraits[skill].m_name) + "\t"
           + THero::s_akSkillMasteryTraits[mastery - eMasteryBasic].m_name;
}

TSecondarySkillsDlg::TSecondarySkillsDlg(const TBlackBox* pBlackBox)
    : Dialog(TSecondarySkillsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
    onClick(IDC_SEC_SKILLS_ADD_BUTTON, &TSecondarySkillsDlg::OnAddButton);
    onClick(IDC_SEC_SKILLS_EDIT_BUTTON, &TSecondarySkillsDlg::OnEditButton);
    onClick(IDC_SEC_SKILLS_REMOVE_BUTTON, &TSecondarySkillsDlg::OnRemoveButton);
    onClick(IDC_SEC_SKILLS_REMOVE_ALL_BUTTON, &TSecondarySkillsDlg::OnRemoveAllButton);
    onSelect(IDC_SEC_SKILLS_LIST, &TSecondarySkillsDlg::OnSelChangeList);
    onDoubleClick(IDC_SEC_SKILLS_LIST, &TSecondarySkillsDlg::OnDblclkList);
    onKey(IDC_SEC_SKILLS_LIST, &TSecondarySkillsDlg::OnListKey);
}

// The skills not in the list yet.
std::bitset<kNumSecSkills> TSecondarySkillsDlg::_getAvailableSkills() const
{
    std::bitset<kNumSecSkills> abAvailableSkill;
    abAvailableSkill.set();
    i32 count = _m_list.count();
    for (i32 index = 0; index < count; index++)
        abAvailableSkill.set(typeOf(_m_list.itemData(index)), false);
    return abAvailableSkill;
}

// List the box's skills.
void TSecondarySkillsDlg::onInit()
{
    control(IDC_SECONDARY_SKILL_STATIC).setText(SBlackBoxPropsContentsPageText::kSecondarySkillStaticStr);
    control(IDC_MASTERY_STATIC).setText(SBlackBoxPropsContentsPageText::kMasteryStaticStr);
    control(IDC_SEC_SKILLS_ADD_BUTTON).setText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    control(IDC_SEC_SKILLS_EDIT_BUTTON).setText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    control(IDC_SEC_SKILLS_REMOVE_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    control(IDC_SEC_SKILLS_REMOVE_ALL_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aSecondarySkill = _m_pBlackBox->getContents().getSecondarySkills();
    Dialog::onInit();
    _m_list.setTabStops({ kSecondColumnTabStop });
    for (const TSecondarySkillRecord& record : _m_aSecondarySkill) {
        i32 index = _m_list.add(getSecondarySkillText(record.getType(), record.getMastery()));
        _m_list.setItemData(index, rowData(record.getType(), record.getMastery()));
    }
    _m_list.select(-1);
    _m_addButton.enable(_m_list.count() < TBlackBox::TContents::s_kMaxSecSkills);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_list.count() > 0);
}

void TSecondarySkillsDlg::onOK()
{
    Dialog::onOK();
    _m_aSecondarySkill.clear();
    i32 count = _m_list.count();
    _m_aSecondarySkill.reserve(count);
    for (i32 index = 0; index < count; index++) {
        intptr_t data = _m_list.itemData(index);
        _m_aSecondarySkill.push_back(TSecondarySkillRecord(TSecondarySkill(typeOf(data)), TSkillMastery(amountOf(data))));
    }
    _m_bModified = _m_bModified || _m_aSecondarySkill != _m_pBlackBox->getContents().getSecondarySkills();
}

void TSecondarySkillsDlg::OnAddButton()
{
    TEditSecondarySkillDlg dlg(_getAvailableSkills());
    if (dlg.run() == IDOK) {
        string text = getSecondarySkillText(dlg.getRecord().getType(), dlg.getRecord().getMastery());
        i32 index = _m_list.selected();
        i32 newIndex = index == -1 ? _m_list.add(text) : _m_list.insert(index, text);
        _m_list.setItemData(newIndex, rowData(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        if (_m_list.count() >= TBlackBox::TContents::s_kMaxSecSkills)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TSecondarySkillsDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    intptr_t data = _m_list.itemData(index);
    TSecondarySkillRecord record(TSecondarySkill(typeOf(data)), TSkillMastery(amountOf(data)));
    TEditSecondarySkillDlg dlg(_getAvailableSkills(), record);
    if (dlg.run() == IDOK
        && (dlg.getRecord().getType() != record.getType() || dlg.getRecord().getMastery() != record.getMastery())) {
        _m_list.removeItem(index);
        _m_list.insert(index, getSecondarySkillText(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        _m_list.setItemData(index, rowData(dlg.getRecord().getType(), dlg.getRecord().getMastery()));
        _m_list.select(index);
    }
}

// Remove the selected entry and select the one that takes its place, or
// the new last one. An emptied list leaves only Add enabled, and focused.
void TSecondarySkillsDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _m_list.removeItem(index);
    i32 count = _m_list.count();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxSecSkills)
            _m_addButton.enable();
        _m_list.select(index < count ? index : count - 1);
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_addButton.focus();
    }
}

// Remove every entry through OnRemoveButton, from the selected one or the
// first.
void TSecondarySkillsDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TSecondarySkillsDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TSecondarySkillsDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

// Delete removes the selected entry.
bool TSecondarySkillsDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

TArtifactsDlg::TArtifactsDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : Dialog(TArtifactsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    onClick(IDC_ARTIFACTS_ADD_BUTTON, &TArtifactsDlg::OnAddButton);
    onClick(IDC_ARTIFACTS_EDIT_BUTTON, &TArtifactsDlg::OnEditButton);
    onClick(IDC_ARTIFACTS_REMOVE_BUTTON, &TArtifactsDlg::OnRemoveButton);
    onClick(IDC_ARTIFACTS_REMOVE_ALL_BUTTON, &TArtifactsDlg::OnRemoveAllButton);
    onSelect(IDC_ARTIFACT_LIST, &TArtifactsDlg::OnSelChangeList);
    onDoubleClick(IDC_ARTIFACT_LIST, &TArtifactsDlg::OnDblclkList);
    onKey(IDC_ARTIFACT_LIST, &TArtifactsDlg::OnListKey);
}

// List the box's artifacts in two columns, each row's item data its
// artifact.
void TArtifactsDlg::onInit()
{
    control(IDC_ARTIFACTS_STATIC).setText(SBlackBoxPropsContentsPageText::kArtifactsStaticStr);
    control(IDC_ARTIFACTS_ADD_BUTTON).setText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    control(IDC_ARTIFACTS_EDIT_BUTTON).setText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    control(IDC_ARTIFACTS_REMOVE_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    control(IDC_ARTIFACTS_REMOVE_ALL_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aArtifact = _m_pBlackBox->getContents().getArtifacts();
    Dialog::onInit();
    _m_list.setColumnWidth(_m_list.innerWidth() / 2);
    for (TArtifact artifact : _m_aArtifact)
        _m_list.setItemData(_m_list.add(akArtifactTraits[artifact].m_name), artifact);
    _m_list.select(-1);
    _m_addButton.enable(_m_list.count() < TBlackBox::TContents::s_kMaxArtifacts);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_list.count() > 0);
}

void TArtifactsDlg::onOK()
{
    Dialog::onOK();
    _m_aArtifact.clear();
    i32 count = _m_list.count();
    _m_aArtifact.reserve(count);
    for (i32 index = 0; index < count; index++) {
        TArtifact artifact = TArtifact(_m_list.itemData(index));
        _m_aArtifact.push_back(artifact);
    }
    _m_bModified = _m_bModified || _m_aArtifact != _m_pBlackBox->getContents().getArtifacts();
}

void TArtifactsDlg::OnAddButton()
{
    TSelectArtifactDlg dlg(_m_mapVersion, eArtifactNone);
    if (dlg.run() == IDOK) {
        TArtifact artifact = TArtifact(dlg.getArtifact());
        i32 index = _m_list.selected();
        i32 newIndex = index == -1 ? _m_list.add(akArtifactTraits[artifact].m_name)
                                   : _m_list.insert(index, akArtifactTraits[artifact].m_name);
        _m_list.setItemData(newIndex, artifact);
        if (_m_list.count() >= TBlackBox::TContents::s_kMaxArtifacts)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TArtifactsDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    TArtifact artifact = TArtifact(_m_list.itemData(index));
    TSelectArtifactDlg dlg(_m_mapVersion, artifact);
    if (dlg.run() == IDOK && dlg.getArtifact() != artifact) {
        artifact = TArtifact(dlg.getArtifact());
        _m_list.removeItem(index);
        _m_list.insert(index, akArtifactTraits[artifact].m_name);
        _m_list.setItemData(index, artifact);
        _m_list.select(index);
    }
}

void TArtifactsDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _m_list.removeItem(index);
    i32 count = _m_list.count();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxArtifacts)
            _m_addButton.enable();
        _m_list.select(index < count ? index : count - 1);
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_addButton.focus();
    }
}

void TArtifactsDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TArtifactsDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TArtifactsDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

bool TArtifactsDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

// The spell being changed, if any, stays available to itself.
TSelectSpellDlg::TSelectSpellDlg(const std::bitset<kNumSpells>& abAvailableSpell, SpellID spell)
    : Dialog(TSelectSpellDlg::IDD),
      _m_spell(spell),
      _m_abAvailableSpell(abAvailableSpell)
{
    if (_m_spell != eSpellNone)
        _m_abAvailableSpell.set(_m_spell, true);
    onSelect(IDC_SPELL_LIST, &TSelectSpellDlg::OnSelChangeList);
    onDoubleClick(IDC_SPELL_LIST, &TSelectSpellDlg::OnDblclkList);
}

// List the available spells, never one disabled by default or one of no
// school, and select the current spell. With none selected OK is disabled.
void TSelectSpellDlg::onInit()
{
    setText(kSelectSpellCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    Dialog::onInit();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school
            && _m_abAvailableSpell[spell])
            _m_list.setItemData(_m_list.add(akSpellTraits[spell].m_name), spell);
    }
    i32 index = _m_list.itemWith(_m_spell);
    if (index != -1) {
        _m_list.select(index);
        _m_list.setTop(index);
    } else {
        _m_okButton.enable(false);
    }
}

void TSelectSpellDlg::onOK()
{
    Dialog::onOK();
    _m_spell = SpellID(_m_list.itemData(_m_list.selected()));
}

void TSelectSpellDlg::OnSelChangeList()
{
    _m_okButton.enable();
}

void TSelectSpellDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        onOK();
}

TSpellsDlg::TSpellsDlg(const TBlackBox* pBlackBox)
    : Dialog(TSpellsDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_bModified(false)
{
    onClick(IDC_SPELLS_ADD_BUTTON, &TSpellsDlg::OnAddButton);
    onClick(IDC_SPELLS_EDIT_BUTTON, &TSpellsDlg::OnEditButton);
    onClick(IDC_SPELLS_REMOVE_BUTTON, &TSpellsDlg::OnRemoveButton);
    onClick(IDC_SPELLS_REMOVE_ALL_BUTTON, &TSpellsDlg::OnRemoveAllButton);
    onSelect(IDC_SPELL_LIST, &TSpellsDlg::OnSelChangeList);
    onDoubleClick(IDC_SPELL_LIST, &TSpellsDlg::OnDblclkList);
    onKey(IDC_SPELL_LIST, &TSpellsDlg::OnListKey);
}

// List the box's spells in two columns. A spell is available while it is
// not in the list; one disabled by default or of no school never is, and
// Add stays enabled while any spell is available.
void TSpellsDlg::onInit()
{
    control(IDC_CONTENTS_SPELLS_STATIC).setText(SBlackBoxPropsContentsPageText::kSpellsStaticStr);
    control(IDC_SPELLS_ADD_BUTTON).setText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    control(IDC_SPELLS_EDIT_BUTTON).setText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    control(IDC_SPELLS_REMOVE_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    control(IDC_SPELLS_REMOVE_ALL_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aSpell = _m_pBlackBox->getContents().getSpells();
    _m_abAvailableSpell.set();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if ((akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) || akSpellTraits[spell].m_school == const_invalid_school)
            _m_abAvailableSpell.set(spell, false);
    }
    Dialog::onInit();
    _m_list.setColumnWidth(_m_list.innerWidth() / 2);
    for (SpellID spell : _m_aSpell) {
        _m_abAvailableSpell[spell] = false;
        _m_list.setItemData(_m_list.add(akSpellTraits[spell].m_name), spell);
    }
    _m_list.select(-1);
    _m_addButton.enable(_m_abAvailableSpell.any());
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_list.count() > 0);
}

void TSpellsDlg::onOK()
{
    Dialog::onOK();
    _m_aSpell.clear();
    i32 count = _m_list.count();
    _m_aSpell.reserve(count);
    for (i32 index = 0; index < count; index++) {
        SpellID spell = SpellID(_m_list.itemData(index));
        _m_aSpell.push_back(spell);
    }
    _m_bModified = _m_bModified || _m_aSpell != _m_pBlackBox->getContents().getSpells();
}

void TSpellsDlg::OnAddButton()
{
    TSelectSpellDlg dlg(_m_abAvailableSpell, eSpellNone);
    if (dlg.run() == IDOK) {
        SpellID spell = dlg.getSpell();
        _m_abAvailableSpell.set(spell, false);
        i32 index = _m_list.selected();
        i32 newIndex = index == -1 ? _m_list.add(akSpellTraits[spell].m_name)
                                   : _m_list.insert(index, akSpellTraits[spell].m_name);
        _m_list.setItemData(newIndex, spell);
        if (!_m_abAvailableSpell.any())
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TSpellsDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    SpellID spell = SpellID(_m_list.itemData(index));
    TSelectSpellDlg dlg(_m_abAvailableSpell, spell);
    if (dlg.run() == IDOK && dlg.getSpell() != spell) {
        SpellID newSpell = dlg.getSpell();
        _m_list.removeItem(index);
        _m_abAvailableSpell.set(spell, true);
        _m_abAvailableSpell.set(newSpell, false);
        _m_list.insert(index, akSpellTraits[newSpell].m_name);
        _m_list.setItemData(index, newSpell);
        _m_list.select(index);
    }
}

void TSpellsDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    SpellID spell = SpellID(_m_list.itemData(index));
    _m_list.removeItem(index);
    _m_abAvailableSpell.set(spell, true);
    i32 count = _m_list.count();
    if (count > 0) {
        _m_list.select(index < count ? index : count - 1);
        if (_m_abAvailableSpell.any())
            _m_addButton.enable();
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_addButton.focus();
    }
}

void TSpellsDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TSpellsDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TSpellsDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

bool TSpellsDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

// A list row: the creature's name, a tab, then the quantity.
static string getCreatureStackText(TCreatureType creature, u32 quantity)
{
    return string(akCreatureTypeTraits[creature].m_name) + "\t" + to_string(quantity);
}

TCreaturesDlg::TCreaturesDlg(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : Dialog(TCreaturesDlg::IDD),
      _m_pBlackBox(pBlackBox),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    onClick(IDC_CREATURES_ADD_BUTTON, &TCreaturesDlg::OnAddButton);
    onClick(IDC_CREATURES_EDIT_BUTTON, &TCreaturesDlg::OnEditButton);
    onClick(IDC_CREATURES_REMOVE_BUTTON, &TCreaturesDlg::OnRemoveButton);
    onClick(IDC_CREATURES_REMOVE_ALL_BUTTON, &TCreaturesDlg::OnRemoveAllButton);
    onSelect(IDC_CREATURES_LIST, &TCreaturesDlg::OnSelChangeList);
    onDoubleClick(IDC_CREATURES_LIST, &TCreaturesDlg::OnDblclkList);
    onKey(IDC_CREATURES_LIST, &TCreaturesDlg::OnListKey);
}

// List the box's stacks.
void TCreaturesDlg::onInit()
{
    control(IDC_CREATURE_TYPE_STATIC).setText(SBlackBoxPropsContentsPageText::kCreatureTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SBlackBoxPropsContentsPageText::kQuantityStaticStr);
    control(IDC_CREATURES_ADD_BUTTON).setText(SBlackBoxPropsContentsPageText::kAddButtonStr);
    control(IDC_CREATURES_EDIT_BUTTON).setText(SBlackBoxPropsContentsPageText::kEditButtonStr);
    control(IDC_CREATURES_REMOVE_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveButtonStr);
    control(IDC_CREATURES_REMOVE_ALL_BUTTON).setText(SBlackBoxPropsContentsPageText::kRemoveAllButtonStr);
    _m_bModified = false;
    _m_aCreatureStack = _m_pBlackBox->getContents().getCreatureStacks();
    Dialog::onInit();
    _m_list.setTabStops({ kSecondColumnTabStop });
    for (const TCreatureStack& stack : _m_aCreatureStack) {
        i32 index = _m_list.add(getCreatureStackText(stack.getCreatureType(), stack.getQuantity()));
        _m_list.setItemData(index, rowData(stack.getCreatureType(), stack.getQuantity()));
    }
    _m_list.select(-1);
    _m_addButton.enable(_m_list.count() < TBlackBox::TContents::s_kMaxCreatureStacks);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(_m_list.count() > 0);
}

void TCreaturesDlg::onOK()
{
    Dialog::onOK();
    _m_aCreatureStack.clear();
    i32 count = _m_list.count();
    _m_aCreatureStack.reserve(count);
    for (i32 index = 0; index < count; index++) {
        intptr_t data = _m_list.itemData(index);
        _m_aCreatureStack.push_back(TCreatureStack(TCreatureType(typeOf(data)), amountOf(data)));
    }
    _m_bModified = _m_bModified || _m_aCreatureStack != _m_pBlackBox->getContents().getCreatureStacks();
}

// Any creature may be added, in any number of stacks up to the limit.
void TCreaturesDlg::OnAddButton()
{
    TEditCreatureStackDlg dlg(_m_mapVersion, ~std::bitset<kNumCreatureTypes>(0));
    if (dlg.run() == IDOK) {
        string text = getCreatureStackText(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity());
        i32 index = _m_list.selected();
        i32 newIndex = index == -1 ? _m_list.add(text) : _m_list.insert(index, text);
        _m_list.setItemData(newIndex, rowData(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        if (_m_list.count() >= TBlackBox::TContents::s_kMaxCreatureStacks)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

void TCreaturesDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    intptr_t data = _m_list.itemData(index);
    TCreatureStack stack(TCreatureType(typeOf(data)), amountOf(data));
    TEditCreatureStackDlg dlg(stack, _m_mapVersion, ~std::bitset<kNumCreatureTypes>(0));
    if (dlg.run() == IDOK
        && (dlg.getStack().getCreatureType() != stack.getCreatureType()
            || dlg.getStack().getQuantity() != stack.getQuantity())) {
        _m_list.removeItem(index);
        _m_list.insert(index, getCreatureStackText(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        _m_list.setItemData(index, rowData(dlg.getStack().getCreatureType(), dlg.getStack().getQuantity()));
        _m_list.select(index);
    }
}

void TCreaturesDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _m_list.removeItem(index);
    i32 count = _m_list.count();
    if (count > 0) {
        if (count < TBlackBox::TContents::s_kMaxCreatureStacks)
            _m_addButton.enable();
        _m_list.select(index < count ? index : count - 1);
    } else {
        _m_addButton.enable();
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
        _m_removeAllButton.enable(false);
        _m_addButton.focus();
    }
}

void TCreaturesDlg::OnRemoveAllButton()
{
    i32 count = _m_list.count();
    if (_m_list.selected() == -1)
        _m_list.select(0);
    for (; count > 0; count--)
        OnRemoveButton();
}

void TCreaturesDlg::OnSelChangeList()
{
    _m_editButton.enable();
    _m_removeButton.enable();
}

void TCreaturesDlg::OnDblclkList()
{
    if (_m_list.selected() != -1)
        OnEditButton();
}

bool TCreaturesDlg::OnListKey(dialogs::KeyPress press)
{
    if (press.key != dialogs::Key::Delete || _m_list.selected() == -1)
        return false;
    OnRemoveButton();
    return true;
}

// The category panels, in the combo's order.
TBlackBoxPropsContentsPage::TBlackBoxPropsContentsPage(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : Page(TBlackBoxPropsContentsPage::IDD),
      _m_category(0),
      _m_pDialogs(std::make_unique<_TDialogs>(pBlackBox, mapVersion)),
      _m_apCategoryDlg{ &_m_pDialogs->m_experienceBonusDlg,
                        &_m_pDialogs->m_manaBonusDlg,
                        &_m_pDialogs->m_moraleBonusDlg,
                        &_m_pDialogs->m_luckBonusDlg,
                        &_m_pDialogs->m_resourcesDlg,
                        &_m_pDialogs->m_primarySkillBonusesDlg,
                        &_m_pDialogs->m_secondarySkillsDlg,
                        &_m_pDialogs->m_artifactsDlg,
                        &_m_pDialogs->m_spellsDlg,
                        &_m_pDialogs->m_creaturesDlg }
{
    setText(kContentsPageCaptionStr);
    onSelect(IDC_CATEGORY_COMBO, &TBlackBoxPropsContentsPage::OnSelChangeCategoryCombo);
}

TBlackBoxPropsContentsPage::_TDialogs::_TDialogs(const TBlackBox* pBlackBox, EGameVersion mapVersion)
    : m_experienceBonusDlg(pBlackBox),
      m_manaBonusDlg(pBlackBox),
      m_moraleBonusDlg(pBlackBox),
      m_luckBonusDlg(pBlackBox),
      m_resourcesDlg(pBlackBox),
      m_primarySkillBonusesDlg(pBlackBox),
      m_secondarySkillsDlg(pBlackBox),
      m_artifactsDlg(pBlackBox, mapVersion),
      m_spellsDlg(pBlackBox),
      m_creaturesDlg(pBlackBox, mapVersion)
{
}

TBlackBoxPropsContentsPage::~TBlackBoxPropsContentsPage() = default;

i32 TBlackBoxPropsContentsPage::getExperienceBonus() const
{
    return _m_pDialogs->m_experienceBonusDlg.getExperienceBonus();
}

i32 TBlackBoxPropsContentsPage::getManaBonus() const
{
    return _m_pDialogs->m_manaBonusDlg.getManaBonus();
}

i32 TBlackBoxPropsContentsPage::getMoraleBonus() const
{
    return _m_pDialogs->m_moraleBonusDlg.getMoraleBonus();
}

i32 TBlackBoxPropsContentsPage::getLuckBonus() const
{
    return _m_pDialogs->m_luckBonusDlg.getLuckBonus();
}

const TResourceQuantities& TBlackBoxPropsContentsPage::getResourceQuantities() const
{
    return _m_pDialogs->m_resourcesDlg.getResourceQuantities();
}

const TPrimarySkillBonuses& TBlackBoxPropsContentsPage::getPrimarySkillBonuses() const
{
    return _m_pDialogs->m_primarySkillBonusesDlg.getPrimarySkillBonuses();
}

const std::vector<TSecondarySkillRecord>& TBlackBoxPropsContentsPage::getSecondarySkills() const
{
    return _m_pDialogs->m_secondarySkillsDlg.getSecondarySkills();
}

const std::vector<TArtifact>& TBlackBoxPropsContentsPage::getArtifacts() const
{
    return _m_pDialogs->m_artifactsDlg.getArtifacts();
}

const std::vector<SpellID>& TBlackBoxPropsContentsPage::getSpells() const
{
    return _m_pDialogs->m_spellsDlg.getSpells();
}

const std::vector<TCreatureStack>& TBlackBoxPropsContentsPage::getCreatureStacks() const
{
    return _m_pDialogs->m_creaturesDlg.getCreatureStacks();
}

bool TBlackBoxPropsContentsPage::wasModified() const
{
    return _m_pDialogs->m_experienceBonusDlg.wasModified() || _m_pDialogs->m_manaBonusDlg.wasModified()
           || _m_pDialogs->m_moraleBonusDlg.wasModified() || _m_pDialogs->m_luckBonusDlg.wasModified()
           || _m_pDialogs->m_resourcesDlg.wasModified() || _m_pDialogs->m_primarySkillBonusesDlg.wasModified()
           || _m_pDialogs->m_secondarySkillsDlg.wasModified() || _m_pDialogs->m_artifactsDlg.wasModified()
           || _m_pDialogs->m_spellsDlg.wasModified() || _m_pDialogs->m_creaturesDlg.wasModified();
}

inline string getCategoryName(u32 category);

// Fill the category combo, move every category's panel to the frame's
// top-left corner, after the frame and each other in the tab order, then
// remove the frame and show the first category.
//
//     +------------------------------------------+
//     | Category    [Experience           v]     |
//     | ---------------------------------------- |
//     | +--------------------------------------+ |
//     | | IDC_FRAME: the ten category panels   | |
//     | | lie here, one of them shown          | |
//     | +--------------------------------------+ |
//     +------------------------------------------+
void TBlackBoxPropsContentsPage::onInit()
{
    for (dialogs::Dialog* pCategoryDlg : _m_apCategoryDlg)
        pCategoryDlg->create(*this);
    control(IDC_CATEGORY_STATIC).setText(SBlackBoxPropsContentsPageText::kCategoryStaticStr);
    _m_category = 0;
    Page::onInit();
    u32 category;
    for (category = 0; category < s_kNumCategories; category++)
        _m_categoryCombo.setItemData(_m_categoryCombo.add(getCategoryName(category)), category);
    // Each goes right behind the frame, so the last one goes first.
    dialogs::Control& frame = control(IDC_FRAME);
    for (category = s_kNumCategories; category-- > 0;)
        _m_apCategoryDlg[category]->placeAt(frame);
    frame.remove();
    _m_categoryCombo.select(_m_categoryCombo.itemWith(_m_category));
    _m_apCategoryDlg[_m_category]->show();
}

// A category's name in the combo.
inline string getCategoryName(u32 category)
{
    const char* const akCategoryNames[TBlackBoxPropsContentsPage::s_kNumCategories] = {
        kExperienceStr,
        kManaStr,
        kMoraleStr,
        kLuckStr,
        kResourcesStr,
        kPrimarySkillsStr,
        kSecondarySkillsStr,
        kArtifactsStr,
        kSpellsStr,
        kCreaturesStr
    };
    return akCategoryNames[category];
}

// OK reaches every category's panel, shown or not.
void TBlackBoxPropsContentsPage::onOK()
{
    Page::onOK();
    for (dialogs::Dialog* pCategoryDlg : _m_apCategoryDlg)
        pCategoryDlg->onOK();
}

void TBlackBoxPropsContentsPage::OnSelChangeCategoryCombo()
{
    _m_apCategoryDlg[_m_category]->show(false);
    _m_category = _m_categoryCombo.itemData(_m_categoryCombo.selected());
    _m_apCategoryDlg[_m_category]->show();
}
