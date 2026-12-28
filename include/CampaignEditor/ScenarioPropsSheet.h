// The scenario properties sheet: edits a copy of the document's campaign
// through its general, prologue, epilogue, crossover and starting options
// pages, and gives the copy back to the document when OK changed it.
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSHEET_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSHEET_H

#include <memory>

#include "fixed_ints.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/ScenarioPropsCrossoverPage.h"
#include "CampaignEditor/ScenarioPropsGeneralPage.h"
#include "CampaignEditor/ScenarioPropsProloguePage.h"
#include "CampaignEditor/ScenarioPropsStartingOptionsPage.h"

class TCampaignDoc;

class TScenarioPropsSheet : public dialogs::Sheet, private TScenarioPropsGeneralPage::TParentSheet {
public:
    TScenarioPropsSheet(TCampaignDoc* pDoc, i32 scenario);

    bool wasModified() const;

    i32 run() override;

private:
    void setMap(std::auto_ptr<TCampaignScenarioMap> pMap) override;
    void removeMap() override;

    void _updatePages();

    TCampaignDoc* _m_pDoc;
    i32 _m_scenario;
    TCampaign _m_campaign;
    TScenarioPropsGeneralPage _m_generalPage;
    TScenarioPropsProloguePage _m_prologuePage;
    TScenarioPropsEpiloguePage _m_epiloguePage;
    TScenarioPropsCrossoverPage _m_crossoverPage;
    TScenarioPropsStartingOptionsPage _m_startingOptionsPage;
};

#endif
