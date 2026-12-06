// SignPropsDlg.cpp - the sign properties dialog. DoModal stores the
// edited message in the sign on OK; the edit control shows it with
// Windows line breaks.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/SignPropsDlg.h"

TSignPropsDlg::TSignPropsDlg(CWnd* pParent, TSign* pSign)
    : CDialog(TSignPropsDlg::IDD, pParent),
      _m_pSign(pSign),
      _m_bModified(false)
{
    assert(_m_pSign != NULL);
    _m_text = _T("");
}

void TSignPropsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_SIGN_MESSAGE_EDIT, _m_messageEdit);
    DDX_Text(pDX, IDC_SIGN_MESSAGE_EDIT, _m_text);
}

BEGIN_MESSAGE_MAP(TSignPropsDlg, CDialog)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int TSignPropsDlg::DoModal()
{
    int result = CDialog::DoModal();
    if (result == IDOK)
        _m_pSign->setText(string(_m_text));
    return result;
}

BOOL TSignPropsDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_MESSAGE_STATIC)->SetWindowText(SSignPropsDlgText::kMessageStaticStr);
    _m_bModified = false;
    _m_text = _m_pSign->getText().c_str();
    _m_text.Replace("\n", "\r\n");
    CDialog::OnInitDialog();
    _m_messageEdit.LimitText(TSign::s_kMaxTextLen);
    return TRUE;
}

void TSignPropsDlg::OnOK()
{
    CDialog::OnOK();
    _m_text.Replace("\r\n", "\n");
    _m_bModified = _m_bModified || string(_m_text) != _m_pSign->getText();
}

int TSignPropsDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    CString caption;
    caption.Format(kObjectPropertiesCaptionFmtStr, _m_pSign->getTypeName().c_str());
    SetWindowText(caption);
    return 0;
}
