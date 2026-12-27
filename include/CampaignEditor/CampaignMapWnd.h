// The campaign map window: the campaign's map image with each scenario's
// region drawn over it in the region's color, selected, with a map or
// without one. A click selects a region, a double click or the context
// menu's command edits its scenario, and a tip names the region under
// the cursor. The window asks its client, the view, for the campaign and
// tells it what was selected or is to be edited.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNMAPWND_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNMAPWND_H

#include <memory>
#include <string>

#include "fixed_ints.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "resourceptr.h"
#include "Dialogs/MainWindow.h"
#include "Editor/Player.h"

class TCampaign;

class TCampaignMapWndClient {
public:
    virtual const TCampaign* getCampaign() = 0;
    virtual void selectScenario(i32 scenario) = 0;
    virtual void editScenario(i32 scenario) = 0;
};

class TCampaignMapWnd : public dialogs::View, public dialogs::CommandTarget {
public:
    explicit TCampaignMapWnd(TCampaignMapWndClient* pClient);

    void initialUpdate();
    void update();
    i32 getSelectedScenario() const { return _m_selectedScenario; }

    std::string tip(i32 x, i32 y) const override;
    void onPress(i32 x, i32 y) override;
    void onDoublePress(i32 x, i32 y) override;
    void onRightClick(i32 x, i32 y) override;

protected:
    void OnScenarioProperties();

private:
    // A region's images by player color.
    struct TRegionImages {
        TResourcePtr<Bitmap816> m_selected[kNumPlayers];
        TResourcePtr<Bitmap816> m_enabled[kNumPlayers];
        TResourcePtr<Bitmap816> m_conquered[kNumPlayers];
    };

    i32 _getScenario(i32 x, i32 y) const;

    TCampaignMapWndClient* _m_pClient;
    i32 _m_selectedScenario;
    TResourcePtr<Bitmap16Bit> _m_pMapImage;
    std::unique_ptr<TRegionImages[]> _m_regionImages;
};

#endif
