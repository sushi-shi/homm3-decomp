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
    using heroWindow::DoModal;
    void DoModal();

    friend int MainMenuHandler(message& msg);

    bool bShowCDMessage;

private:
    // The menu keeps this slot in its layout and highlights buttons directly.
#if __cplusplus >= 201703L
    [[maybe_unused]]
#endif
    widget* RolloverWidget;
};

// EarlySetup records the CD check result for oldmain and the menu. The
// name follows HoMM2's iCDRomErr.
extern int g_cdRomErr;

#endif
