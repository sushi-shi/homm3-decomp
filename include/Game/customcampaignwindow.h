// Complete custom-campaign selection window; the retail source name is provisional.
#ifndef HOMM3_CUSTOMCAMPAIGNWINDOW_H
#define HOMM3_CUSTOMCAMPAIGNWINDOW_H

#include "campaignbrief.h"
#include "window.h"

class slider;
class textWidget;
class type_text_scroller;

// The "Select a Campaign" list (constructor 0x4827b0,
// "CamCust.pcx"). Every field is byte-proven by the constructor's stores
// and the members' reads: the two eighteen-row textWidget arrays at
// +0x50 / +0x98 (ids 100..117 name, 118..135 count - the deselect
// override maps that range back to a row), the selected-name text at
// +0xe0, the description scroller at +0xe4, the slider at +0xe8, the
// scroll origin at +0xec, the selected visible row at +0xf0, the double-click
// timestamp at +0xf4 (GameTime::Get) and the header vector at +0xf8.
// The protected callback names are inferred from the SoD jump table.
// Mac RTTI names this class t_custom_campaign_window (type_info of vtable data+0x5bd84); formerly TCustomCampaignWindow.
class t_custom_campaign_window : public CHeroWindowEx {
public:
    enum {
        CAMPAIGN_LIST_ROWS = 18
    };
    textWidget* m_nameWidgets[CAMPAIGN_LIST_ROWS];  // +0x50
    textWidget* m_countWidgets[CAMPAIGN_LIST_ROWS];  // +0x98
    textWidget* m_selectedName;  // +0xe0
    type_text_scroller* m_description;  // +0xe4
    slider* m_campaignSlider;  // +0xe8
    int m_firstVisible;  // +0xec
    int m_selectedRow;  // +0xf0
    unsigned long m_lastClickTime;  // +0xf4
    // LoadCampaignList binds insert's const T& straight to its
    // CampaignHeaderStruct* local (address-taken, memory-homed), which a
    // void* element would have copied through a temporary first.
    std::vector<TCampaignBrief::CampaignHeaderStruct*> m_campaignHeaders;  // +0xf8

    t_custom_campaign_window();
    virtual ~t_custom_campaign_window();
    virtual int OnWidgetDeselect(int id, bool& exitFlag);
    void loadCampaignList();
    void updateList();
    bool acceptSelection();

protected:
    static int start_campaign(message& msg);
    static int close_window(message& msg);
    static void slider_change(int state, heroWindow* window);
};
SIZE(t_custom_campaign_window, 0x108);

// Complete's custom-campaign list orders its header pointers through this
// predicate. The predicate body is a separate retail helper; this owner
// header carries its one authoritative type shape for the retained STL sort
// specialization in customcampaign.obj.
class CampaignHeaderPointerLess {
public:
    bool operator()(TCampaignBrief::CampaignHeaderStruct* left,
                    TCampaignBrief::CampaignHeaderStruct* right) const;
};

#endif // HOMM3_CUSTOMCAMPAIGNWINDOW_H
