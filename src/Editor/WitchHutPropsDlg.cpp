// WitchHutPropsDlg.cpp - the witch hut's skills dialog. OnOK stores
// changed skills in the hut; unchecking the last skill checks the next
// one. The implicit destructor is MapView's copy.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "Editor/FormattedString.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/WitchHutPropsDlg.h"

TWitchHutPropsDlg::TWitchHutPropsDlg(CWnd* pParent, TWitchHut* pWitchHut, EGameVersion version)
    : CDialog(TWitchHutPropsDlg::IDD, pParent),
      _m_pWitchHut(pWitchHut),
      _m_version(version),
      _m_bModified(false)
{
}

void TWitchHutPropsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_POTENTIAL_SKILLS_LIST, _m_skillsList);
}

BEGIN_MESSAGE_MAP(TWitchHutPropsDlg, CDialog)
    ON_WM_CREATE()
    ON_CLBN_CHKCHANGE(IDC_POTENTIAL_SKILLS_LIST, OnCheckChangeSkillsList)
END_MESSAGE_MAP()

int TWitchHutPropsDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(TFormattedString(kObjectPropertiesCaptionFmtStr, _m_pWitchHut->getTypeName().c_str()));
    return 0;
}

BOOL TWitchHutPropsDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_POTENTIAL_SKILLS_STATIC)->SetWindowText(SWitchHutPropsDlgText::kPotentialSkillsStaticStr);
    _m_bModified = false;
    _m_abPotentialSkill = _m_pWitchHut->getPotentialSkills();
    CDialog::OnInitDialog();
    for (unsigned int skill = 0; skill < kNumSecSkills; skill++) {
        int index = _m_skillsList.AddString(THero::s_akSecondarySkillTraits[skill].m_name);
        _m_skillsList.SetItemData(index, skill);
        _m_skillsList.SetCheck(index, _m_abPotentialSkill[skill]);
        if (_m_version < GAME_VERSION_AB)
            _m_skillsList.Enable(index, FALSE);
    }
    return TRUE;
}

void TWitchHutPropsDlg::OnOK()
{
    CDialog::OnOK();
    if (_m_abPotentialSkill != _m_pWitchHut->getPotentialSkills()) {
        _m_pWitchHut->setPotentialSkills(_m_abPotentialSkill);
        _m_bModified = true;
    }
}

void TWitchHutPropsDlg::OnCheckChangeSkillsList()
{
    int index = _m_skillsList.GetCaretIndex();
    unsigned int skill = _m_skillsList.GetItemData(index);
    _m_abPotentialSkill[skill] = _m_skillsList.GetCheck(index) != 0;
    if (_m_abPotentialSkill.none()) {
        int nextIndex = index + 1;
        if (nextIndex >= _m_skillsList.GetCount())
            nextIndex = 0;
        _m_abPotentialSkill.set(_m_skillsList.GetItemData(nextIndex), true);
        _m_skillsList.SetCheck(nextIndex, BST_CHECKED);
    }
}
