#ifndef HOMM3_QUICKTOWNWINDOW_H
#define HOMM3_QUICKTOWNWINDOW_H

#include "window.h"

class town;
class garrison;
class armyGroup;

// The garrison constructor's quick-view label is gQuickViewText[GARRISON]
// (text.h; retail .bss 0x6a7a70), owned by the text-loading TU.

// Both retail constructors initialize heroWindow directly, install vtable
// 0x6406f4, and touch no storage beyond heroWindow's proven 0x4c-byte extent.
class TQuickTownWindow : public heroWindow {
public:
    enum TViewLevel {
        ViewNone = 0,
        ViewArmyTypes = 1,
        ViewArmySizes = 2,
        ViewAll = 3
    };

    TQuickTownWindow(const town* thisTown, TViewLevel view_level);
    TQuickTownWindow(const garrison* this_garrison, TViewLevel view_level);
    virtual ~TQuickTownWindow();
    void center(long new_x, long new_y);
    void QuickWindowWait();
    void initialize_army_display(const armyGroup& army_group,
                                 TViewLevel view_level);

    // Dreamcast EWidgetIDs (0x1c66). initialize_army_display walks
    // the interleaved sprite and quantity IDs from ARMY_1_SPRITE_ID.
    enum EWidgetIDs {
        BACKGROUND_ID = 2000,
        PORTRAIT_ID = 2001,
        NAME_ID = 2002,
        HALL_LEVEL_ID = 2003,
        CASTLE_LEVEL_ID = 2004,
        TYPE_LEVEL_NAME_ID = 2005,
        GOLD_PER_DAY_ID = 2006,
        RESOURCE_BONUS_ID = 2007,
        GARRISON_HERO_ID = 2008,
        ARMY_1_SPRITE_ID = 2009,
        ARMY_1_QUANTITY_ID = 2010,
        ARMY_2_SPRITE_ID = 2011,
        ARMY_2_QUANTITY_ID = 2012,
        ARMY_3_SPRITE_ID = 2013,
        ARMY_3_QUANTITY_ID = 2014,
        ARMY_4_SPRITE_ID = 2015,
        ARMY_4_QUANTITY_ID = 2016,
        ARMY_5_SPRITE_ID = 2017,
        ARMY_5_QUANTITY_ID = 2018,
        ARMY_6_SPRITE_ID = 2019,
        ARMY_6_QUANTITY_ID = 2020,
        ARMY_7_SPRITE_ID = 2021,
        ARMY_7_QUANTITY_ID = 2022
    };

    enum {
        NWIDGETS = 25,
        SINGLE_RESOURCE_BONUS = 1,
        DOUBLE_RESOURCE_BONUS = 2
    };
};
SIZE(TQuickTownWindow, 0x4c);

#endif  /* HOMM3_QUICKTOWNWINDOW_H */
