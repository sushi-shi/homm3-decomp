// campaign.h - the Complete campaign-set chooser owned by campaign.cpp.
#ifndef HOMM3_CAMPAIGN_H
#define HOMM3_CAMPAIGN_H

#include "window.h"

class message;

// The owning module is src/Game/campaign.cpp.
class t_campaign_type_window : public heroWindow {
public:
    enum ECampaignSetResults {
        CAMPAIGN_SET_SOD_ID = 0,
        CAMPAIGN_SET_AB_ID = 1,
        CAMPAIGN_SET_ROE_ID = 2,
        CUSTOM_CAMPAIGN_ID = 3
    };
    // The five plate widgets, in construction order.  The Armageddon's
    // Blade plate is built only in video-game-state 3, so every id after
    // it shifts down by one when that state is not held - which is what
    // the handler's `g_installedGameContext == 3 ? 104 : 103` high bound
    // spells.
    enum EWidgetIDs {
        SOD_PLATE_ID = 100,
        LAST_PLATE_ID = 103,
        LAST_PLATE_WITH_AB_ID = 104
    };
    t_campaign_type_window();
    virtual ~t_campaign_type_window();
    virtual int handle_message(message& msg);
    void doModal();

    // DoCampaignWindow's only instance occupies 0x50 bytes of its frame.
    int m_unused;
};

#endif
