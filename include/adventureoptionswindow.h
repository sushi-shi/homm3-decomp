#ifndef HOMM3_ADVENTUREOPTIONSWINDOW_H
#define HOMM3_ADVENTUREOPTIONSWINDOW_H

#include "va.h"

#include "advmgr_popup.h"

class textWidget;

// Dreamcast supplies the sole derived member name and offset (+0x58 on its
// 0x58-byte CAdvPopup). Retail's proven 0x60 base shifts the pointer to +0x60;
// advManager::DoAdventureOptions allocates exactly 0x64 bytes on its stack.
class TAdventureOptionsWindow : public CAdvPopup {
public:
    // Dreamcast CodeView's two id sets: EWidgetIDs (the five option
    // buttons) and EOtherWidgetIDs (background and rollover).
    // ADVENTURE_OPTION_ACCEPT_ID has no Dreamcast member.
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
    virtual int windowHandler(message& msg);

private:
    textWidget* m_rolloverWidget;
    int convertID2HelpID(int id) const;
};
SIZE(TAdventureOptionsWindow, 0x64);

#endif  /* HOMM3_ADVENTUREOPTIONSWINDOW_H */
