// The campaign map window: the campaign's map image with each scenario's
// region drawn over it in the region's color, selected, with a map or
// without one. A click selects a region, a double click or the context
// menu's command edits its scenario, and a tip names the region under
// the cursor. The window asks its client, the view, for the campaign and
// tells it what was selected or is to be edited.
//
//     +------------------+
//     |   +----------+   |     In the middle where there is more room than
//     |   |   map    |   |     map, and with a scroll bar where there is less.
//     |   +----------+   |
//     +------------------+
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNMAPWND_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNMAPWND_H

#include <memory>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "resourceptr.h"
#include "Dialogs/Canvas.h"
#include "Dialogs/MainWindow.h"
#include "Editor/Player.h"

class TCampaign;

class TCampaignMapWndClient {
public:
    virtual const TCampaign* getCampaign() = 0;
    virtual void selectScenario(i32 scenario) = 0;
    virtual void editScenario(i32 scenario) = 0;
};

class TCampaignMapWnd : public dialogs::Canvas, public dialogs::CommandTarget {
public:
    explicit TCampaignMapWnd(TCampaignMapWndClient* pClient);

    void initialUpdate();
    void update();
    // The window has another size.
    void OnSize();
    i32 getSelectedScenario() const { return _m_selectedScenario; }
    // The map as it is drawn.
    const Bitmap16Bit& getPicture() const { return *_m_pPicture; }
    // The words for a pixel of the map, "" outside the regions.
    utf8::Text getTip(dialogs::Point pixel) const;
    // Where a pixel of the map lies in the window.
    dialogs::Point getPlace(dialogs::Point pixel) const;

    void onPaint(dialogs::Drawing& drawing) override;

protected:
    void onPointerMoved(dialogs::Point point) override;
    void onButtonDown(dialogs::MouseButton button, u32 modifiers) override;
    void onDoubleClick() override;
    void onWheel(i32 notches, u32 modifiers) override;
    void onScroll(dialogs::Axis axis, dialogs::ScrollStep step, i32 position) override;

    void OnScenarioProperties();

private:
    // A region's images by player color.
    struct TRegionImages {
        TResourcePtr<Bitmap816> m_selected[kNumPlayers];
        TResourcePtr<Bitmap816> m_enabled[kNumPlayers];
        TResourcePtr<Bitmap816> m_conquered[kNumPlayers];
    };

    i32 _getScenario(dialogs::Point pixel) const;
    dialogs::Point _getPointedPixel() const;
    void _scrollTo(dialogs::Axis axis, i32 position);

    TCampaignMapWndClient* _m_pClient;
    i32 _m_selectedScenario;
    TResourcePtr<Bitmap16Bit> _m_pMapImage;
    std::unique_ptr<TRegionImages[]> _m_regionImages;
    std::unique_ptr<Bitmap16Bit> _m_pPicture;
    // Changes with the picture.
    u32 _m_version;
};

#endif
