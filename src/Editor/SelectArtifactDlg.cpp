// The artifact picker. Restoration of Erathia maps offer 127 artifacts,
// Armageddon's Blade maps 129 and Shadow of Death maps all 144. OK needs a
// selection; a double click picks the clicked artifact.
#include "Editor/common.h"

#include "artifact.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/SelectArtifactDlg.h"

TSelectArtifactDlg::TSelectArtifactDlg(EGameVersion mapVersion, i32 artifact)
    : Dialog(TSelectArtifactDlg::IDD),
      _m_mapVersion(mapVersion),
      _m_artifact(artifact)
{
    onSelect(IDC_ARTIFACT_LIST, &TSelectArtifactDlg::OnSelChangeArtifactList);
    onDoubleClick(IDC_ARTIFACT_LIST, &TSelectArtifactDlg::OnDblClkArtifactList);
}

// List the artifacts, each item's data its artifact, and select and scroll
// to the current one; with none, OK starts disabled.
void TSelectArtifactDlg::onInit()
{
    setText(kSelectArtifactCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    Dialog::onInit();
    i32 numArtifacts;
    if (_m_mapVersion >= GAME_VERSION_SOD)
        numArtifacts = kNumArtifacts;
    else
        numArtifacts = _m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts;
    for (i32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!akArtifactTraits[artifact].m_disabled
            && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial)) {
            i32 index = _m_artifactList.add(akArtifactTraits[artifact].m_name);
            _m_artifactList.setItemData(index, artifact);
        }
    }
    if (_m_artifact != eArtifactNone) {
        i32 index = 0;
        while (i32(_m_artifactList.itemData(index)) != _m_artifact)
            index++;
        _m_artifactList.select(index);
        _m_artifactList.setTop(index);
    } else {
        _m_okButton.enable(false);
    }
}

void TSelectArtifactDlg::onOK()
{
    Dialog::onOK();
    _m_artifact = _m_artifactList.itemData(_m_artifactList.selected());
}

void TSelectArtifactDlg::OnSelChangeArtifactList()
{
    _m_okButton.enable();
}

void TSelectArtifactDlg::OnDblClkArtifactList()
{
    if (_m_artifactList.selected() != -1)
        onOK();
}
