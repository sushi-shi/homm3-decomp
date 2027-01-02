// The campaign view, the middle of the main window: holds the campaign map
// window, names the selected region in the frame's status bar and opens the
// scenario and campaign property dialogs.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVIEW_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNVIEW_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "CampaignEditor/CampaignMapWnd.h"

class TCampaignDoc;

class TCampaignView : public dialogs::Dialog, public dialogs::CommandTarget, private TCampaignMapWndClient {
public:
    // The status bar, which the main frame implements.
    class TStatusUI {
    public:
        virtual void setScenarioName(const utf8::Text& name) = 0;
    };

    TCampaignView(TCampaignDoc* pDocument, TStatusUI* pStatusUI);

    TCampaignDoc* GetDocument() const { return _m_pDocument; }
    TCampaignMapWnd& getMapWnd() { return _m_mapWnd; }

    // The document has another campaign.
    void OnInitialUpdate();
    // The campaign has changed.
    void OnUpdate();

protected:
    void onSize() override;

    void OnCampaignProperties();

private:
    const TCampaign* getCampaign() override;
    void selectScenario(i32 scenario) override;
    void editScenario(i32 scenario) override;

    TCampaignDoc* _m_pDocument;
    TStatusUI* _m_pStatusUI;
    TCampaignMapWnd& _m_mapWnd;
};

#endif
