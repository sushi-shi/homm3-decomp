#ifndef HOMM3_MAINMENU_H
#define HOMM3_MAINMENU_H

#include "window.h"

struct message;

// The front end clears the pending command after taking it from gGameCommand.
#define NO_GAME_COMMAND (-1)

struct TMainMenuButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};
SIZE(TMainMenuButtonRect, 0x8);

// The Windows heroWindow base is eight bytes larger than Dreamcast's.
// The CD flag and rollover pointer move to +0x4c and +0x50.
class TMainMenu : public heroWindow {
public:
    enum EGameCommandIDs {
        NEW_GAME_ID = 101,
        LOAD_GAME_ID,
        HIGH_SCORE_ID,
        CREDITS_ID,
        QUIT_ID,
        SAVE_GAME_ID,
        RESTART_ID,
        MAIN_MENU_ID
    };

    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        TITLE_ID,
        VERSION_ID,
        ROLLOVER_ID
    };

    enum { NWIDGETS = 10 };

    TMainMenu();
    virtual ~TMainMenu();
    void DoModal();

    friend int MainMenuHandler(message& msg);

    bool bShowCDMessage;

private:
    widget* RolloverWidget;
};
SIZE(TMainMenu, 0x54);

// EarlySetup records the CD check result for oldmain and the menu.
// Dreamcast stores it at 0x1cb7e0. The name follows HoMM2's iCDRomErr.
extern int g_cdRomErr;

#endif  /* HOMM3_MAINMENU_H */
