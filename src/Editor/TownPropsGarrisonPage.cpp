// The garrison page of the town property sheet. The army dialog takes the
// frame control's place; unchecking customize disables it.
// The army dialog keeps a reference to the army it is given. That is the
// garrison of the map as it was, which the copy shares until OK: editing the
// visiting hero replaces the town in the copy.
#include "Editor/common.h"

#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Town.h"
#include "Editor/TownPropsGarrisonPage.h"

TTownPropsGarrisonPage::TTownPropsGarrisonPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID)
    : Page(TTownPropsGarrisonPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false),
      _m_bCustomGarrison(false),
      _m_armyDlg(_m_pOldTown->getGarrison(), newMap.getVersion(), _m_pOldTown->getType() == RANDOM_TOWN),
      _m_bGroupedFormation(false)
{
    _m_formation = -1;
    setText(kGarrisonPageCaptionStr);
    bindRadio(IDC_SPREAD_RADIO, _m_formation);
    onClick(IDC_CUSTOMIZE_CHECK, &TTownPropsGarrisonPage::OnCustomizeCheck);
}

const TTown* TTownPropsGarrisonPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

TTown* TTownPropsGarrisonPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

// Name the controls, load the formation, put the army dialog at the frame's
// top left (after it in the tab order) and remove the frame; without a custom
// garrison the army dialog is disabled.
void TTownPropsGarrisonPage::onInit()
{
    _m_armyDlg.create(*this);
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    control(IDC_FORMATION_STATIC).setText(STownPropsGarrisonPageText::kFormationStaticStr);
    control(IDC_SPREAD_RADIO).setText(STownPropsGarrisonPageText::kSpreadRadioStr);
    control(IDC_GROUPED_RADIO).setText(STownPropsGarrisonPageText::kGroupedRadioStr);
    _m_bModified = false;
    const TTown* pNewTown = _getNewTown();
    _m_bCustomGarrison = pNewTown->getBCustomGarrison();
    _m_bGroupedFormation = pNewTown->getBGroupedFormation();
    _m_formation = _m_bGroupedFormation ? 1 : 0;
    Page::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    _m_armyDlg.placeAt(frame);
    frame.remove();
    if (_m_bCustomGarrison)
        _m_customizeCheck.setCheck(1);
    else
        _m_armyDlg.enable(false);
}

// Store the customize flag, the army dialog's garrison and the formation.
void TTownPropsGarrisonPage::onOK()
{
    Page::onOK();
    _m_armyDlg.onOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setBCustomGarrison(_m_customizeCheck.check() != 0);
    pNewTown->setGarrison(_m_armyDlg.getArmy());
    pNewTown->setBGroupedFormation(_m_formation != 0);
    _m_bModified = _m_bModified || _m_pOldTown->getBCustomGarrison() != pNewTown->getBCustomGarrison()
                   || _m_armyDlg.wasModified()
                   || _m_pOldTown->getBGroupedFormation() != pNewTown->getBGroupedFormation();
}

void TTownPropsGarrisonPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        if (!_m_armyDlg.isEnabled())
            _m_armyDlg.enable();
    } else {
        if (_m_armyDlg.isEnabled())
            _m_armyDlg.enable(false);
    }
}
