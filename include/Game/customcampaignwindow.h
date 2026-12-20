#ifndef HOMM3_CUSTOMCAMPAIGNWINDOW_H
#define HOMM3_CUSTOMCAMPAIGNWINDOW_H

#include "window.h"

class t_campaign_header;
class slider;
class textWidget;
class type_text_scroller;

// Show the campaign name and scenario count for up to 18 entries.
//
// Evidence: Mac RTTI at vtable data+0x5bd84 names the class. The
// constructor and list updates establish the Windows field offsets.
// Callback spellings and access follow the Chinese SoD jump table.
class t_custom_campaign_window : public CHeroWindowEx {
public:
    enum {
        CAMPAIGN_LIST_ROWS = 18,
        FIRST_NAME_ID = 100,
        FIRST_COUNT_ID = FIRST_NAME_ID + CAMPAIGN_LIST_ROWS,
        LAST_COUNT_ID = FIRST_COUNT_ID + CAMPAIGN_LIST_ROWS - 1
    };
    textWidget* m_nameWidgets[CAMPAIGN_LIST_ROWS];  // +0x50
    textWidget* m_countWidgets[CAMPAIGN_LIST_ROWS];  // +0x98
    textWidget* m_selectedName;  // +0xe0
    type_text_scroller* m_description;  // +0xe4
    slider* m_campaignSlider;  // +0xe8
    int m_firstVisible;  // +0xec
    int m_selectedRow;  // +0xf0
    unsigned long m_lastClickTime;  // +0xf4
    std::vector<t_campaign_header*> m_campaignHeaders;  // +0xf8

    t_custom_campaign_window();
    virtual ~t_custom_campaign_window();

protected:
    virtual int OnWidgetDeselect(int id, bool& exitFlag);
    void read_headers();
    void update_list();
    bool start_campaign();
    static int start_campaign(message& msg);
    static int close_window(message& msg);
    static void slider_change(int state, heroWindow* window);
};
SIZE(t_custom_campaign_window, 0x108);

#endif // HOMM3_CUSTOMCAMPAIGNWINDOW_H
