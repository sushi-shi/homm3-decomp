// SecondarySkillsDlg.cpp - the eight secondary skill slots. Choosing a
// skill in a slot takes it out of the other slots' combos and gives the
// slot basic mastery; clearing it puts the old skill back in order and
// clears the mastery.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <algorithm>

#include "exceptions.h"
#include "va.h"
#include "Editor/FormattedString.h"
#include "Editor/MapEditorText.h"
#include "Editor/SecondarySkillsDlg.h"

static const int g_skillSlotControlIds[TSecondarySkillsDlg::s_kNumSlots][2] = {
    { IDC_SKILL_COMBO1, IDC_MASTERY_COMBO1 },
    { IDC_SKILL_COMBO2, IDC_MASTERY_COMBO2 },
    { IDC_SKILL_COMBO3, IDC_MASTERY_COMBO3 },
    { IDC_SKILL_COMBO4, IDC_MASTERY_COMBO4 },
    { IDC_SKILL_COMBO5, IDC_MASTERY_COMBO5 },
    { IDC_SKILL_COMBO6, IDC_MASTERY_COMBO6 },
    { IDC_SKILL_COMBO7, IDC_MASTERY_COMBO7 },
    { IDC_SKILL_COMBO8, IDC_MASTERY_COMBO8 }
};

void TSecondarySkillsDlg::OnSelChangeSkillCombo1()
{
    _onSelChangeSkillCombo(0);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo2()
{
    _onSelChangeSkillCombo(1);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo3()
{
    _onSelChangeSkillCombo(2);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo4()
{
    _onSelChangeSkillCombo(3);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo5()
{
    _onSelChangeSkillCombo(4);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo6()
{
    _onSelChangeSkillCombo(5);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo7()
{
    _onSelChangeSkillCombo(6);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo8()
{
    _onSelChangeSkillCombo(7);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo1()
{
    _onSelChangeMasteryCombo(0);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo2()
{
    _onSelChangeMasteryCombo(1);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo3()
{
    _onSelChangeMasteryCombo(2);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo4()
{
    _onSelChangeMasteryCombo(3);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo5()
{
    _onSelChangeMasteryCombo(4);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo6()
{
    _onSelChangeMasteryCombo(5);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo7()
{
    _onSelChangeMasteryCombo(6);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo8()
{
    _onSelChangeMasteryCombo(7);
}

TSecondarySkillsDlg::TSecondarySkillsDlg(CWnd* pParent)
    : CDialog(TSecondarySkillsDlg::IDD, pParent)
{
    if (!Create(TSecondarySkillsDlg::IDD, pParent))
        throw TRuntimeError();
}

void TSecondarySkillsDlg::setSecondarySkills(const THeroPrototype::TSecondarySkills& skills)
{
    unsigned int slot;
    for (slot = 0; slot < s_kNumSlots; slot++) {
        if (_m_aSlots[slot].m_skill != eSecSkillNone) {
            _m_aSlotControls[slot].m_skillCombo.SetCurSel(_findSkillIndex(slot, eSecSkillNone));
            _onSelChangeSkillCombo(slot);
        }
    }
    slot = 0;
    for (THeroPrototype::TSecondarySkills::const_iterator it = skills.begin(); it != skills.end(); ++it)
        _setSlot(slot++, _TSlot(it->first, it->second));
}

THeroPrototype::TSecondarySkills TSecondarySkillsDlg::getSecondarySkills() const
{
    THeroPrototype::TSecondarySkills skills;
    for (unsigned int slot = 0; slot < s_kNumSlots; slot++) {
        if (_m_aSlots[slot].m_skill != eSecSkillNone)
            skills.insert(THeroPrototype::TSecondarySkills::value_type(TSecondarySkill(_m_aSlots[slot].m_skill),
                                                                        _m_aSlots[slot].m_mastery));
    }
    return skills;
}

void TSecondarySkillsDlg::_onSelChangeSkillCombo(unsigned int slot)
{
    int index;
    int oldSkill = _m_aSlots[slot].m_skill;
    CComboBox& skillCombo = _m_aSlotControls[slot].m_skillCombo;
    CComboBox& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
    int newSkill = skillCombo.GetItemData(skillCombo.GetCurSel());
    if (newSkill == oldSkill)
        return;
    _m_aSlots[slot].m_skill = newSkill;
    if (oldSkill == eSecSkillNone) {
        if (IsWindowEnabled())
            masteryCombo.EnableWindow(TRUE);
        index = 0;
        while (masteryCombo.GetItemData(index) != eMasteryBasic)
            index++;
        masteryCombo.SetCurSel(index);
        _m_aSlots[slot].m_mastery = eMasteryBasic;
    } else {
        for (unsigned int otherSlot = 0; otherSlot < s_kNumSlots; otherSlot++) {
            if (otherSlot != slot) {
                CComboBox& otherSkillCombo = _m_aSlotControls[otherSlot].m_skillCombo;
                int count = otherSkillCombo.GetCount();
                for (index = 0; index < count && int(otherSkillCombo.GetItemData(index)) <= oldSkill; index++)
                    ;
                otherSkillCombo.InsertString(index, THero::s_akSecondarySkillTraits[oldSkill].m_name);
                otherSkillCombo.SetItemData(index, oldSkill);
            }
        }
    }
    if (newSkill == eSecSkillNone) {
        _m_aSlots[slot].m_mastery = eMasteryNone;
        masteryCombo.SetCurSel(-1);
        masteryCombo.EnableWindow(FALSE);
    } else {
        for (unsigned int otherSlot = 0; otherSlot < s_kNumSlots; otherSlot++) {
            if (otherSlot != slot)
                _m_aSlotControls[otherSlot].m_skillCombo.DeleteString(_findSkillIndex(otherSlot, newSkill));
        }
    }
}

void TSecondarySkillsDlg::_onSelChangeMasteryCombo(unsigned int slot)
{
    CComboBox& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
    _m_aSlots[slot].m_mastery = TSkillMastery(masteryCombo.GetItemData(masteryCombo.GetCurSel()));
}

void TSecondarySkillsDlg::_setSlot(unsigned int slot, const _TSlot& newSlot)
{
    if (newSlot.m_skill != _m_aSlots[slot].m_skill) {
        _m_aSlotControls[slot].m_skillCombo.SetCurSel(_findSkillIndex(slot, newSlot.m_skill));
        _onSelChangeSkillCombo(slot);
    }
    if (newSlot.m_mastery != _m_aSlots[slot].m_mastery) {
        CComboBox& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
        int index = 0;
        while (masteryCombo.GetItemData(index) != DWORD(newSlot.m_mastery))
            index++;
        masteryCombo.SetCurSel(index);
        _onSelChangeMasteryCombo(slot);
    }
}

int TSecondarySkillsDlg::_findSkillIndex(unsigned int slot, int skill)
{
    CComboBox& skillCombo = _m_aSlotControls[slot].m_skillCombo;
    int index = 0;
    while (int(skillCombo.GetItemData(index)) != skill)
        index++;
    return index;
}

void TSecondarySkillsDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int slot = 0; slot < s_kNumSlots; slot++) {
        DDX_Control(pDX, g_skillSlotControlIds[slot][0], _m_aSlotControls[slot].m_skillCombo);
        DDX_Control(pDX, g_skillSlotControlIds[slot][1], _m_aSlotControls[slot].m_masteryCombo);
    }
}

BEGIN_MESSAGE_MAP(TSecondarySkillsDlg, CDialog)
    ON_WM_ENABLE()
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO1, OnSelChangeSkillCombo1)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO2, OnSelChangeSkillCombo2)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO3, OnSelChangeSkillCombo3)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO4, OnSelChangeSkillCombo4)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO5, OnSelChangeSkillCombo5)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO6, OnSelChangeSkillCombo6)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO7, OnSelChangeSkillCombo7)
    ON_CBN_SELCHANGE(IDC_SKILL_COMBO8, OnSelChangeSkillCombo8)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO1, OnSelChangeMasteryCombo1)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO2, OnSelChangeMasteryCombo2)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO3, OnSelChangeMasteryCombo3)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO4, OnSelChangeMasteryCombo4)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO5, OnSelChangeMasteryCombo5)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO6, OnSelChangeMasteryCombo6)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO7, OnSelChangeMasteryCombo7)
    ON_CBN_SELCHANGE(IDC_MASTERY_COMBO8, OnSelChangeMasteryCombo8)
END_MESSAGE_MAP()

BOOL TSecondarySkillsDlg::OnInitDialog()
{
    GetDlgItem(IDC_TYPE_STATIC)->SetWindowText(SHeroPropsSecSkillsPageText::kTypeStaticStr);
    GetDlgItem(IDC_MASTERY_STATIC)->SetWindowText(SHeroPropsSecSkillsPageText::kMasteryStaticStr);
    GetDlgItem(IDC_SLOT1_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 1));
    GetDlgItem(IDC_SLOT2_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 2));
    GetDlgItem(IDC_SLOT3_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 3));
    GetDlgItem(IDC_SLOT4_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 4));
    GetDlgItem(IDC_SLOT5_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 5));
    GetDlgItem(IDC_SLOT6_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 6));
    GetDlgItem(IDC_SLOT7_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 7));
    GetDlgItem(IDC_SLOT8_SKILL_STATIC)->SetWindowText(TFormattedString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 8));
    std::fill(_m_aSlots.begin(), _m_aSlots.end(), _TSlot());
    CDialog::OnInitDialog();
    for (unsigned int slot = 0; slot < s_kNumSlots; slot++) {
        _TSlotControls& controls = _m_aSlotControls[slot];
        int index = controls.m_skillCombo.AddString(kSelNoneStr);
        controls.m_skillCombo.SetItemData(index, eSecSkillNone);
        for (int skill = 0; skill < kNumSecSkills; skill++) {
            index = controls.m_skillCombo.AddString(THero::s_akSecondarySkillTraits[skill].m_name);
            controls.m_skillCombo.SetItemData(index, skill);
        }
        CComboBox& masteryCombo = controls.m_masteryCombo;
        for (int mastery = eMasteryBasic; mastery < eMasteryBasic + kNumMasteries; mastery++) {
            index = masteryCombo.AddString(THero::s_akSkillMasteryTraits[mastery - eMasteryBasic].m_name);
            masteryCombo.SetItemData(index, mastery);
        }
        controls.m_skillCombo.SetCurSel(_findSkillIndex(slot, eSecSkillNone));
        masteryCombo.SetCurSel(-1);
        masteryCombo.EnableWindow(FALSE);
    }
    return TRUE;
}

void TSecondarySkillsDlg::OnEnable(BOOL bEnable)
{
    CDialog::OnEnable(bEnable);
    unsigned int slot;
    if (bEnable) {
        for (slot = 0; slot < s_kNumSlots; slot++) {
            _m_aSlotControls[slot].m_skillCombo.EnableWindow(TRUE);
            if (_m_aSlots[slot].m_skill != eSecSkillNone)
                _m_aSlotControls[slot].m_masteryCombo.EnableWindow(TRUE);
        }
    } else {
        for (slot = 0; slot < s_kNumSlots; slot++) {
            _m_aSlotControls[slot].m_skillCombo.EnableWindow(FALSE);
            _m_aSlotControls[slot].m_masteryCombo.EnableWindow(FALSE);
        }
    }
}
