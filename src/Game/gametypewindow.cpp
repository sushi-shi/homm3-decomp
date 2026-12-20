#include "va.h"
#include "text.h"

#include "gametypewindow.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

// The modal handler uses this pointer to find the active window.
//
// Evidence: The file-local name is inferred and fits .bss order.
DATA(0x006972d8) static TGameTypeWindow* g_gameTypeDlg;

DATA(0x006780e8)
char* NewLoadPic[2] = {
    "newgame.pcx", "loadgame.pcx"
};

// The right-hand buttons follow screen order here. Their help entries
// follow widget ID order, with Campaign ahead of Multiplayer.
//
//                  widget ID   y (pixels)
//   +-----------+
//   | Single    |     100           4
//   | Multi     |     102         120
//   | Campaign  |     101         233
//   | Tutorial  |     103         358
//   | Back      |     104         464
//   +-----------+
//
// Evidence: Mac 0xf0fb0 loads five independent addresses. The main
// menu at 0x11c674 uses an array instead. The names are inferred.
DATA(0x0063e6b0) static const TGameTypeButtonRect g_singlePlayerRect = { 545, 4, 209, 123 };
DATA(0x0063e6b8) static const TGameTypeButtonRect g_multiplayerRect = { 568, 120, 162, 120 };
DATA(0x0063e6c0) static const TGameTypeButtonRect g_campaignRect = { 541, 233, 211, 131 };
DATA(0x0063e6c8) static const TGameTypeButtonRect g_tutorialRect = { 545, 358, 205, 108 };
DATA(0x0063e6d0) static const TGameTypeButtonRect g_backRect = { 582, 464, 127, 107 };

// Evidence: SoD 0x567541, Dreamcast 0xc9416 and Mac 0xf14dc start
// the widget loop directly. An array here changes VC6 inlining in
// reserve and _Destroy.
VA(0x004d54c0, 0x39B)
DC_ADDRESS(0x0c9164, 0x32c)
MAC_ADDRESS(0x0f0fa4, 0x590)
DC_LOC(59, 34)
TGameTypeWindow::TGameTypeWindow(bool loadGameMode)
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    g_gameTypeDlg = this;
    gpGame->is_tutorial = false;

    Widgets.reserve(NWIDGETS);
    int x = 114;
    int y = 312;
    Widgets.push_back(new bitmapBorder16(
        x, y, 300, 48, NEW_LOAD_ID,
        NewLoadPic[loadGameMode], widget::BITMAP_BORDER));

    if (!gbNoCDRom) {
        Widgets.push_back(new button(
            g_singlePlayerRect.m_x, g_singlePlayerRect.m_y,
            g_singlePlayerRect.m_width, g_singlePlayerRect.m_height,
            SINGLE_ID, "gtsingl.def", button::eButtonNormal, button::eButtonSelected,
            false, KEYCODE_S));

        Widgets.push_back(new button(
            g_campaignRect.m_x, g_campaignRect.m_y,
            g_campaignRect.m_width, g_campaignRect.m_height,
            CAMPAIGN_ID, "gtcampn.def", button::eButtonNormal, button::eButtonSelected,
            false, KEYCODE_C));

        Widgets.push_back(new button(
            g_tutorialRect.m_x, g_tutorialRect.m_y,
            g_tutorialRect.m_width, g_tutorialRect.m_height,
            TUTORIAL_ID, "gttutor.def", button::eButtonNormal, button::eButtonSelected,
            false, KEYCODE_T));
    }

    Widgets.push_back(new button(
        g_multiplayerRect.m_x, g_multiplayerRect.m_y,
        g_multiplayerRect.m_width, g_multiplayerRect.m_height,
        MULTIPLAYER_ID, "gtmulti.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_M));

    Widgets.push_back(new button(
        g_backRect.m_x, g_backRect.m_y,
        g_backRect.m_width, g_backRect.m_height,
        QUIT_ID, "gtback.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_ESCAPE));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

VA_COMPGEN(0x004d5860, 0x21, SCALAR_DELETING_DTOR, TGameTypeWindow)

VA(0x004d5890, 0x75)
DC_ADDRESS(0x0c9490, 0x68)
MAC_ADDRESS(0x0f1534, 0xb4)
DC_LOC(96, 6)
TGameTypeWindow::~TGameTypeWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
    g_gameTypeDlg = NULL;
}

static int GameTypeWindowHandler(message& msg);

VA(0x004d5910, 0x2C)
DC_ADDRESS(0x0c94f8, 0x2c)
MAC_ADDRESS(0x0f15e8, 0x58)
OD_ADDRESS(0x5677d0, 0x3d)
DC_LOC(105, 5)
void TGameTypeWindow::DoModal()
{
    gpSoundManager->StartMP3(
        DATA_COMPGEN(0x00660e08, gameTypeMainMenuMusic, "MainMenu"));
    gpWindowManager->DoDialog(this, GameTypeWindowHandler);
}

VA(0x004d5940, 0x220)
DC_ADDRESS(0x0c9524, 0x230)
MAC_ADDRESS(0x0f1640, 0x2c0)
DC_LOC(138, 94)
static int GameTypeWindowHandler(message& msg)
{
    DATA(0x006780f0) static int lastIMHoverID = NO_WIDGET_ID;

    bool exitFlag = false;
    bool redraw = false;

    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int helpIndex;
            switch (msg.codeY) {
            case TGameTypeWindow::SINGLE_ID:
                helpIndex = 0;
                break;
            case TGameTypeWindow::CAMPAIGN_ID:
                helpIndex = 1;
                break;
            case TGameTypeWindow::MULTIPLAYER_ID:
                helpIndex = 2;
                break;
            case TGameTypeWindow::TUTORIAL_ID:
                helpIndex = 3;
                break;
            case TGameTypeWindow::QUIT_ID:
                helpIndex = 4;
                break;
            default:
                helpIndex = -1;
                break;
            }
            if (helpIndex >= 0)
                NormalDialog(gNewGameHelp[helpIndex].RightClick, NORMAL_DIALOG_POPUP);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        if (msg.codeX == widget::WIDGET_DESELECT) {
            switch (msg.codeY) {
            case TGameTypeWindow::SINGLE_ID:
            case TGameTypeWindow::CAMPAIGN_ID:
            case TGameTypeWindow::MULTIPLAYER_ID:
            case TGameTypeWindow::TUTORIAL_ID:
            case TGameTypeWindow::QUIT_ID:
                gpWindowManager->dialogReturn = msg.codeY;
                exitFlag = true;
                break;
            }
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = g_gameTypeDlg->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            redraw = true;
            lastIMHoverID = hoverID;

            if (!gbNoCDRom) {
                for (int id = TGameTypeWindow::SINGLE_ID;
                     id <= TGameTypeWindow::QUIT_ID; ++id) {
                    g_gameTypeDlg->GetWidget(id)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
                }
            } else {
                g_gameTypeDlg->GetWidget(
                    TGameTypeWindow::MULTIPLAYER_ID)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
                g_gameTypeDlg->GetWidget(
                    TGameTypeWindow::QUIT_ID)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
            }

            if (hoverID != NO_WIDGET_ID) {
                g_gameTypeDlg->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || redraw) {
        g_gameTypeDlg->DrawWindow(
            false, TGameTypeWindow::SINGLE_ID,
            TGameTypeWindow::NEW_LOAD_ID);
        gpWindowManager->UpdateScreen(526, 7, 250, 560);
        gpWindowManager->UpdateScreen(114, 312, 300, 48);
        VideoDrawRects();
    }

    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
