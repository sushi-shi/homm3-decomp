// The creatures page of the hero property sheets. The army dialog takes
// the frame control's place; unchecking customize disables it. The
// formation radios are spread (0) and grouped (1).
#include "Editor/common.h"

#include <assert.h>

#include "Editor/Hero.h"
#include "Editor/HeroPropsCreaturesPage.h"
#include "Editor/MapEditorText.h"

THeroPropsCreaturesPage::THeroPropsCreaturesPage(THeroPropsCreaturesPageParentSheet* pParentSheet, const THero* pOldHero,
                                                 THero* pNewHero, EGameVersion mapVersion, bool bRandomCreatures)
    : Page(THeroPropsCreaturesPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_bModified(false)
{
    assert(_m_pParentSheet != NULL);
    _m_formation = -1;
    setText(kCreaturesPageCaptionStr);
    _m_pArmyDlg.reset(new TArmyDlg(this, _m_pNewHero->getArmy(), mapVersion, bRandomCreatures));
    bindRadio(IDC_SPREAD_RADIO, _m_formation);
    onClick(IDC_CUSTOMIZE_CHECK, &THeroPropsCreaturesPage::OnCustomizeCheck);
}

THeroPropsCreaturesPage::~THeroPropsCreaturesPage()
{
}

// While the army is customized, its last stack emptied disables the
// sheet's OK and its first stack filled enables it again.
void THeroPropsCreaturesPage::onNumOccupiedStacksChanged(u32 newNum, u32 oldNum)
{
    if (_m_customizeCheck.check()) {
        if (newNum == 0) {
            if (oldNum > 0)
                _m_pParentSheet->onDisableOK();
        } else if (oldNum == 0)
            _m_pParentSheet->onEnableOK();
    }
}

void THeroPropsCreaturesPage::onInit()
{
    _m_pArmyDlg->create(*this);
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    control(IDC_FORMATION_STATIC).setText(SHeroPropsCreaturesPageText::kFormationStaticStr);
    control(IDC_SPREAD_RADIO).setText(SHeroPropsCreaturesPageText::kSpreadRadioStr);
    control(IDC_GROUPED_RADIO).setText(SHeroPropsCreaturesPageText::kGroupedRadioStr);
    _m_bModified = false;
    _m_formation = _m_pNewHero->getBGroupedFormation();
    Page::onInit();
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pArmyDlg->placeAt(frame);
    frame.remove();
    bool bCustomArmy = _m_pNewHero->getBCustomArmy();
    if (!bCustomArmy)
        _m_pArmyDlg->enable(false);
    _m_customizeCheck.setCheck(bCustomArmy);
#if HOMM3_FIX_BUGS
    if (bCustomArmy && _m_pArmyDlg->getNumOccupiedStacks() == 0)
        _m_pParentSheet->onDisableOK();
#endif
}

// The army dialog's OK comes first, so its stacks are read while it may
// still be enabled.
void THeroPropsCreaturesPage::onOK()
{
    _m_pArmyDlg->onOK();
    _m_pNewHero->setBCustomArmy(_m_customizeCheck.check() != 0);
    _m_pNewHero->setArmy(_m_pArmyDlg->getArmy());
    _m_pNewHero->setBGroupedFormation(_m_formation != 0);
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomArmy() != _m_pNewHero->getBCustomArmy()
                   || !(_m_pNewHero->getArmy() == _m_pOldHero->getArmy())
                   || _m_pNewHero->getBGroupedFormation() != _m_pOldHero->getBGroupedFormation();
}

// Uncustomizing disables the army and releases OK if the army was empty;
// customizing enables it and holds OK off while it is empty.
void THeroPropsCreaturesPage::OnCustomizeCheck()
{
    if (!_m_customizeCheck.check()) {
        if (_m_pArmyDlg->isEnabled()) {
            if (_m_pArmyDlg->getNumOccupiedStacks() == 0)
                _m_pParentSheet->onEnableOK();
            _m_pArmyDlg->enable(false);
        }
    } else if (!_m_pArmyDlg->isEnabled()) {
        _m_pArmyDlg->enable();
        if (_m_pArmyDlg->getNumOccupiedStacks() == 0)
            _m_pParentSheet->onDisableOK();
    }
}
