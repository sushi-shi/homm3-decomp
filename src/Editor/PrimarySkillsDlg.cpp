// The four primary skill edits. Leaving an edit clamps its value.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/PrimarySkillsDlg.h"

// The edit and spin of each primary skill.
static const i32 g_primarySkillControlIds[kNumPrimarySkills][2] = {
    { IDC_ATTACK_EDIT, IDC_ATTACK_SPIN },
    { IDC_DEFENSE_EDIT, IDC_DEFENSE_SPIN },
    { IDC_SPELL_POWER_EDIT, IDC_SPELL_POWER_SPIN },
    { IDC_KNOWLEDGE_EDIT, IDC_KNOWLEDGE_SPIN }
};

void TPrimarySkillsDlg::OnKillFocusAttackEdit()
{
    _onKillFocusSkillEdit(ePriSkillAttack);
}

void TPrimarySkillsDlg::OnKillFocusDefenseEdit()
{
    _onKillFocusSkillEdit(ePriSkillDefense);
}

void TPrimarySkillsDlg::OnKillFocusSpellPowerEdit()
{
    _onKillFocusSkillEdit(ePriSkillPower);
}

void TPrimarySkillsDlg::OnKillFocusKnowledgeEdit()
{
    _onKillFocusSkillEdit(ePriSkillKnowledge);
}

TPrimarySkillsDlg::TPrimarySkillsDlg(dialogs::Dialog& parent)
    : Dialog(TPrimarySkillsDlg::IDD)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++)
        _m_aSkillControls.push_back({ get<dialogs::Edit>(g_primarySkillControlIds[skill][0]),
                                      get<dialogs::Spin>(g_primarySkillControlIds[skill][1]) });
    onFocusLost(IDC_ATTACK_EDIT, &TPrimarySkillsDlg::OnKillFocusAttackEdit);
    onFocusLost(IDC_DEFENSE_EDIT, &TPrimarySkillsDlg::OnKillFocusDefenseEdit);
    onFocusLost(IDC_SPELL_POWER_EDIT, &TPrimarySkillsDlg::OnKillFocusSpellPowerEdit);
    onFocusLost(IDC_KNOWLEDGE_EDIT, &TPrimarySkillsDlg::OnKillFocusKnowledgeEdit);
    create(parent);
}

void TPrimarySkillsDlg::setPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++)
        _m_aSkillControls[skill].m_edit.setText(std::to_string(skills[skill]));
}

// The typed skills, each clamped to 0..s_kMaxSkill.
TArray<u32, kNumPrimarySkills> TPrimarySkillsDlg::getPrimarySkills() const
{
    TArray<u32, kNumPrimarySkills> skills(0);
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        std::string text = _m_aSkillControls[skill].m_edit.text();
        i32 value = 0;
        sscanf(text.c_str(), "%d", &value);
        value = ::clamp(0, value, i32(s_kMaxSkill));
        skills[skill] = value;
    }
    return skills;
}

void TPrimarySkillsDlg::_onKillFocusSkillEdit(u32 skill)
{
    dialogs::Edit& edit = _m_aSkillControls[skill].m_edit;
    std::string text = edit.text();
    i32 value = 0;
    sscanf(text.c_str(), "%d", &value);
    if (value < 0 || value > s_kMaxSkill) {
        value = ::clamp(0, value, i32(s_kMaxSkill));
        edit.setText(std::to_string(value));
    }
}

void TPrimarySkillsDlg::onInit()
{
    control(IDC_ATTACK_STATIC).setText(SPrimarySkillsDlgText::kAttackSkillStaticStr);
    control(IDC_DEFENSE_STATIC).setText(SPrimarySkillsDlgText::kDefenseSkillStaticStr);
    control(IDC_SPELL_POWER_STATIC).setText(SPrimarySkillsDlgText::kSpellPowerStaticStr);
    control(IDC_KNOWLEDGE_STATIC).setText(SPrimarySkillsDlgText::kKnowledgeStaticStr);
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.setLimit(TDigits<s_kMaxSkill>::getDigits());
        _m_aSkillControls[skill].m_spin.setRange(0, s_kMaxSkill);
    }
    setPrimarySkills(TArray<u32, kNumPrimarySkills>(0));
}

void TPrimarySkillsDlg::onEnable(bool bEnable)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.enable(bEnable);
        _m_aSkillControls[skill].m_spin.enable(bEnable);
    }
}
