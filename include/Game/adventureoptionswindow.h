#ifndef HOMM3_ADVENTUREOPTIONSWINDOW_H
#define HOMM3_ADVENTUREOPTIONSWINDOW_H

#include "va.h"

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

    enum { NWIDGETS = 8 };

    TAdventureOptionsWindow();
    virtual ~TAdventureOptionsWindow();
    virtual int WindowHandler(message& msg);

private:
    textWidget* RolloverWidget;
    int convertID2HelpID(int id) const;
};
SIZE(TAdventureOptionsWindow, 0x64);

#endif  /* HOMM3_ADVENTUREOPTIONSWINDOW_H */
