#ifndef HOMM3_LEVELUPWINDOW_H
#define HOMM3_LEVELUPWINDOW_H

#include "advmgr_popup.h"

class hero;
class message;

class TLevelUpWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 2000,
        PORTRAIT_ID,
        TEXT1_ID,
        TEXT2_ID,
        TEXT3_ID,
        TEXT4_ID,
        TEXT5_ID,
        TEXT6_ID,
        TEXT7_ID,
        PRISKILL_ID,
        SKILLICON_1_ID,
        SKILLICON_2_ID,
        SKILLBORDER_1_ID,
        SKILLBORDER_2_ID
    };
    enum ERetailDialogIDs {
        LEVELUP_ACCEPT_ID = 0x7802
    };

    TLevelUpWindow(hero* thisHero, int gained_skill,
                   int first_choice, int second_choice);
    virtual ~TLevelUpWindow();
    virtual int WindowHandler(message& msg);

    int left_skill;
    int right_skill;

private:
    int Selected;
};

#endif
