#ifndef HOMM3_QUICKTOWNWINDOW_H
#define HOMM3_QUICKTOWNWINDOW_H

#include "fixed_ints.h"
#include "window.h"

class town;
class garrison;
class armyGroup;

// The HD edition frames the hero and town quick views: the contents move
// QUICK_VIEW_FRAME_OFFSET pixels right and down into HD_QVBK in the
// owner's colours, and the window takes the frame's size. False, and
// nothing changes, without the HD edition or its picture.
enum { QUICK_VIEW_FRAME_OFFSET = 5, QUICK_VIEW_FRAME_ID = 5000 };
bool FrameQuickView(heroWindow& window, std::vector<widget*>& widgets,
                    i32 player);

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
    void center(i32 new_x, i32 new_y);
    void QuickWindowWait();
    // HD's garrison view shows the seven places in one row.
    void initialize_army_display(const armyGroup& army_group,
                                 TViewLevel view_level, bool oneRow = false);

    // Both town views centre a single silo icon or stack two vertically.
    enum ESiloResourceCount {
        SILO_ONE_RESOURCE = 1,
        SILO_TWO_RESOURCES = 2
    };

    // Sprite and quantity ids alternate for each stack.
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

    enum { NWIDGETS = 25 };
    // HD's garrison picture, garripop.
    enum { GARRISON_VIEW_WIDTH = 292, GARRISON_VIEW_HEIGHT = 124 };
};

#endif
