// The artifact picker. Restoration of Erathia maps offer 127 artifacts,
// Armageddon's Blade maps 129 and Shadow of Death maps all 144. OK needs a
// selection; a double click picks the clicked artifact.
//
// Evidence: h3maped 0x4b7dcf..0x4b8063. The implicit destructor has no body
// here: /OPT:ICF folded it onto an identical one at 0x4099d6.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "artifact.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/SelectArtifactDlg.h"

VA(0x004b7deb, 0x74)
TSelectArtifactDlg::TSelectArtifactDlg(CWnd* pParent, EGameVersion mapVersion, int artifact)
    : CDialog(TSelectArtifactDlg::IDD, pParent),
      _m_mapVersion(mapVersion),
      _m_artifact(artifact)
{
}

VA_COMPGEN(0x004b7e5f, 0x1c, SCALAR_DELETING_DTOR, TSelectArtifactDlg)

VA(0x004b7e7b, 0x2b)
void TSelectArtifactDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_ARTIFACT_LIST, _m_artifactList);
    DDX_Control(pDX, IDOK, _m_okButton);
}

VA(0x004b7ea6, 0x6)
BEGIN_MESSAGE_MAP(TSelectArtifactDlg, CDialog)
    ON_WM_CREATE()
    ON_LBN_SELCHANGE(IDC_ARTIFACT_LIST, OnSelChangeArtifactList)
    ON_LBN_SELCANCEL(IDC_ARTIFACT_LIST, OnSelCancelArtifactList)
    ON_LBN_DBLCLK(IDC_ARTIFACT_LIST, OnDblClkArtifactList)
END_MESSAGE_MAP()

VA(0x004b7eac, 0x25)
int TSelectArtifactDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(kSelectArtifactCaptionStr);
    return 0;
}

// List the artifacts, each item's data its artifact, and select and scroll
// to the current one; with none, OK starts disabled.
VA(0x004b7ed1, 0x11d)
BOOL TSelectArtifactDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    CDialog::OnInitDialog();
    int numArtifacts;
    if (_m_mapVersion >= GAME_VERSION_SOD)
        numArtifacts = kNumArtifacts;
    else
        numArtifacts = _m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts;
    for (int artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled
            && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial)) {
            int index = _m_artifactList.AddString(akArtifactTraits[artifact].m_name);
            _m_artifactList.SetItemData(index, artifact);
        }
    }
    if (_m_artifact != eArtifactNone) {
        int index = 0;
        while (int(_m_artifactList.GetItemData(index)) != _m_artifact)
            index++;
        _m_artifactList.SetCurSel(index);
        _m_artifactList.SetTopIndex(index);
    } else {
        _m_okButton.EnableWindow(FALSE);
    }
    return TRUE;
}

VA(0x004b7fee, 0x33)
void TSelectArtifactDlg::OnOK()
{
    CDialog::OnOK();
    _m_artifact = _m_artifactList.GetItemData(_m_artifactList.GetCurSel());
}

VA(0x004b8021, 0xe)
void TSelectArtifactDlg::OnSelChangeArtifactList()
{
    _m_okButton.EnableWindow(TRUE);
}

VA(0x004b802f, 0xe)
void TSelectArtifactDlg::OnSelCancelArtifactList()
{
    _m_okButton.EnableWindow(FALSE);
}

VA(0x004b803d, 0x26)
void TSelectArtifactDlg::OnDblClkArtifactList()
{
    if (_m_artifactList.GetCurSel() != LB_ERR)
        OnOK();
}
