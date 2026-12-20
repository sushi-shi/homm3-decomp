// The rumor editor. The edit control shows the text with Windows line
// breaks; OnOK stores it back with the map's bare newlines.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/EditRumorDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

TEditRumorDlg::TEditRumorDlg(CWnd* pParent, const TRumor& rumor)
    : CDialog(TEditRumorDlg::IDD, pParent),
      _m_rumor(rumor)
{
    _m_rumorName = _T("");
    _m_rumorText = _T("");
}

void TEditRumorDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_RUMOR_TEXT_EDIT, _m_rumorTextEdit);
    DDX_Control(pDX, IDOK, _m_okButton);
    DDX_Text(pDX, IDC_RUMOR_NAME_EDIT, _m_rumorName);
    DDX_Text(pDX, IDC_RUMOR_TEXT_EDIT, _m_rumorText);
}

void TEditRumorDlg::OnOK()
{
    assert(!_isspace(_m_rumorName));
    assert(!_isspace(_m_rumorText));
    CDialog::OnOK();
    _m_rumorText.Replace("\r\n", "\n");
    _m_rumor.setNameAndText(string(_m_rumorName), string(_m_rumorText));
}

// Enable OK only while neither the name nor the text is blank.
void TEditRumorDlg::_checkStrings()
{
    UpdateData(TRUE);
    _m_okButton.EnableWindow(!_isspace(_m_rumorName) && !_isspace(_m_rumorText));
}

BEGIN_MESSAGE_MAP(TEditRumorDlg, CDialog)
    ON_EN_CHANGE(IDC_RUMOR_NAME_EDIT, OnChangeRumorNameEdit)
    ON_EN_CHANGE(IDC_RUMOR_TEXT_EDIT, OnChangeRumorTextEdit)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int TEditRumorDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kEditRumorCaptionStr);
    return 0;
}

BOOL TEditRumorDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_RUMOR_NAME_STATIC)->SetWindowText(SEditRumorDlgText::kNameStaticStr);
    GetDlgItem(IDC_RUMOR_TEXT_STATIC)->SetWindowText(SEditRumorDlgText::kTextStaticStr);
    _m_rumorName = _m_rumor.getName().c_str();
    _m_rumorText = _m_rumor.getText().c_str();
    _m_rumorText.Replace("\n", "\r\n");
    CDialog::OnInitDialog();
    _m_rumorTextEdit.LimitText(TRumor::s_kMaxTextLen);
    if (_isspace(_m_rumorName) || _isspace(_m_rumorText))
        _m_okButton.EnableWindow(FALSE);
    return TRUE;
}

// Either edit's change checks both strings.
void TEditRumorDlg::OnChangeRumorNameEdit()
{
    _checkStrings();
}

void TEditRumorDlg::OnChangeRumorTextEdit()
{
    _checkStrings();
}
