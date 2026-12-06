#ifndef HOMM3_ADVENTUREOPTIONSWINDOW_H
#define HOMM3_ADVENTUREOPTIONSWINDOW_H

#include "advmgr_popup.h"

class textWidget;

class TAdventureOptionsWindow : public CAdvPopup {
public:
    enum EWidgetIDs {
        VIEW_WORLD_ID = 1,
        VIEW_PUZZLE_ID = 2,
        VIEW_SCENARIO_ID = 3,
        DIG_ID = 4,
        REPLAY_ID = 5,
        ADVENTURE_OPTION_ACCEPT_ID = 0x7802
    };

    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        ROLLOVER_ID = 201
    };

    enum EHotkeys {
        ADVENTURE_OPTION_VIEW_HOTKEY = 47,
        ADVENTURE_OPTION_PUZZLE_HOTKEY = 25,
        ADVENTURE_OPTION_DIG_HOTKEY = 32,
        ADVENTURE_OPTION_INFO_HOTKEY = 23,
        ADVENTURE_OPTION_TURN_HOTKEY = 19,
        ADVENTURE_OPTION_ACCEPT_HOTKEY_1 = 28,
        ADVENTURE_OPTION_ACCEPT_HOTKEY_2 = 1
    };

    TAdventureOptionsWindow();
    virtual ~TAdventureOptionsWindow();
    virtual int WindowHandler(message& msg);

private:
    textWidget* RolloverWidget;
    int convertID2HelpID(int id) const;
};

#endif
