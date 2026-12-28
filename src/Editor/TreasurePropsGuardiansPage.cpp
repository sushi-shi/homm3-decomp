// The guardians page of the treasure property sheets. The army dialog takes
// the frame control's place; unchecking customize disables it.
#include "Editor/common.h"

#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/TreasurePropsGuardiansPage.h"

TTreasurePropsGuardiansPage::TTreasurePropsGuardiansPage(TTreasure* pTreasure, EGameVersion mapVersion)
    : Page(TTreasurePropsGuardiansPage::IDD),
      _m_pTreasure(pTreasure),
      _m_armyDlg(_m_pTreasure->getGuardians(), mapVersion, false),
      _m_bCustomGuardians(false),
      _m_bModified(false)
{
    _m_bCustomize = 0;
    setText(kGuardiansPageCaptionStr);
    bindCheck(IDC_CUSTOMIZE_CHECK, _m_bCustomize);
    onClick(IDC_CUSTOMIZE_CHECK, &TTreasurePropsGuardiansPage::OnCustomizeCheck);
}

void TTreasurePropsGuardiansPage::onInit()
{
    _m_armyDlg.create(*this);
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomGuardians = _m_pTreasure->getBCustomGuardians();
    _m_bCustomize = _m_bCustomGuardians;
    Page::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    _m_armyDlg.placeAt(frame);
    frame.remove();
    _m_armyDlg.enable(_m_bCustomize != 0);
}

// Take the customize flag and the army dialog's guardians.
void TTreasurePropsGuardiansPage::onOK()
{
    Page::onOK();
    _m_armyDlg.onOK();
    _m_bCustomGuardians = _m_bCustomize != 0;
    _m_bModified = _m_bModified || _m_bCustomGuardians != _m_pTreasure->getBCustomGuardians()
                   || _m_armyDlg.wasModified();
}

void TTreasurePropsGuardiansPage::OnCustomizeCheck()
{
    takeValues();
    _m_armyDlg.enable(_m_bCustomize != 0);
}
