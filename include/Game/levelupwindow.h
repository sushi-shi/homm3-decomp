#ifndef HOMM3_LEVELUPWINDOW_H
#define HOMM3_LEVELUPWINDOW_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "era_levels.h"

class hero;
struct message;

// Each offer is the frame for the next mastery in secskill.def.
#define NO_SKILL_CHOICE (-1)

class TLevelUpWindow : public CAdvPopup {
public:
    TLevelUpWindow(hero* thisHero, i32 gained_skill, const char* lesson,
                   i32 first_choice = NO_SKILL_CHOICE,
                   i32 second_choice = NO_SKILL_CHOICE);
    virtual ~TLevelUpWindow();
    virtual i32 WindowHandler(message& msg);

    i32 left_skill;
    i32 right_skill;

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
    // The hero screen from the portrait (HD edition).
    void ShowHero(bool quickView);

    i32 Selected;
    hero* m_hero;
    Era::LevelClicks m_clicks;

    enum { NWIDGETS = 25 };
};

#endif
