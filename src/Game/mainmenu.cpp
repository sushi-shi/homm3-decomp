#include "text.h"

// Declared before the header so the friend binds to it.
class message;
static int MainMenuHandler(message& msg);
#include "mainmenu.h"

#include "button.h"
#include "dxplay.h"
#include "exec.h"
#include "gametypewindow.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "remote.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

static TMainMenu* mainMenu;
// Set after the one-time missing-CD notice has been shown. The constructor
// uses it only as the persistent suppression latch; the disk-space check has
// its own static local in MainMenuHandler. Defined with a zero, as is
// g_lobbyLaunchTime behind it.
static bool bShowedMessage = false;
// The lobby-launch timestamp: the constructor stamps it when the game was
// started from a lobby, and MainMenuHandler starts a new game once ten
// seconds have elapsed since then.
static unsigned long g_lobbyLaunchTime = 0;

static const TMainMenuButtonRect g_mainMenuButtonRects[5] = {
    {540,  10, 207, 121},
    {532, 132, 226, 120},
    {524, 251, 239, 106},
    {557, 359, 173, 110},
    {586, 469, 114, 102}
};

TMainMenu::TMainMenu()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    mainMenu = this;
    bShowCDMessage = gbNoCDRom && !bShowedMessage;

    Widgets.reserve(NWIDGETS);
    Widgets.push_back(new button(
        g_mainMenuButtonRects[0].m_x, g_mainMenuButtonRects[0].m_y,
        g_mainMenuButtonRects[0].m_width, g_mainMenuButtonRects[0].m_height,
        NEW_GAME_ID, "mmenung.def", 0, 1, false, 49, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[1].m_x, g_mainMenuButtonRects[1].m_y,
        g_mainMenuButtonRects[1].m_width, g_mainMenuButtonRects[1].m_height,
        LOAD_GAME_ID, "mmenulg.def", 0, 1, false, 38, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[2].m_x, g_mainMenuButtonRects[2].m_y,
        g_mainMenuButtonRects[2].m_width, g_mainMenuButtonRects[2].m_height,
        HIGH_SCORE_ID, "mmenuhs.def", 0, 1, false, 35, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[3].m_x, g_mainMenuButtonRects[3].m_y,
        g_mainMenuButtonRects[3].m_width, g_mainMenuButtonRects[3].m_height,
        CREDITS_ID, "mmenucr.def", 0, 1, false, 46, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[4].m_x, g_mainMenuButtonRects[4].m_y,
        g_mainMenuButtonRects[4].m_width, g_mainMenuButtonRects[4].m_height,
        QUIT_ID, "mmenuqt.def", 0, 1, false, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (g_lobbyLaunched) {
        if (pDPlay && pDPlay->IsHost()) {
            GetWidget(HIGH_SCORE_ID)->hide();
            GetWidget(CREDITS_ID)->hide();
        }
        g_lobbyLaunchTime = GameTime::Get();
    }
}

TMainMenu::~TMainMenu()
{
    mainMenu = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

void TMainMenu::DoModal()
{
    gpSoundManager->StartMP3("MainMenu", 0, true);
    gpWindowManager->DoDialog(this, MainMenuHandler, 0);
}

static int MainMenuHandler(message& msg)
{
    static int lastIMHoverID = -1;
    bool done = false;
    bool updatePlease = false;
    static bool check_disk_space = true;

    if (check_disk_space) {
        if (get_available_disk_space() < 5 * 1024 * 1024) {
            NormalDialog((*GameText)[GENERAL_TEXT_MAIN_MENU_LOW_DISK],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            done = true;
            gpWindowManager->dialogReturn = TMainMenu::QUIT_ID;
        }
        check_disk_space = false;
    }

    if (mainMenu->bShowCDMessage && !done) {
        const char* fill = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];

        mainMenu->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
        if (g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC ||
            g_cdRomErr == CD_ROM_ARMAGEDDONS_BLADE_DISC) {
            const char* drive = g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC
                ? (*GameText)[GENERAL_TEXT_RESTORATION_OF_ERATHIA]
                : (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_WRONG_CD_EDITION_FORMAT],
                drive, fill, fill, fill, fill).c_str(),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_CD_REQUIRED_GENERIC_FORMAT],
                fill, fill, fill, fill).c_str(),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        bShowedMessage = true;
        mainMenu->bShowCDMessage = false;
    }

    PollSound();
    if (gpWindowManager->isWaitingForFadeIn)
        gpWindowManager->FadeScreen(0, 4, false);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if ((msg.codeX == widget::WIDGET_SELECT ||
             msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
            int helpID;
            switch (msg.codeY) {
            case TMainMenu::NEW_GAME_ID:  helpID = 0; break;
            case TMainMenu::LOAD_GAME_ID: helpID = 1; break;
            case TMainMenu::HIGH_SCORE_ID: helpID = 2; break;
            case TMainMenu::CREDITS_ID: helpID = 3; break;
            case TMainMenu::QUIT_ID: helpID = 4; break;
            default: helpID = -1; break;
            }
            if (helpID >= 0 && !g_lobbyLaunched)
                NormalDialog(gMainMenuHelp[helpID].RightClick, 4, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        if (msg.codeY < TMainMenu::NEW_GAME_ID ||
            msg.codeY > TMainMenu::QUIT_ID)
            return 0;

        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == TMainMenu::QUIT_ID) {
                VideoPause();
                if (!g_lobbyLaunched) {
                    NormalDialog((*GameText)[GENERAL_TEXT_QUIT],
                                 2, -1, -1, -1, 0, -1, 0,
                                 -1, 0, -1, 0);
                    VideoResume();
                    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                        done = false;
                        break;
                    }
                }
            }
            done = true;
            gpWindowManager->dialogReturn = msg.codeY;
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = mainMenu->findWidget(msg.mouseX, msg.mouseY);
        const int& hoverRef = hoverID;
        if (hoverRef != lastIMHoverID) {
            updatePlease = true;
            lastIMHoverID = hoverID;
            for (int id = TMainMenu::NEW_GAME_ID;
                 id <= TMainMenu::QUIT_ID; ++id) {
                widget* w = mainMenu->GetWidget(id);
                if (w)
                    w->send_message(widget::WIDGET_CLEAR_STATUS,
                                    widget::WIDGET_HIGHLIGHTED);
            }
            if (hoverID != -1) {
                mainMenu->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || updatePlease) {
        mainMenu->DrawWindow(false, TMainMenu::NEW_GAME_ID,
                               TMainMenu::QUIT_ID);
        gpWindowManager->UpdateScreen(520, 4, 250, 567);
        VideoDrawRects();
    }

    if (!done) {
        if (g_lobbyLaunched) {
            if (GameTime::ElapsedSince(g_lobbyLaunchTime) > 10000) {
                gpWindowManager->dialogReturn = TMainMenu::NEW_GAME_ID;
                done = true;
            }
        }
    }

    if (done) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
