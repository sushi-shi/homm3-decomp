// The scenario properties sheet. A map imported or removed on the general
// page goes into the campaign copy at once and the other pages follow it.
#include "CampaignEditor/common.h"

#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/ScenarioPropsSheet.h"

// modifyScenario gives the copy scenarios of its own, which the pages then
// refer to.
TScenarioPropsSheet::TScenarioPropsSheet(TCampaignDoc* pDoc, i32 scenario)
    : Sheet(kScenarioPropsSheetCaptionStr),
      _m_pDoc(pDoc),
      _m_scenario(scenario),
      _m_campaign(*pDoc->getCampaign()),
      _m_generalPage(this, pDoc, &_m_campaign, scenario),
      _m_prologuePage(pDoc->getCampaign()->getScenario(scenario), _m_campaign.modifyScenario(scenario),
                      pDoc->getVersion()),
      _m_epiloguePage(pDoc->getCampaign()->getScenario(scenario), _m_campaign.modifyScenario(scenario),
                      pDoc->getVersion()),
      _m_crossoverPage(pDoc->getCampaign()->getScenario(scenario), _m_campaign.modifyScenario(scenario),
                       pDoc->getVersion()),
      _m_startingOptionsPage(*pDoc->getCampaign(), _m_campaign, scenario, pDoc->getVersion())
{
    addPage(_m_generalPage);
    addPage(_m_prologuePage);
    addPage(_m_epiloguePage);
    addPage(_m_crossoverPage);
    addPage(_m_startingOptionsPage);
}

bool TScenarioPropsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_prologuePage.wasModified() || _m_epiloguePage.wasModified()
           || _m_crossoverPage.wasModified() || _m_startingOptionsPage.wasModified();
}

void TScenarioPropsSheet::_updatePages()
{
    _m_prologuePage.update();
    _m_epiloguePage.update();
    _m_crossoverPage.update();
    _m_startingOptionsPage.update();
}

void TScenarioPropsSheet::setMap(std::auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_campaign.setScenarioMap(_m_scenario, pMap);
    _updatePages();
}

void TScenarioPropsSheet::removeMap()
{
    _m_campaign.removeScenarioMap(_m_scenario);
    _updatePages();
}

i32 TScenarioPropsSheet::run()
{
    i32 result = Sheet::run();
    if (result == IDOK && wasModified())
        *_m_pDoc->getCampaign() = _m_campaign;
    return result;
}
