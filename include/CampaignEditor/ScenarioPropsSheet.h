// The scenario properties sheet: edits a copy of the document's campaign
// through its general, prologue, epilogue, crossover and starting options
// pages, and gives the copy back to the document when OK changed it.
#ifndef HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSHEET_H
#define HOMM3_CAMPAIGN_EDITOR_SCENARIOPROPSSHEET_H

#include <memory>

#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/ScenarioPropsCrossoverPage.h"
#include "CampaignEditor/ScenarioPropsGeneralPage.h"
#include "CampaignEditor/ScenarioPropsProloguePage.h"
#include "CampaignEditor/ScenarioPropsStartingOptionsPage.h"

class TCampaignDoc;

class TScenarioPropsSheet : public CPropertySheet, private TScenarioPropsGeneralPage::TParentSheet {
public:
    TScenarioPropsSheet(CWnd* pParent, TCampaignDoc* pDoc, int scenario);
    virtual ~TScenarioPropsSheet();

    bool wasModified() const;

    virtual int DoModal();

protected:
    DECLARE_MESSAGE_MAP()

private:
    virtual void setMap(std::auto_ptr<TCampaignScenarioMap> pMap);
    virtual void removeMap();

    int _getScenarioIndex() const { return _m_scenario; }

    TCampaignDoc* _m_pDoc;
    int _m_scenario;
    std::auto_ptr<TCampaign> _m_pCampaign;
    std::auto_ptr<TScenarioPropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TScenarioPropsProloguePage> _m_pProloguePage;
    std::auto_ptr<TScenarioPropsEpiloguePage> _m_pEpiloguePage;
    std::auto_ptr<TScenarioPropsCrossoverPage> _m_pCrossoverPage;
    std::auto_ptr<TScenarioPropsStartingOptionsPage> _m_pStartingOptionsPage;
};

#endif
