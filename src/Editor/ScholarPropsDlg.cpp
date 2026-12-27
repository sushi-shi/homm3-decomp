// The scholar's reward dialog. Only the chosen kind's combo is enabled;
// run() stores the reward type and all three choices on OK.
#include "Editor/common.h"

#include "Editor/FormattedStdString.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ScholarPropsDlg.h"

TScholarPropsDlg::TScholarPropsDlg(TScholar* pScholar)
    : Dialog(TScholarPropsDlg::IDD),
      _m_pScholar(pScholar),
      _m_bModified(false),
      _m_primarySkill(pScholar->getPrimarySkill()),
      _m_secondarySkill(pScholar->getSecondarySkill()),
      _m_spell(pScholar->getSpell())
{
    _m_rewardChoice = -1;
    bindRadio(IDC_RANDOM_REWARD_RADIO, _m_rewardChoice);
    onClick(IDC_RANDOM_REWARD_RADIO, &TScholarPropsDlg::OnRewardRadio);
    onClick(IDC_PRI_SKILL_REWARD_RADIO, &TScholarPropsDlg::OnRewardRadio);
    onClick(IDC_SEC_SKILL_REWARD_RADIO, &TScholarPropsDlg::OnRewardRadio);
    onClick(IDC_SPELL_REWARD_RADIO, &TScholarPropsDlg::OnRewardRadio);
}

i32 TScholarPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK) {
        _m_pScholar->setRewardType(TScholar::TRewardType(_m_rewardChoice - 1));
        _m_pScholar->setPrimarySkill(_m_primarySkill);
        _m_pScholar->setSecondarySkill(_m_secondarySkill);
        _m_pScholar->setSpell(_m_spell);
    }
    return result;
}

// Fill the three combos, each item's data its skill or spell (the spells:
// school spells not disabled by default), select the scholar's choices and
// enable the chosen kind's combo.
void TScholarPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pScholar->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_REWARD_GROUP).setText(SScholarPropsDlgText::kRewardStaticStr);
    control(IDC_RANDOM_REWARD_RADIO).setText(SScholarPropsDlgText::kRandomRewardRadioStr);
    control(IDC_PRI_SKILL_REWARD_RADIO).setText(SScholarPropsDlgText::kPriSkillRewardRadioStr);
    control(IDC_SEC_SKILL_REWARD_RADIO).setText(SScholarPropsDlgText::kSecSkillRewardRadioStr);
    control(IDC_SPELL_REWARD_RADIO).setText(SScholarPropsDlgText::kSpellRewardRadioStr);
    _m_bModified = false;
    _m_rewardChoice = _m_pScholar->getRewardType() + 1;
    _m_primarySkill = _m_pScholar->getPrimarySkill();
    _m_secondarySkill = _m_pScholar->getSecondarySkill();
    _m_spell = _m_pScholar->getSpell();
    Dialog::onInit();
    i32 index;
    for (u32 primarySkill = 0; primarySkill < kNumPrimarySkills; primarySkill++)
        _m_primarySkillCombo.setItemData(
            _m_primarySkillCombo.add(THero::s_akPrimarySkillTraits[primarySkill].m_name), primarySkill);
    index = 0;
    while (_m_primarySkillCombo.itemData(index) != _m_primarySkill)
        index++;
    _m_primarySkillCombo.select(index);
    _m_primarySkillCombo.enable(false);
    for (u32 secondarySkill = 0; secondarySkill < kNumSecSkills; secondarySkill++)
        _m_secondarySkillCombo.setItemData(
            _m_secondarySkillCombo.add(THero::s_akSecondarySkillTraits[secondarySkill].m_name), secondarySkill);
    index = 0;
    while (_m_secondarySkillCombo.itemData(index) != _m_secondarySkill)
        index++;
    _m_secondarySkillCombo.select(index);
    _m_secondarySkillCombo.enable(false);
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellCombo.setItemData(_m_spellCombo.add(akSpellTraits[spell].m_name), spell);
    }
    index = 0;
    while (_m_spellCombo.itemData(index) != _m_spell)
        index++;
    _m_spellCombo.select(index);
    _m_spellCombo.enable(false);
    switch (_m_rewardChoice - 1) {
    case TScholar::eRewardPrimarySkill:
        _m_primarySkillCombo.enable();
        break;
    case TScholar::eRewardSecondarySkill:
        _m_secondarySkillCombo.enable();
        break;
    case TScholar::eRewardSpell:
        _m_spellCombo.enable();
        break;
    }
}

void TScholarPropsDlg::onOK()
{
    Dialog::onOK();
    _m_primarySkill = TPrimarySkill(_m_primarySkillCombo.itemData(_m_primarySkillCombo.selected()));
    _m_secondarySkill = TSecondarySkill(_m_secondarySkillCombo.itemData(_m_secondarySkillCombo.selected()));
    _m_spell = SpellID(_m_spellCombo.itemData(_m_spellCombo.selected()));
    _m_bModified = _m_bModified || _m_rewardChoice - 1 != _m_pScholar->getRewardType()
                   || _m_primarySkill != _m_pScholar->getPrimarySkill()
                   || _m_secondarySkill != _m_pScholar->getSecondarySkill()
                   || _m_spell != _m_pScholar->getSpell();
}

// Disable the old kind's combo and enable the new one's.
void TScholarPropsDlg::OnRewardRadio()
{
    switch (_m_rewardChoice - 1) {
    case TScholar::eRewardPrimarySkill:
        _m_primarySkillCombo.enable(false);
        break;
    case TScholar::eRewardSecondarySkill:
        _m_secondarySkillCombo.enable(false);
        break;
    case TScholar::eRewardSpell:
        _m_spellCombo.enable(false);
        break;
    }
    takeValues();
    switch (_m_rewardChoice - 1) {
    case TScholar::eRewardPrimarySkill:
        _m_primarySkillCombo.enable();
        break;
    case TScholar::eRewardSecondarySkill:
        _m_secondarySkillCombo.enable();
        break;
    case TScholar::eRewardSpell:
        _m_spellCombo.enable();
        break;
    }
}
