#ifndef HOMM3_LEVELUPWINDOW_H
#define HOMM3_LEVELUPWINDOW_H

#include "advmgr_popup.h"

class hero;
struct message;

// Each offer is the frame for the next mastery in secskill.def.
#define NO_SKILL_CHOICE (-1)

class TLevelUpWindow : public CAdvPopup {
public:
    TLevelUpWindow(hero* thisHero, int gained_skill,
                   int first_choice = NO_SKILL_CHOICE,
                   int second_choice = NO_SKILL_CHOICE);
    virtual ~TLevelUpWindow();
    virtual int WindowHandler(message& msg); // slot 9

    int left_skill;   // +0x60
    int right_skill;  // +0x64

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

private:
    int Selected;     // +0x68

    enum { NWIDGETS = 25 };
};
SIZE(TLevelUpWindow, 0x6c);

#endif  /* HOMM3_LEVELUPWINDOW_H */
