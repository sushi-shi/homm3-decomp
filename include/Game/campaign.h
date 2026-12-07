// campaign.h - the Complete campaign-set chooser owned by campaign.cpp.
#ifndef HOMM3_CAMPAIGN_H
#define HOMM3_CAMPAIGN_H

#include "window.h"

struct message;

// Complete-only campaign-set chooser used by kb.cpp's DoCampaignWindow.
// Retail constructor 0x456ec0 derives heroWindow directly and the caller's
// adjacent stack objects bound the complete object to the 0x4c-byte base;
// 0x457230/0x4574a0 are its destructor and modal wrapper.  No Dreamcast class
// name survives, so the role name remains deliberately conservative.
//
// The owning module is src/Game/campaign.cpp, in the retail link-order gap
// between button and campaignbrief. The module and class names remain
// provisional because this chooser has no Dreamcast counterpart.
// Mac RTTI names this class t_campaign_type_window (type_info of vtable data+0x5bc88); formerly TCampaignSetWindow.
class t_campaign_type_window : public heroWindow {
public:
    // Its modal result selects the TCampaignWindow page passed by each
    // retail arm; the fourth result opens the Complete-only custom chooser.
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

    // DoCampaignWindow's only instance occupies 0x50 bytes of its frame
    // ([ebp-0x60..-0x11]); no retail instruction reads or writes the last
    // four, and no other site sizes the class. Name and type are inferred.
    int m_unused;
};
SIZE(t_campaign_type_window, 0x50);

#endif  // HOMM3_CAMPAIGN_H
