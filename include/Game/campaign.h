#ifndef HOMM3_CAMPAIGN_H
#define HOMM3_CAMPAIGN_H

#include "fixed_ints.h"
#include "window.h"

struct message;

// DoCampaignWindow creates the campaign-set chooser on the stack.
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
    virtual i32 handle_message(message& msg);
    using heroWindow::DoModal;
    void DoModal();

    // DoCampaignWindow leaves four unused bytes after the base. The
    // game type menu has a rollover pointer here, but this window has
    // no known access to the field. Its type is uncertain.
    i32 m_unused;

private:
    static i32 select_shadow(message& msg);
    static i32 select_armageddon(message& msg);
    static i32 select_custom(message& msg);
    static i32 select_exit(message& msg);
    static i32 select_restoration(message& msg);
};

#endif
