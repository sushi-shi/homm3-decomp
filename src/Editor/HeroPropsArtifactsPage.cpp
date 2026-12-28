// The artifacts page of the hero property sheets. The artifacts dialog
// takes the frame control's place and size and shows the custom
// artifacts, or the hero's default ones disabled.
#include "Editor/common.h"

#include "Editor/ArtifactsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPropsArtifactsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsArtifactsPage::THeroPropsArtifactsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion)
    : Page(THeroPropsArtifactsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    _m_bCustomize = false;
    setText(kArtifactsPageCaptionStr);
    bindCheck(IDC_CUSTOMIZE_CHECK, _m_bCustomize);
    onClick(IDC_CUSTOMIZE_CHECK, &THeroPropsArtifactsPage::OnCustomizeCheck);
}

THeroPropsArtifactsPage::~THeroPropsArtifactsPage()
{
}

void THeroPropsArtifactsPage::setDefaultArtifacts(const THeroPrototype::TArtifactContainer& artifacts)
{
    _m_defaultArtifacts = artifacts;
    if (!_m_bCustomize)
        _m_pArtifactsDlg->setArtifacts(_m_defaultArtifacts);
}

void THeroPropsArtifactsPage::onInit()
{
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomize = _m_pNewHero->getBCustomArtifacts();
    _m_artifacts = _m_pNewHero->getArtifacts();
    Page::onInit();
    _m_pArtifactsDlg = std::make_unique<TArtifactsDlg>(*this, _m_mapVersion);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pArtifactsDlg->placeAt(frame);
    frame.remove();
    _m_pArtifactsDlg->setArtifacts(_m_bCustomize ? _m_artifacts : _m_defaultArtifacts);
    if (!_m_bCustomize)
        _m_pArtifactsDlg->enable(false);
}

void THeroPropsArtifactsPage::onOK()
{
    if (_m_bCustomize)
        _m_artifacts = _m_pArtifactsDlg->getArtifacts();
    _m_pNewHero->setBCustomArtifacts(_m_bCustomize != 0);
    _m_pNewHero->setArtifacts(_m_artifacts);
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomArtifacts() != _m_pNewHero->getBCustomArtifacts()
                   || _m_pNewHero->getArtifacts() != _m_pOldHero->getArtifacts();
}

// Customizing shows the custom artifacts kept so far; uncustomizing keeps
// them and shows the defaults again, disabled.
void THeroPropsArtifactsPage::OnCustomizeCheck()
{
    bool bWasCustomized = _m_bCustomize != 0;
    takeValues();
    if (_m_bCustomize) {
        if (!bWasCustomized) {
            _m_pArtifactsDlg->enable();
            _m_pArtifactsDlg->setArtifacts(_m_artifacts);
        }
    } else if (bWasCustomized) {
        _m_artifacts = _m_pArtifactsDlg->getArtifacts();
        _m_pArtifactsDlg->setArtifacts(_m_defaultArtifacts);
        _m_pArtifactsDlg->enable(false);
    }
}
