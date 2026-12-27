// The artifact picker: a list of the map version's artifacts, the special
// and disabled ones left out. The chosen artifact is -1 for none.
#ifndef HOMM3_EDITOR_SELECTARTIFACTDLG_H
#define HOMM3_EDITOR_SELECTARTIFACTDLG_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSelectArtifactDlg : public dialogs::Dialog {
public:
    TSelectArtifactDlg(EGameVersion mapVersion, i32 artifact);

    i32 getArtifact() const { return _m_artifact; }

    enum { IDD = IDD_SELECT_ARTIFACT };
    dialogs::List& _m_artifactList = get<dialogs::List>(IDC_ARTIFACT_LIST);
    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);

protected:
    void onInit() override;
    void onOK() override;
    void OnSelChangeArtifactList();
    void OnDblClkArtifactList();

private:
    EGameVersion _m_mapVersion;
    i32 _m_artifact;
};

#endif
