// The sign properties dialog. run() stores the edited message in the sign
// on OK; the edit shows it with Windows line breaks.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/SignPropsDlg.h"
#include "Editor/StringUtil.h"

TSignPropsDlg::TSignPropsDlg(TSign* pSign)
    : Dialog(TSignPropsDlg::IDD),
      _m_pSign(pSign),
      _m_bModified(false)
{
    assert(_m_pSign != NULL);
    bindText(IDC_SIGN_MESSAGE_EDIT, _m_text);
}

i32 TSignPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK)
        _m_pSign->setText(_m_text);
    return result;
}

void TSignPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pSign->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_MESSAGE_STATIC).setText(SSignPropsDlgText::kMessageStaticStr);
    _m_bModified = false;
    _m_text = _m_pSign->getText();
    replaceAll(_m_text, "\n", "\r\n");
    Dialog::onInit();
    _m_messageEdit.setLimit(TSign::s_kMaxTextLen);
}

void TSignPropsDlg::onOK()
{
    Dialog::onOK();
    replaceAll(_m_text, "\r\n", "\n");
    _m_bModified = _m_bModified || _m_text != _m_pSign->getText();
}
