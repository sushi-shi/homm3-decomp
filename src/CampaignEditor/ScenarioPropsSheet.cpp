// ScenarioPropsSheet.cpp - the scenario properties sheet. A map imported
// or removed on the general page goes into the campaign copy at once and
// the other pages follow it.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/ScenarioPropsSheet.h"

// The document's campaign is named before the old scenario is looked up, and
// the index goes through _getScenarioIndex().
TScenarioPropsSheet::TScenarioPropsSheet(CWnd* pParent, TCampaignDoc* pDoc, int scenario)
    : CPropertySheet(kScenarioPropsSheetCaptionStr, pParent),
      _m_pDoc(pDoc),
      _m_scenario(scenario)
{
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pCampaign = std::auto_ptr<TCampaign>(new TCampaign(*pDoc->getCampaign()));
    if (_m_pCampaign.get() == NULL)
        throw TAllocationFailure();
    const TCampaign* pOldCampaign = _m_pDoc->getCampaign();
    const TScenario& oldScenario = pOldCampaign->getScenario(_getScenarioIndex());
    TScenario& newScenario = _m_pCampaign->modifyScenario(_m_scenario);
    _m_pGeneralPage = std::auto_ptr<TScenarioPropsGeneralPage>(
        new TScenarioPropsGeneralPage(this, _m_pDoc, _m_pCampaign.get(), scenario));
    if (_m_pGeneralPage.get() == NULL)
        throw TAllocationFailure();
    _m_pProloguePage = std::auto_ptr<TScenarioPropsProloguePage>(
        new TScenarioPropsProloguePage(oldScenario, newScenario, pDoc->getVersion()));
    if (_m_pProloguePage.get() == NULL)
        throw TAllocationFailure();
    _m_pEpiloguePage = std::auto_ptr<TScenarioPropsEpiloguePage>(
        new TScenarioPropsEpiloguePage(oldScenario, newScenario, pDoc->getVersion()));
    if (_m_pEpiloguePage.get() == NULL)
        throw TAllocationFailure();
    _m_pCrossoverPage = std::auto_ptr<TScenarioPropsCrossoverPage>(
        new TScenarioPropsCrossoverPage(oldScenario, newScenario, pDoc->getVersion()));
    if (_m_pCrossoverPage.get() == NULL)
        throw TAllocationFailure();
    _m_pStartingOptionsPage = std::auto_ptr<TScenarioPropsStartingOptionsPage>(new TScenarioPropsStartingOptionsPage(
        *_m_pDoc->getCampaign(), *_m_pCampaign, _m_scenario, pDoc->getVersion()));
    if (_m_pStartingOptionsPage.get() == NULL)
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pProloguePage.get());
    AddPage(_m_pEpiloguePage.get());
    AddPage(_m_pCrossoverPage.get());
    AddPage(_m_pStartingOptionsPage.get());
}

TScenarioPropsSheet::~TScenarioPropsSheet()
{
    RemovePage(_m_pStartingOptionsPage.get());
    RemovePage(_m_pCrossoverPage.get());
    RemovePage(_m_pEpiloguePage.get());
    RemovePage(_m_pProloguePage.get());
    RemovePage(_m_pGeneralPage.get());
}

bool TScenarioPropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pProloguePage->wasModified() || _m_pEpiloguePage->wasModified()
           || _m_pCrossoverPage->wasModified() || _m_pStartingOptionsPage->wasModified();
}

void TScenarioPropsSheet::setMap(std::auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_pCampaign->setScenarioMap(_m_scenario, pMap);
    _m_pProloguePage->update();
    _m_pEpiloguePage->update();
    _m_pCrossoverPage->update();
    _m_pStartingOptionsPage->update();
}

void TScenarioPropsSheet::removeMap()
{
    _m_pCampaign->removeScenarioMap(_m_scenario);
    _m_pProloguePage->update();
    _m_pEpiloguePage->update();
    _m_pCrossoverPage->update();
    _m_pStartingOptionsPage->update();
}

BEGIN_MESSAGE_MAP(TScenarioPropsSheet, CPropertySheet)
END_MESSAGE_MAP()

int TScenarioPropsSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (result == IDOK && wasModified())
        *_m_pDoc->getCampaign() = *_m_pCampaign;
    return result;
}
