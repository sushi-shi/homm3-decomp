#ifndef HOMM3_MAINMENU_H
#define HOMM3_MAINMENU_H

#include "window.h"

class message;

struct TMainMenuButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};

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

// SetupCDDrive's result (ECDRomSetupResult).
extern int g_cdRomErr;

#endif
