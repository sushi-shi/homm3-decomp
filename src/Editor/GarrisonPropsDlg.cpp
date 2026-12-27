// The garrison's properties dialog. run() stores the owner, the army and
// the removable flag when OK changed any of them. The army dialog offers
// no random creatures.
#include "Editor/common.h"

#include "Editor/ArmyDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GarrisonPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Player.h"

TGarrisonPropsDlg::TGarrisonPropsDlg(TGarrison* pGarrison, EGameVersion version)
    : Dialog(TGarrisonPropsDlg::IDD),
      _m_pGarrison(pGarrison),
      _m_version(version),
      _m_pArmyDlg(std::make_unique<TArmyDlg>(pGarrison->getArmy(), version, false)),
      _m_bModified(false),
      _m_bRemovableUnits(false)
{
    _m_owner = -1;
    bindRadio(IDC_NONE_RADIO, _m_owner);
}

TGarrisonPropsDlg::~TGarrisonPropsDlg() = default;

i32 TGarrisonPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK && _m_bModified) {
        _m_pGarrison->setOwner(TPlayer(_m_owner - 1));
        _m_pGarrison->setArmy(_m_pArmyDlg->getArmy());
        _m_pGarrison->setBRemovableUnits(_m_bRemovableUnits);
    }
    return result;
}

// Label the controls, check the removable flag (disabled before
// Armageddon's Blade), and move the army dialog to the frame's top-left
// corner, after it in the tab order, before removing the frame.
void TGarrisonPropsDlg::onInit()
{
    _m_pArmyDlg->create(*this);
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pGarrison->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_OWNER_STATIC).setText(SGarrisonPropertiesDlgText::kOwnerStaticStr);
    control(IDC_NONE_RADIO).setText(SGarrisonPropertiesDlgText::kNoneRadioStr);
    control(IDC_OWNER_PLAYER1_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 1, akPlayerTraits[0].m_pColorName));
    control(IDC_OWNER_PLAYER2_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 2, akPlayerTraits[1].m_pColorName));
    control(IDC_OWNER_PLAYER3_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 3, akPlayerTraits[2].m_pColorName));
    control(IDC_OWNER_PLAYER4_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 4, akPlayerTraits[3].m_pColorName));
    control(IDC_OWNER_PLAYER5_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 5, akPlayerTraits[4].m_pColorName));
    control(IDC_OWNER_PLAYER6_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 6, akPlayerTraits[5].m_pColorName));
    control(IDC_OWNER_PLAYER7_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 7, akPlayerTraits[6].m_pColorName));
    control(IDC_OWNER_PLAYER8_RADIO).setText(
        TFormattedStdString(SGarrisonPropertiesDlgText::kPlayerRadioFmtStr, 8, akPlayerTraits[7].m_pColorName));
    control(IDC_CREATURES_STATIC).setText(SGarrisonPropertiesDlgText::kCreaturesStaticStr);
    control(IDC_REMOVABLE_CHECK).setText(SGarrisonPropertiesDlgText::kRemovableCheckStr);
    _m_bModified = false;
    _m_owner = _m_pGarrison->getOwner() + 1;
    _m_bRemovableUnits = _m_pGarrison->getBRemovableUnits();
    Dialog::onInit();
    _m_removableCheck.setCheck(_m_bRemovableUnits);
    if (_m_version < GAME_VERSION_AB)
        _m_removableCheck.enable(false);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pArmyDlg->placeAt(frame);
    frame.remove();
}

void TGarrisonPropsDlg::onOK()
{
    Dialog::onOK();
    _m_bRemovableUnits = _m_removableCheck.check() != 0;
    _m_pArmyDlg->onOK();
    _m_bModified = _m_bModified || _m_owner - 1 != _m_pGarrison->getOwner()
                   || _m_bRemovableUnits != _m_pGarrison->getBRemovableUnits()
                   || _m_pArmyDlg->wasModified();
}
