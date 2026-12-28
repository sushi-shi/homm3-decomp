// The general page of the black box property sheet. The message's line
// breaks are "\n" in the box and "\r\n" in the edit; a Restoration of
// Erathia map keeps 300 characters of the message.
#include "Editor/common.h"

#include "Editor/BlackBox.h"
#include "Editor/BlackBoxPropsGeneralPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

TBlackBoxPropsGeneralPage::TBlackBoxPropsGeneralPage(TBlackBox* pBlackBox, EGameVersion mapVersion)
    : Page(TBlackBoxPropsGeneralPage::IDD),
      _m_pBlackBox(pBlackBox),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(kGeneralPageCaptionStr);
    bindText(IDC_MESSAGE_EDIT, _m_message);
}

void TBlackBoxPropsGeneralPage::onInit()
{
    control(IDC_MESSAGE_STATIC).setText(SBlackBoxPropsGeneralPageText::kMessageStaticStr);
    _m_bModified = false;
    _m_message = _m_pBlackBox->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    Page::onInit();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTreasure::s_kMaxMessageLen);
}

void TBlackBoxPropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    _m_bModified = _m_bModified || _m_message != _m_pBlackBox->getMessage();
}
