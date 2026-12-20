// The hero class picker. Before Armageddon's Blade the Conflux classes are
// not offered; OK needs a selection. The chosen class starts as the random
// class.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/SelectHeroClassDlg.h"

TSelectHeroClassDlg::TSelectHeroClassDlg(CWnd* pParent, const THeroClassMask& mask, EGameVersion mapVersion)
    : CDialog(TSelectHeroClassDlg::IDD, pParent),
      _m_mask(mask),
      _m_mapVersion(mapVersion),
      _m_heroClass(THeroClass(kNumHeroClasses))
{
}

void TSelectHeroClassDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDOK, _m_okButton);
    DDX_Control(pDX, IDC_HERO_CLASS_LIST, _m_heroClassListBox);
}

BEGIN_MESSAGE_MAP(TSelectHeroClassDlg, CDialog)
    ON_LBN_SELCHANGE(IDC_HERO_CLASS_LIST, OnSelChangeHeroClassList)
    ON_LBN_SELCANCEL(IDC_HERO_CLASS_LIST, OnSelCancelHeroClassList)
    ON_LBN_DBLCLK(IDC_HERO_CLASS_LIST, OnDblClkHeroClassList)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int TSelectHeroClassDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kSelectHeroClassCaptionStr);
    return 0;
}

BOOL TSelectHeroClassDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    CDialog::OnInitDialog();
    unsigned int numHeroClasses = _m_mapVersion >= GAME_VERSION_AB ? kNumHeroClasses : eClassPlaneswalker;
    for (unsigned int heroClass = 0; heroClass < numHeroClasses; heroClass++) {
        if (_m_mask[heroClass]) {
            int index = _m_heroClassListBox.AddString(THero::s_akClassTraits[heroClass].m_name);
            _m_heroClassListBox.SetItemData(index, heroClass);
        }
    }
    if (_m_mask[kNumHeroClasses]) {
        int index = _m_heroClassListBox.AddString(THero::s_akClassTraits[kNumHeroClasses].m_name);
        _m_heroClassListBox.SetItemData(index, kNumHeroClasses);
    }
    _m_heroClassListBox.SetCurSel(-1);
    _m_okButton.EnableWindow(FALSE);
    return TRUE;
}

void TSelectHeroClassDlg::OnOK()
{
    assert(getCurrentSelection(_m_heroClassListBox) != -1);
    CDialog::OnOK();
    _m_heroClass = THeroClass(_m_heroClassListBox.GetItemData(_m_heroClassListBox.GetCurSel()));
}

void TSelectHeroClassDlg::OnSelChangeHeroClassList()
{
    _m_okButton.EnableWindow(_m_heroClassListBox.GetCurSel() != LB_ERR);
}

void TSelectHeroClassDlg::OnSelCancelHeroClassList()
{
    _m_okButton.EnableWindow(FALSE);
}

void TSelectHeroClassDlg::OnDblClkHeroClassList()
{
    if (_m_heroClassListBox.GetCurSel() != LB_ERR)
        OnOK();
}
