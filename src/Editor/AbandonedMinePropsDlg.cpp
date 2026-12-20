// The abandoned mine's resources dialog. Unchecking the last checked
// resource checks the next one; DoModal stores the resources when OK
// changed them.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/AbandonedMinePropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

// The check of each resource type; wood has none.
static const int g_resourceCheckIds[kNumGameResourceTypes] = {
    0,
    IDC_RES2_CHECK,
    IDC_RES3_CHECK,
    IDC_RES4_CHECK,
    IDC_RES5_CHECK,
    IDC_RES6_CHECK,
    IDC_RES7_CHECK
};

TAbandonedMinePropsDlg::TAbandonedMinePropsDlg(CWnd* pParent, TAbandonedMine* pMine)
    : CDialog(TAbandonedMinePropsDlg::IDD, pParent),
      _m_pMine(pMine),
      _m_bModified(false)
{
}

// Note a resource check's new state. When the last checked resource is
// cleared, the next resource after it (wrapping round, wood skipped) is
// checked and noted in its place.
void TAbandonedMinePropsDlg::_onResourceCheck(unsigned int type)
{
    if (!_m_aResourceCheck[type].GetCheck()) {
        if (!_m_abPotentialResource[type])
            return;
        _m_abPotentialResource.set(type, false);
        if (--_m_numPotentialResources != 0)
            return;
        unsigned int nextType = type;
        do {
            if (++nextType >= kNumGameResourceTypes)
                nextType = eResourceWood;
        } while (nextType == eResourceWood);
        _m_aResourceCheck[nextType].SetCheck(BST_CHECKED);
        _onResourceCheck(nextType);
        return;
    }
    if (!_m_abPotentialResource[type]) {
        _m_abPotentialResource.set(type, true);
        ++_m_numPotentialResources;
    }
}

void TAbandonedMinePropsDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            DDX_Control(pDX, g_resourceCheckIds[type], _m_aResourceCheck[type]);
    }
}

BEGIN_MESSAGE_MAP(TAbandonedMinePropsDlg, CDialog)
    ON_BN_CLICKED(IDC_RES2_CHECK, OnRes2Check)
    ON_BN_CLICKED(IDC_RES3_CHECK, OnRes3Check)
    ON_BN_CLICKED(IDC_RES4_CHECK, OnRes4Check)
    ON_BN_CLICKED(IDC_RES5_CHECK, OnRes5Check)
    ON_BN_CLICKED(IDC_RES6_CHECK, OnRes6Check)
    ON_BN_CLICKED(IDC_RES7_CHECK, OnRes7Check)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int TAbandonedMinePropsDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    CString caption;
    caption.Format(kObjectPropertiesCaptionFmtStr, _m_pMine->getTypeName().c_str());
    SetWindowText(caption);
    return 0;
}

int TAbandonedMinePropsDlg::DoModal()
{
    int result = CDialog::DoModal();
    if (_m_bModified) {
        for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
            if (type != eResourceWood)
                _m_pMine->setBIsPotentialResource(TGameResourceType(type), _m_abPotentialResource[type]);
        }
    }
    return result;
}

BOOL TAbandonedMinePropsDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_POTENTIAL_RESOURCES_GROUP)->SetWindowText(SAbandonedMinePropsDlgText::kPotentialResourcesStaticStr);
    GetDlgItem(IDC_RES2_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes2CheckStr);
    GetDlgItem(IDC_RES3_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes3CheckStr);
    GetDlgItem(IDC_RES4_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes4CheckStr);
    GetDlgItem(IDC_RES5_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes5CheckStr);
    GetDlgItem(IDC_RES6_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes6CheckStr);
    GetDlgItem(IDC_RES7_CHECK)->SetWindowText(SAbandonedMinePropsDlgText::kRes7CheckStr);
    _m_bModified = false;
    _m_numPotentialResources = _m_pMine->getNumPotentialResources();
    unsigned int type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_abPotentialResource[type] = _m_pMine->getBIsPotentialResource(TGameResourceType(type));
    }
    CDialog::OnInitDialog();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_aResourceCheck[type].SetCheck(_m_abPotentialResource[type]);
    }
    return TRUE;
}

void TAbandonedMinePropsDlg::OnOK()
{
    CDialog::OnOK();
    unsigned int type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_abPotentialResource[type] = _m_aResourceCheck[type].GetCheck() != 0;
    }
    for (type = 0; !_m_bModified && type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_bModified = _m_abPotentialResource[type] != _m_pMine->getBIsPotentialResource(TGameResourceType(type));
    }
}

void TAbandonedMinePropsDlg::OnRes2Check()
{
    _onResourceCheck(eResourceMercury);
}

void TAbandonedMinePropsDlg::OnRes3Check()
{
    _onResourceCheck(eResourceOre);
}

void TAbandonedMinePropsDlg::OnRes4Check()
{
    _onResourceCheck(eResourceSulfur);
}

void TAbandonedMinePropsDlg::OnRes5Check()
{
    _onResourceCheck(eResourceCrystal);
}

void TAbandonedMinePropsDlg::OnRes6Check()
{
    _onResourceCheck(eResourceGems);
}

void TAbandonedMinePropsDlg::OnRes7Check()
{
    _onResourceCheck(eResourceGold);
}
