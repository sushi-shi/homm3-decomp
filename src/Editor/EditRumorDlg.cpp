// The rumor editor. The edit control shows the text with Windows line
// breaks; onOK stores it back with the map's bare newlines.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/EditRumorDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/StringUtil.h"

TEditRumorDlg::TEditRumorDlg(const TRumor& rumor)
    : Dialog(TEditRumorDlg::IDD),
      _m_rumor(rumor)
{
    bindText(IDC_RUMOR_NAME_EDIT, _m_rumorName);
    bindText(IDC_RUMOR_TEXT_EDIT, _m_rumorText);
    onChange(IDC_RUMOR_NAME_EDIT, &TEditRumorDlg::OnChangeRumorNameEdit);
    onChange(IDC_RUMOR_TEXT_EDIT, &TEditRumorDlg::OnChangeRumorTextEdit);
}

void TEditRumorDlg::onOK()
{
    assert(!_isspace(_m_rumorName));
    assert(!_isspace(_m_rumorText));
    Dialog::onOK();
    replaceAll(_m_rumorText, "\r\n", "\n");
    _m_rumor.setNameAndText(_m_rumorName, _m_rumorText);
}

// Enable OK only while neither the name nor the text is blank.
void TEditRumorDlg::_checkStrings()
{
    takeValues();
    _m_okButton.enable(!_isspace(_m_rumorName) && !_isspace(_m_rumorText));
}

void TEditRumorDlg::onInit()
{
    setText(kEditRumorCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_RUMOR_NAME_STATIC).setText(SEditRumorDlgText::kNameStaticStr);
    control(IDC_RUMOR_TEXT_STATIC).setText(SEditRumorDlgText::kTextStaticStr);
    _m_rumorName = _m_rumor.getName();
    _m_rumorText = _m_rumor.getText();
    replaceAll(_m_rumorText, "\n", "\r\n");
    Dialog::onInit();
    _m_rumorTextEdit.setLimit(TRumor::s_kMaxTextLen);
    if (_isspace(_m_rumorName) || _isspace(_m_rumorText))
        _m_okButton.enable(false);
}

// Either edit's change checks both strings.
void TEditRumorDlg::OnChangeRumorNameEdit()
{
    _checkStrings();
}

void TEditRumorDlg::OnChangeRumorTextEdit()
{
    _checkStrings();
}
