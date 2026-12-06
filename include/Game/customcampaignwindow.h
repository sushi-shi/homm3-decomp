// Complete custom-campaign selection window.
#ifndef HOMM3_CUSTOMCAMPAIGNWINDOW_H
#define HOMM3_CUSTOMCAMPAIGNWINDOW_H

#include "campaignbrief.h"
#include "campaignmusic.h"
#include "customcampaign.h"
#include "window.h"

class slider;
class textWidget;
class type_text_scroller;

class t_custom_campaign_window : public CHeroWindowEx {
public:
    enum {
        CAMPAIGN_LIST_ROWS = 18
    };
    textWidget* m_nameWidgets[CAMPAIGN_LIST_ROWS];
    textWidget* m_countWidgets[CAMPAIGN_LIST_ROWS];
    textWidget* m_selectedName;
    type_text_scroller* m_description;
    slider* m_campaignSlider;
    int m_firstVisible;
    int m_selected;
    unsigned long m_lastClickTime;
    // LoadCampaignList binds insert's const T& straight to its
    // CampaignHeaderStruct* local (address-taken, memory-homed), which a
    // void* element would have copied through a temporary first.
    std::vector<TCampaignBrief::CampaignHeaderStruct*> m_campaignHeaders;

    t_custom_campaign_window();
    virtual ~t_custom_campaign_window();
    virtual int OnWidgetDeselect(int id, bool& exitFlag);
    void loadCampaignList();
    void updateList();
    bool acceptSelection();
};

// Complete's custom-campaign list orders its header pointers through this
// predicate.
class CampaignHeaderPointerLess {
public:
    bool operator()(TCampaignBrief::CampaignHeaderStruct* left,
                    TCampaignBrief::CampaignHeaderStruct* right) const;
};

#endif
