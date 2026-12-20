#include "va.h"
#include "text.h"

// Declare the handler before its friend declaration to keep it local.
struct message;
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

// The HD build names this pointer MainMenu. Dreamcast's mainMenu
// belongs to kb.cpp.
//
// Evidence: the HD Android port exports MainMenu (0x37ed0c) and
// bShowedMessage (0x37ed15) as globals, so neither is static.
DATA(0x00699660) TMainMenu* MainMenu;
// Show the missing-CD notice only once, even if the player reopens
// the menu. The disk space check has its own flag.
DATA(0x00699674) bool bShowedMessage = false;
// A lobby launch starts a new game after ten seconds on this menu.
DATA(0x00699678) static unsigned long g_lobbyLaunchTime = 0;

DATA(0x0063ff28)
static const TMainMenuButtonRect g_mainMenuButtonRects[5] = {
    {540,  10, 207, 121},
    {532, 132, 226, 120},
    {524, 251, 239, 106},
    {557, 359, 173, 110},
    {586, 469, 114, 102}
};

VA(0x004fb2a0, 0x385)
DC_ADDRESS(0x0ea2ec, 0x28c)
MAC_ADDRESS(0x11c674, 0x550)
OD_ADDRESS(0x5a0af0, 0x3b9)
DC_LOC(66, 44)
TMainMenu::TMainMenu()
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    MainMenu = this;
    bShowCDMessage = gbNoCDRom && !bShowedMessage;

    Widgets.reserve(NWIDGETS);
    Widgets.push_back(new button(
        g_mainMenuButtonRects[0].m_x, g_mainMenuButtonRects[0].m_y,
        g_mainMenuButtonRects[0].m_width, g_mainMenuButtonRects[0].m_height,
        NEW_GAME_ID, "mmenung.def", 0, 1, false, KEYCODE_N, widget::BUTTON));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[1].m_x, g_mainMenuButtonRects[1].m_y,
        g_mainMenuButtonRects[1].m_width, g_mainMenuButtonRects[1].m_height,
        LOAD_GAME_ID, "mmenulg.def", 0, 1, false, KEYCODE_L, widget::BUTTON));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[2].m_x, g_mainMenuButtonRects[2].m_y,
        g_mainMenuButtonRects[2].m_width, g_mainMenuButtonRects[2].m_height,
        HIGH_SCORE_ID, "mmenuhs.def", 0, 1, false, KEYCODE_H, widget::BUTTON));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[3].m_x, g_mainMenuButtonRects[3].m_y,
        g_mainMenuButtonRects[3].m_width, g_mainMenuButtonRects[3].m_height,
        CREDITS_ID, "mmenucr.def", 0, 1, false, KEYCODE_C, widget::BUTTON));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[4].m_x, g_mainMenuButtonRects[4].m_y,
        g_mainMenuButtonRects[4].m_width, g_mainMenuButtonRects[4].m_height,
        QUIT_ID, "mmenuqt.def", 0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));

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

VA_COMPGEN(0x004fb630, 0x21, SCALAR_DELETING_DTOR, TMainMenu)

VA(0x004fb660, 0x75)
DC_ADDRESS(0x0ea578, 0x72)
MAC_ADDRESS(0x11cbc4, 0xb4)
OD_ADDRESS(0x5a0ff0, 0xb2)
DC_LOC(113, 7)
TMainMenu::~TMainMenu()
{
    MainMenu = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

VA(0x004fb6e0, 0x2C)
DC_ADDRESS(0x0ea5ec, 0x2c)
MAC_ADDRESS(0x11cc78, 0x58)
DC_LOC(122, 4)
void TMainMenu::DoModal()
{
    gpSoundManager->StartMP3("MainMenu", 0, true);
    gpWindowManager->DoDialog(this, MainMenuHandler, 0);
}

// Use the specific CD warning for either older edition.
// Only the Windows version formats the generic message.
//
// FLAGGED FOR CLEANUP (accepted for 100%): hoverRef lets VC6 share
// one stack slot between the CD messages. Chinese SoD 3.1 compares
// hoverID directly at 0x5a1501. English SoD and Complete share
// the slot. The original source of that difference is still unknown.
// See docs/vc6/regalloc.md for the direct comparison and alternatives.
VA(0x004fb710, 0x484)
DC_ADDRESS(0x0ea618, 0x398)
MAC_ADDRESS(0x11ccd0, 0x574)
DC_LOC(135, 165)
static int MainMenuHandler(message& msg)
{
    DATA(0x0067fa60) static int lastIMHoverID = -1;
    bool done = false;
    bool updatePlease = false;
    DATA(0x0067fa64) static bool check_disk_space = true;

    if (check_disk_space) {
        if (get_available_disk_space() < 5 * 1024 * 1024) {
            NormalDialog((*GameText)[GENERAL_TEXT_MAIN_MENU_LOW_DISK],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            gpWindowManager->dialogReturn = TMainMenu::QUIT_ID;
            done = true;
        }
        check_disk_space = false;
    }

    if (MainMenu->bShowCDMessage && !done) {
        const char* requiredEdition = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];

        MainMenu->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
        if (g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC ||
            g_cdRomErr == CD_ROM_ARMAGEDDONS_BLADE_DISC) {
            const char* discEdition = g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC
                ? (*GameText)[GENERAL_TEXT_RESTORATION_OF_ERATHIA]
                : (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_WRONG_CD_EDITION_FORMAT],
                discEdition, requiredEdition, requiredEdition,
                requiredEdition, requiredEdition).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
#if defined(HOMM3_TARGET_MAC)
            NormalDialog(
                (*GameText)[GENERAL_TEXT_CD_REQUIRED_GENERIC_FORMAT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
#else
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_CD_REQUIRED_GENERIC_FORMAT],
                requiredEdition, requiredEdition,
                requiredEdition, requiredEdition).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
#endif
        }
        bShowedMessage = true;
        MainMenu->bShowCDMessage = false;
    }

    PollSound();
    if (gpWindowManager->isWaitingForFadeIn)
        gpWindowManager->FadeScreen(0, 4, false);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT ||
            msg.codeX == widget::WIDGET_RIGHT_SELECT) {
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
                NormalDialog(gMainMenuHelp[helpID].RightClick, NORMAL_DIALOG_POPUP, -1, -1,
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
                    NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT],
                                 NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                                 -1, 0, -1, 0);
                    VideoResume();
                    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                        done = false;
                        break;
                    }
                }
            }
            gpWindowManager->dialogReturn = msg.codeY;
            done = true;
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = MainMenu->findWidget(msg.mouseX, msg.mouseY);
        const int& hoverRef = hoverID;
        if (hoverRef != lastIMHoverID) {
            updatePlease = true;
            lastIMHoverID = hoverID;
            for (int id = TMainMenu::NEW_GAME_ID;
                 id <= TMainMenu::QUIT_ID; ++id) {
                widget* w = MainMenu->GetWidget(id);
                if (w)
                    w->send_message(widget::WIDGET_CLEAR_STATUS,
                                    widget::WIDGET_HIGHLIGHTED);
            }
            if (hoverID != -1) {
                MainMenu->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || updatePlease) {
        MainMenu->DrawWindow(false, TMainMenu::NEW_GAME_ID,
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
