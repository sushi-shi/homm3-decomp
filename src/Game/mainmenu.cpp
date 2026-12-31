#include "era.h"
#include "era_display.h"
#include "era_menu_list.h"
#include "era_turns.h"
#include "text.h"

// Declare the handler before its friend declaration to keep it local.
struct message;
static i32 MainMenuHandler(message& msg);
#include "mainmenu.h"

#include "button.h"
#include "exec.h"
#include "gametypewindow.h"
#include "hdoptions.h"
#include "systemoptionswindow.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"
#include "canvas.h"
#include "screengeometry.h"

TMainMenu* MainMenu;

static const TMainMenuButtonRect g_mainMenuButtonRects[5] = {
    {540,  10, 207, 121},
    {532, 132, 226, 120},
    {524, 251, 239, 106},
    {557, 359, 173, 110},
    {586, 469, 114, 102}
};

TMainMenu::TMainMenu()
    : heroWindow(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                 SCREEN_BACKDROP)
{
    MainMenu = this;

    Widgets.reserve(NWIDGETS);
    Widgets.push_back(new button(
        g_mainMenuButtonRects[0].m_x, g_mainMenuButtonRects[0].m_y,
        g_mainMenuButtonRects[0].m_width, g_mainMenuButtonRects[0].m_height,
        NEW_GAME_ID, "mmenung.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_N));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[1].m_x, g_mainMenuButtonRects[1].m_y,
        g_mainMenuButtonRects[1].m_width, g_mainMenuButtonRects[1].m_height,
        LOAD_GAME_ID, "mmenulg.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_L));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[2].m_x, g_mainMenuButtonRects[2].m_y,
        g_mainMenuButtonRects[2].m_width, g_mainMenuButtonRects[2].m_height,
        HIGH_SCORE_ID, "mmenuhs.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_H));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[3].m_x, g_mainMenuButtonRects[3].m_y,
        g_mainMenuButtonRects[3].m_width, g_mainMenuButtonRects[3].m_height,
        CREDITS_ID, "mmenucr.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_C));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[4].m_x, g_mainMenuButtonRects[4].m_y,
        g_mainMenuButtonRects[4].m_width, g_mainMenuButtonRects[4].m_height,
        QUIT_ID, "mmenuqt.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    const i32 menuButtons = MENU_QUIT - MENU_NEW_GAME + 1;
    for (i32 i = 0; i < menuButtons; ++i)
        PlaceMenuItem(Widgets[i], EMenuItem(MENU_NEW_GAME + i));
    Era::addMenuList(this, Era::MainMenuPlace);
}

TMainMenu::~TMainMenu()
{
    Era::dropMenuList(this);
    MainMenu = NULL;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

void TMainMenu::DoModal()
{
    gpSoundManager->StartMP3("MainMenu");
    g_menuMusic = Era::installed();
    gpWindowManager->DoDialog(this, MainMenuHandler);
    g_menuMusic = false;
}

static i32 MainMenuHandler(message& msg)
{
    static i32 lastIMHoverID = NO_WIDGET_ID;
    bool done = false;
    bool updatePlease = false;
    static bool check_disk_space = true;
    static bool firstMenu = true;

    OpenHDSystemOptions(msg);

    if (check_disk_space) {
        // AfterWoG skips the old 5 MiB startup check (0x4FBDDB).
        if (!Era::installed() && get_available_disk_space() < 5 * 1024 * 1024) {
            NormalDialog((*GameText)[GENERAL_TEXT_MAIN_MENU_LOW_DISK],
                         NORMAL_DIALOG_DEFAULT);
            gpWindowManager->dialogReturn = TMainMenu::QUIT_ID;
            done = true;
        }
        check_disk_space = false;
    }

    PollSound();
    if (gpWindowManager->isWaitingForFadeIn)
        gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);

    // BattleQueue checks the resolution at startup, before it reads the user's
    // checkbox. The small-screen warning runs once, over the first menu. HD's
    // queue has room on every screen and takes the place of the bar.
    if (firstMenu) {
        firstMenu = false;
        if (!gHDOptions.active && !Era::roomForPanels() && Era::queueInstalled())
            NormalDialog("ERA.BattleQueue requires a minimum resolution of\n"
                         "1076x630\nin order to work.", NORMAL_DIALOG_DEFAULT);
    }

    Era::menuListInput(msg);
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT ||
            msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            i32 helpID;
            switch (msg.codeY) {
            case TMainMenu::NEW_GAME_ID:  helpID = 0; break;
            case TMainMenu::LOAD_GAME_ID: helpID = 1; break;
            case TMainMenu::HIGH_SCORE_ID: helpID = 2; break;
            case TMainMenu::CREDITS_ID: helpID = 3; break;
            case TMainMenu::QUIT_ID: helpID = 4; break;
            default: helpID = -1; break;
            }
            if (helpID >= 0)
                NormalDialog(gMainMenuHelp[helpID].RightClick, NORMAL_DIALOG_POPUP);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        if (msg.codeY < TMainMenu::NEW_GAME_ID ||
            msg.codeY > TMainMenu::QUIT_ID)
            return 0;

        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == TMainMenu::QUIT_ID) {
                VideoPause();
                NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT], NORMAL_DIALOG_YESNO);
                VideoResume();
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                    done = false;
                    break;
                }
            }
            gpWindowManager->dialogReturn = msg.codeY;
            done = true;
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        i32 hoverID = MainMenu->findWidget(msg.mouseX, msg.mouseY);
        const i32& hoverRef = hoverID;
        if (hoverRef != lastIMHoverID) {
            updatePlease = true;
            lastIMHoverID = hoverID;
            for (i32 id = TMainMenu::NEW_GAME_ID;
                 id <= TMainMenu::QUIT_ID; ++id) {
                widget* w = MainMenu->GetWidget(id);
                if (w)
                    w->send_message(widget::WIDGET_CLEAR_STATUS,
                                    widget::WIDGET_HIGHLIGHTED);
            }
            if (hoverID != NO_WIDGET_ID) {
                MainMenu->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || updatePlease) {
        MainMenu->DrawWindow(false, TMainMenu::NEW_GAME_ID,
                               TMainMenu::QUIT_ID);
        // The high-resolution layout refreshes the whole right-hand column of
        // the menu. The buttons of a language can be larger than the English
        // ones.
        if (gScreen.highResolutionLayout)
            UpdateMenuColumn();
        else
            MainMenu->ShowWidgets(TMainMenu::NEW_GAME_ID, TMainMenu::QUIT_ID);
        VideoDrawRects();
    }

    if (done) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
