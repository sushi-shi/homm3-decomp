// The owner dialog of flaggable objects. run() stores the chosen owner
// on OK; a double click on any owner radio is an OK.
#include "Editor/common.h"

#include "Editor/FlaggablePropsDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Player.h"

TFlaggablePropsDlg::TFlaggablePropsDlg(TFlaggableObject* pFlaggable)
    : Dialog(TFlaggablePropsDlg::IDD),
      _m_pFlaggable(pFlaggable),
      _m_bModified(false)
{
    _m_owner = -1;
    bindRadio(IDC_NONE_RADIO, _m_owner);
    onDoubleClick(IDC_NONE_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER1_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER2_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER3_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER4_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER5_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER6_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER7_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
    onDoubleClick(IDC_OWNER_PLAYER8_RADIO, &TFlaggablePropsDlg::OnDoubleClickedOwnerRadio);
}

i32 TFlaggablePropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK)
        _m_pFlaggable->setOwner(TPlayer(_m_owner - 1));
    return result;
}

void TFlaggablePropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pFlaggable->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_OWNER_STATIC).setText(SFlaggablePropsDlgText::kOwnerStaticStr);
    control(IDC_NONE_RADIO).setText(SFlaggablePropsDlgText::kNoneRadioStr);
    control(IDC_OWNER_PLAYER1_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 1, akPlayerTraits[0].m_pColorName));
    control(IDC_OWNER_PLAYER2_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 2, akPlayerTraits[1].m_pColorName));
    control(IDC_OWNER_PLAYER3_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 3, akPlayerTraits[2].m_pColorName));
    control(IDC_OWNER_PLAYER4_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 4, akPlayerTraits[3].m_pColorName));
    control(IDC_OWNER_PLAYER5_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 5, akPlayerTraits[4].m_pColorName));
    control(IDC_OWNER_PLAYER6_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 6, akPlayerTraits[5].m_pColorName));
    control(IDC_OWNER_PLAYER7_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 7, akPlayerTraits[6].m_pColorName));
    control(IDC_OWNER_PLAYER8_RADIO).setText(
        TFormattedStdString(SFlaggablePropsDlgText::kPlayerRadioFmtStr, 8, akPlayerTraits[7].m_pColorName));
    _m_bModified = false;
    _m_owner = _m_pFlaggable->getOwner() + 1;
    Dialog::onInit();
}

void TFlaggablePropsDlg::onOK()
{
    Dialog::onOK();
    _m_bModified = _m_bModified || _m_owner - 1 != _m_pFlaggable->getOwner();
}

void TFlaggablePropsDlg::OnDoubleClickedOwnerRadio()
{
    onOK();
}
