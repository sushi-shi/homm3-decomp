// The four primary skill edits. Leaving an edit clamps its value.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include "exceptions.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedString.h"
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

TPrimarySkillsDlg::TPrimarySkillsDlg(CWnd* pParent)
    : CDialog(TPrimarySkillsDlg::IDD, pParent),
      _m_skills(0)
{
    if (!Create(TPrimarySkillsDlg::IDD, pParent))
        throw TRuntimeError();
}

void TPrimarySkillsDlg::setPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++)
        _m_aSkillControls[skill].m_edit.SetWindowText(TFormattedString("%d", skills[skill]));
}

// The typed skills, each clamped to 0..s_kMaxSkill.
TArray<u32, kNumPrimarySkills> TPrimarySkillsDlg::getPrimarySkills() const
{
    TArray<u32, kNumPrimarySkills> skills(0);
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        CString text;
        _m_aSkillControls[skill].m_edit.GetWindowText(text);
        i32 value = 0;
        sscanf(text, "%d", &value);
        value = ::clamp(0, value, i32(s_kMaxSkill));
        skills[skill] = value;
    }
    return skills;
}

void TPrimarySkillsDlg::_onKillFocusSkillEdit(u32 skill)
{
    CString text;
    CEdit& edit = _m_aSkillControls[skill].m_edit;
    edit.GetWindowText(text);
    i32 value = 0;
    sscanf(text, "%d", &value);
    if (value < 0 || value > s_kMaxSkill) {
        value = ::clamp(0, value, i32(s_kMaxSkill));
        text.Format("%d", value);
        edit.SetWindowText(text);
    }
}

void TPrimarySkillsDlg::DoDataExchange(CDataExchange* pDX)
{
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        DDX_Control(pDX, g_primarySkillControlIds[skill][0], _m_aSkillControls[skill].m_edit);
        DDX_Control(pDX, g_primarySkillControlIds[skill][1], _m_aSkillControls[skill].m_spin);
    }
}

BEGIN_MESSAGE_MAP(TPrimarySkillsDlg, CDialog)
    ON_WM_ENABLE()
    ON_EN_KILLFOCUS(IDC_ATTACK_EDIT, OnKillFocusAttackEdit)
    ON_EN_KILLFOCUS(IDC_DEFENSE_EDIT, OnKillFocusDefenseEdit)
    ON_EN_KILLFOCUS(IDC_SPELL_POWER_EDIT, OnKillFocusSpellPowerEdit)
    ON_EN_KILLFOCUS(IDC_KNOWLEDGE_EDIT, OnKillFocusKnowledgeEdit)
END_MESSAGE_MAP()

BOOL TPrimarySkillsDlg::OnInitDialog()
{
    GetDlgItem(IDC_ATTACK_STATIC)->SetWindowText(SPrimarySkillsDlgText::kAttackSkillStaticStr);
    GetDlgItem(IDC_DEFENSE_STATIC)->SetWindowText(SPrimarySkillsDlgText::kDefenseSkillStaticStr);
    GetDlgItem(IDC_SPELL_POWER_STATIC)->SetWindowText(SPrimarySkillsDlgText::kSpellPowerStaticStr);
    GetDlgItem(IDC_KNOWLEDGE_STATIC)->SetWindowText(SPrimarySkillsDlgText::kKnowledgeStaticStr);
    CDialog::OnInitDialog();
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.LimitText(TDigits<s_kMaxSkill>::getDigits());
        _m_aSkillControls[skill].m_spin.SetRange(0, s_kMaxSkill);
    }
    setPrimarySkills(TArray<u32, kNumPrimarySkills>(0));
    return TRUE;
}

void TPrimarySkillsDlg::OnEnable(BOOL bEnable)
{
    CDialog::OnEnable(bEnable);
    for (u32 skill = 0; skill < kNumPrimarySkills; skill++) {
        _m_aSkillControls[skill].m_edit.EnableWindow(bEnable);
        _m_aSkillControls[skill].m_spin.EnableWindow(bEnable);
    }
}
