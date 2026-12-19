#ifndef HOMM3_CAMPAIGN_H
#define HOMM3_CAMPAIGN_H

#include "window.h"

struct message;

// DoCampaignWindow creates the campaign-set chooser on the stack.
// Mac RTTI names the class. The five callback names together fit the
// Chinese SoD incremental jumps.
class t_campaign_type_window : public heroWindow {
public:
    // The first three results open a campaign page. The fourth opens
    // the custom campaign chooser.
    enum ECampaignSetResults {
        CAMPAIGN_SET_SOD_ID = 0,
        CAMPAIGN_SET_AB_ID = 1,
        CAMPAIGN_SET_ROE_ID = 2,
        CUSTOM_CAMPAIGN_ID = 3
    };
    // Only a Complete installation shows the Armageddon's Blade plate.
    // Omitting it moves each following plate down one ID.
    enum EWidgetIDs {
        SOD_PLATE_ID = 100,
        LAST_PLATE_ID = 103,
        LAST_PLATE_WITH_AB_ID = 104
    };
    t_campaign_type_window();
    virtual ~t_campaign_type_window();
    virtual int handle_message(message& msg);
    void DoModal();

    // DoCampaignWindow leaves four unused bytes after the base. The
    // game type menu has a rollover pointer here, but this window has
    // no known access to the field. Its type is uncertain.
    int m_unused;

private:
    static int select_shadow(message& msg);
    static int select_armageddon(message& msg);
    static int select_custom(message& msg);
    static int select_exit(message& msg);
    static int select_restoration(message& msg);
};
SIZE(t_campaign_type_window, 0x50);

#endif  // HOMM3_CAMPAIGN_H
