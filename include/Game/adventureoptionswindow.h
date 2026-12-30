#ifndef HOMM3_ADVENTUREOPTIONSWINDOW_H
#define HOMM3_ADVENTUREOPTIONSWINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"

class textWidget;

class TAdventureOptionsWindow : public CAdvPopup {
public:
    enum EWidgetIDs {
        VIEW_WORLD_ID = 1,
        VIEW_PUZZLE_ID = 2,
        VIEW_SCENARIO_ID = 3,
        DIG_ID = 4,
        REPLAY_ID = 5
    };

    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        ROLLOVER_ID = 201
    };

    // Rows in gAdventureOptionsHelp. The buttons of the adventure map's
    // taller panel show the same help.
    enum EHelpRow {
        HELP_VIEW_WORLD = 0,
        HELP_VIEW_PUZZLE,
        HELP_VIEW_SCENARIO,
        HELP_DIG,
        HELP_REPLAY
    };

    // The size of AdvOpts.pcx.
    enum { WIDTH = 289, HEIGHT = 387 };
    enum { NWIDGETS = 8 };

    TAdventureOptionsWindow();
    virtual ~TAdventureOptionsWindow();
    virtual i32 WindowHandler(message& msg);

private:
    textWidget* RolloverWidget;
    i32 convertID2HelpID(i32 id) const;
};

// HD's quick menu (a middle click on the map, or F5): a column of
// buttons in a small box framed in the local player's colours, at the
// pointer, or by F5 at the top of the screen. A button closes the menu
// and leaves its id in dialogReturn
// for the adventure manager to act on; a release of the right or middle
// button closes it with NO_ITEM. Switches show their state.
//
//   +----------+
//   | [market] |  20 px margins, 64 x 32 buttons every 34 pixels
//   | [guild ] |
//   | [reach ] |  only on a screen larger than 800 x 600
//   | [grid  ] |
//   | [replay] |  on the player's own turn
//   +----------+
class TQuickMenuWindow : public CAdvPopup {
public:
    enum EItemIDs {
        NO_ITEM = -1,
        MARKETPLACE_ID = 10,
        THIEVES_GUILD_ID = 11,
        SPELL_REACH_ID = 12,
        REPLAY_OWN_TURN_ID = 14,
        MAP_GRID_ID = 15
    };

    TQuickMenuWindow(i32 x, i32 y);
    virtual ~TQuickMenuWindow();
    virtual i32 WindowHandler(message& msg);

private:
    enum {
        WIDTH = 104,
        MARGIN = 20,
        BUTTON_WIDTH = 64,
        BUTTON_HEIGHT = 32,
        BUTTON_STEP = 34,
        // The picture of a switch that is on, after a button's two.
        SWITCH_ON_FRAME = 2,
        // The menu keeps this far from the screen's right and bottom edges.
        CLEAR_RIGHT = 112,
        CLEAR_BOTTOM = 246
    };
    struct TItem {
        i32 id;
        const char* sprite;
        // A switch shows SWITCH_ON_FRAME when on.
        bool on;
    };
    static std::vector<TItem> Items();
    static i32 Height(i32 itemCount);
};

#endif
