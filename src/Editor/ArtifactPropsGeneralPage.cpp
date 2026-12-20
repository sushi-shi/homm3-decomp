// The general page of the artifact property sheet. The message's line
// breaks are "\n" in the artifact and "\r\n" in the edit; a Restoration of
// Erathia map keeps 300 characters of the message.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/ArtifactPropsGeneralPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

TArtifactPropsGeneralPage::TArtifactPropsGeneralPage(TGameArtifact* pArtifact, EGameVersion mapVersion)
    : CPropertyPage(TArtifactPropsGeneralPage::IDD),
      _m_pArtifact(pArtifact),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    _m_typeName = _T("");
    _m_message = _T("");
    m_psp.pszTitle = m_strCaption = kGeneralPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TArtifactPropsGeneralPage::~TArtifactPropsGeneralPage()
{
}

void TArtifactPropsGeneralPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_MESSAGE_EDIT, _m_messageEdit);
    DDX_Text(pDX, IDC_ARTIFACT_TYPE_STATIC, _m_typeName);
    DDX_Text(pDX, IDC_MESSAGE_EDIT, _m_message);
}

BEGIN_MESSAGE_MAP(TArtifactPropsGeneralPage, CPropertyPage)
END_MESSAGE_MAP()

BOOL TArtifactPropsGeneralPage::OnInitDialog()
{
    GetDlgItem(IDC_TYPE_STATIC)->SetWindowText(SArtifactPropsGeneralPageText::kTypeStaticStr);
    GetDlgItem(IDC_MESSAGE_STATIC)->SetWindowText(SArtifactPropsGeneralPageText::kMessageStaticStr);
    GetDlgItem(IDC_NOTE_STATIC)->SetWindowText(SArtifactPropsGeneralPageText::kNoteStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pArtifact->getTypeName().c_str();
    _m_message = _m_pArtifact->getMessage().c_str();
    _m_message.Replace("\n", "\r\n");
    CPropertyPage::OnInitDialog();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.LimitText(TTreasure::s_kMaxMessageLen);
    return TRUE;
}

void TArtifactPropsGeneralPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_message.Replace("\r\n", "\n");
    _m_bModified = _m_bModified || std::string(_m_message) != _m_pArtifact->getMessage();
}
