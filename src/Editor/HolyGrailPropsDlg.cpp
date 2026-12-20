// The grail's placement radius dialog. DoModal stores the radius on OK;
// leaving the edit clamps a too large radius.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include "va.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/HolyGrailPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

THolyGrailPropsDlg::THolyGrailPropsDlg(CWnd* pParent, THolyGrail* pHolyGrail)
    : CDialog(THolyGrailPropsDlg::IDD, pParent),
      _m_pHolyGrail(pHolyGrail),
      _m_bModified(false)
{
}

void THolyGrailPropsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_RADIUS_SPIN, _m_radiusSpin);
    DDX_Control(pDX, IDC_RADIUS_EDIT, _m_radiusEdit);
}

BEGIN_MESSAGE_MAP(THolyGrailPropsDlg, CDialog)
    ON_EN_KILLFOCUS(IDC_RADIUS_EDIT, OnKillFocusRadiusEdit)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int THolyGrailPropsDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    CString caption;
    caption.Format(kObjectPropertiesCaptionFmtStr, _m_pHolyGrail->getTypeName().c_str());
    SetWindowText(caption);
    return 0;
}

int THolyGrailPropsDlg::DoModal()
{
    int result = CDialog::DoModal();
    if (result == IDOK)
        _m_pHolyGrail->setRadius(_m_radius);
    return result;
}

BOOL THolyGrailPropsDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_RADIUS_STATIC)->SetWindowText(kPlacementRadiusStaticStr);
    _m_bModified = false;
    _m_radius = _m_pHolyGrail->getRadius();
    CDialog::OnInitDialog();
    _m_radiusEdit.LimitText(TDigits<THolyGrail::s_kMaxRadius>::getDigits());
    CString text;
    text.Format("%d", _m_radius);
    _m_radiusEdit.SetWindowText(text);
    _m_radiusSpin.SetRange(0, THolyGrail::s_kMaxRadius);
    return TRUE;
}

// Read the radius, pulled into range. The value is taken as unsigned, so
// a negative one becomes the largest radius.
void THolyGrailPropsDlg::OnOK()
{
    CDialog::OnOK();
    int value = 0;
    CString text;
    _m_radiusEdit.GetWindowText(text);
    sscanf(text, "%d", &value);
    _m_radius = clamp(0U, unsigned(value), unsigned(THolyGrail::s_kMaxRadius));
    _m_bModified = _m_bModified || _m_radius != _m_pHolyGrail->getRadius();
}

void THolyGrailPropsDlg::OnKillFocusRadiusEdit()
{
    int value = 0;
    CString text;
    _m_radiusEdit.GetWindowText(text);
    sscanf(text, "%d", &value);
    if (value > THolyGrail::s_kMaxRadius) {
        text.Format("%d", THolyGrail::s_kMaxRadius);
        _m_radiusEdit.SetWindowText(text);
    }
}
