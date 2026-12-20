#ifndef HOMM3_CUSTOMCAMPAIGNWINDOW_H
#define HOMM3_CUSTOMCAMPAIGNWINDOW_H

#include "window.h"

class t_campaign_header;
class slider;
class textWidget;
class type_text_scroller;

// Show the campaign name and scenario count for up to 18 entries.
class t_custom_campaign_window : public CHeroWindowEx {
public:
    enum {
        CAMPAIGN_LIST_ROWS = 18,
        FIRST_NAME_ID = 100,
        FIRST_COUNT_ID = FIRST_NAME_ID + CAMPAIGN_LIST_ROWS,
        LAST_COUNT_ID = FIRST_COUNT_ID + CAMPAIGN_LIST_ROWS - 1
    };
    textWidget* m_nameWidgets[CAMPAIGN_LIST_ROWS];
    textWidget* m_countWidgets[CAMPAIGN_LIST_ROWS];
    textWidget* m_selectedName;
    type_text_scroller* m_description;
    slider* m_campaignSlider;
    int m_firstVisible;
    int m_selectedRow;
    unsigned long m_lastClickTime;
    std::vector<t_campaign_header*> m_campaignHeaders;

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

#endif
