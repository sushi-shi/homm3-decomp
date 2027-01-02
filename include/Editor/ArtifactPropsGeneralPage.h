// The general page of the artifact property sheet: the artifact's type
// name and its pickup message.
#ifndef HOMM3_EDITOR_ARTIFACTPROPSGENERALPAGE_H
#define HOMM3_EDITOR_ARTIFACTPROPSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameArtifact;

class TArtifactPropsGeneralPage : public dialogs::Page {
public:
    TArtifactPropsGeneralPage(TGameArtifact* pArtifact, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    utf8::Text getMessage() const { return _m_message; }

    enum { IDD = IDD_ARTIFACT_PROPS_GENERAL };
    dialogs::Edit& _m_messageEdit = get<dialogs::Edit>(IDC_MESSAGE_EDIT);
    utf8::Text _m_typeName;
    utf8::Text _m_message;

    void onInit() override;
    void onOK() override;

private:
    TGameArtifact* _m_pArtifact;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
};

#endif
