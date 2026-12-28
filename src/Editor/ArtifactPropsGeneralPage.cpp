// The general page of the artifact property sheet. The message's line
// breaks are "\n" in the artifact and "\r\n" in the edit; a Restoration of
// Erathia map keeps 300 characters of the message.
#include "Editor/common.h"

#include "Editor/ArtifactPropsGeneralPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/StringUtil.h"

TArtifactPropsGeneralPage::TArtifactPropsGeneralPage(TGameArtifact* pArtifact, EGameVersion mapVersion)
    : Page(TArtifactPropsGeneralPage::IDD),
      _m_pArtifact(pArtifact),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(kGeneralPageCaptionStr);
    bindText(IDC_ARTIFACT_TYPE_STATIC, _m_typeName);
    bindText(IDC_MESSAGE_EDIT, _m_message);
}

void TArtifactPropsGeneralPage::onInit()
{
    control(IDC_TYPE_STATIC).setText(SArtifactPropsGeneralPageText::kTypeStaticStr);
    control(IDC_MESSAGE_STATIC).setText(SArtifactPropsGeneralPageText::kMessageStaticStr);
    control(IDC_NOTE_STATIC).setText(SArtifactPropsGeneralPageText::kNoteStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pArtifact->getTypeName();
    _m_message = _m_pArtifact->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    Page::onInit();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTreasure::s_kMaxMessageLen);
}

void TArtifactPropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    _m_bModified = _m_bModified || _m_message != _m_pArtifact->getMessage();
}
