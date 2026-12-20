// The resource quantities dialog. A taken quantity is negative; it shows as
// its magnitude with the take radio set. The file does without stdafx.h: the
// MFC classes come from the headers named here.
#include <afxwin.h>
#include <afxcmn.h>

#include <stdio.h>
#include <algorithm>

// Array.h copies with the library's unqualified names, which stdafx.h opens
// for every other source.
using namespace std;

#include "va.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"

// The edit, spin and give radio of each resource; the take radio follows
// the give radio in its group.
struct TResourceControlIDs {
    int m_editID;
    int m_spinID;
    int m_giveRadioID;
};

static const TResourceControlIDs g_resourceQuantityControlIds[kNumGameResourceTypes] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN, IDC_RESOURCE1_GIVE_RADIO },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN, IDC_RESOURCE2_GIVE_RADIO },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN, IDC_RESOURCE3_GIVE_RADIO },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN, IDC_RESOURCE4_GIVE_RADIO },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN, IDC_RESOURCE5_GIVE_RADIO },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN, IDC_RESOURCE6_GIVE_RADIO },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN, IDC_RESOURCE7_GIVE_RADIO }
};

TResourceQuantitiesDlg::TResourceQuantitiesDlg(const TResourceQuantities& resourceQuantities)
    : CDialog(TResourceQuantitiesDlg::IDD),
      _m_originalQuantities(resourceQuantities),
      _m_bModified(false)
{
}

void TResourceQuantitiesDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int i = 0; i < kNumGameResourceTypes; i++) {
        DDX_Control(pDX, g_resourceQuantityControlIds[i].m_editID, _m_aControls[i].m_edit);
        DDX_Control(pDX, g_resourceQuantityControlIds[i].m_spinID, _m_aControls[i].m_spin);
        DDX_Radio(pDX, g_resourceQuantityControlIds[i].m_giveRadioID, _m_aControls[i].m_take);
    }
}

BEGIN_MESSAGE_MAP(TResourceQuantitiesDlg, CDialog)
END_MESSAGE_MAP()

BOOL TResourceQuantitiesDlg::OnInitDialog()
{
    GetDlgItem(IDC_RESOURCE1_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes1StaticStr);
    GetDlgItem(IDC_RESOURCE2_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes2StaticStr);
    GetDlgItem(IDC_RESOURCE3_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes3StaticStr);
    GetDlgItem(IDC_RESOURCE4_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes4StaticStr);
    GetDlgItem(IDC_RESOURCE5_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes5StaticStr);
    GetDlgItem(IDC_RESOURCE6_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes6StaticStr);
    GetDlgItem(IDC_RESOURCE7_STATIC)->SetWindowText(SResourceQuantitiesDlgText::kRes7StaticStr);
    GetDlgItem(IDC_RESOURCE1_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE2_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE3_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE4_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE5_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE6_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE7_GIVE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kGiveRadioStr);
    GetDlgItem(IDC_RESOURCE1_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE2_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE3_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE4_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE5_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE6_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    GetDlgItem(IDC_RESOURCE7_TAKE_RADIO)->SetWindowText(SResourceQuantitiesDlgText::kTakeRadioStr);
    _m_bModified = false;
    _m_resourceQuantities = _m_originalQuantities;
    unsigned int type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aControls[type].m_take = _m_resourceQuantities.get(TGameResourceType(type)) < 0;
    CDialog::OnInitDialog();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _m_aControls[type].m_edit.LimitText(TDigits<TResourceQuantities::s_kMax>::getDigits());
        int quantity = _m_resourceQuantities.get(TGameResourceType(type));
        if (quantity < 0)
            quantity = -quantity;
        CString text;
        text.Format("%d", quantity);
        _m_aControls[type].m_edit.SetWindowText(text);
        _m_aControls[type].m_spin.SetRange(0, UD_MAXVAL);
    }
    return TRUE;
}

// Take each typed quantity, negated when it is taken.
void TResourceQuantitiesDlg::OnOK()
{
    CDialog::OnOK();
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        int quantity = 0;
        CString text;
        _m_aControls[type].m_edit.GetWindowText(text);
        sscanf(text, "%d", &quantity);
        if (_m_aControls[type].m_take)
            quantity = -quantity;
        _m_resourceQuantities.set(TGameResourceType(type), quantity);
    }
    _m_bModified = _m_bModified || _m_resourceQuantities != _m_originalQuantities;
}
