#include "va.h"
#include "text.h"

#include "gametypewindow.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

// Source-private in the Dreamcast compiland. Retail's constructor stores the
// active dialog here and its destructor clears it after deleting the widgets.
// Name fits retail's .bss order; no native spelling.
DATA(0x006972d8) static TGameTypeWindow* g_gameTypeDlg;

// Defined ahead of the handler's hover ID: retail's .data has the two background
// names at 0x6780e8 and the hover id behind them at 0x6780f0.
DATA(0x006780e8)
static const char* NewLoadPic[2] = {
    "newgame.pcx", "loadgame.pcx"
};

DATA(0x0063e6b0)
static const TGameTypeButtonRect g_gameTypeButtonRects[5] = {
    {545,   4, 209, 123},
    {568, 120, 162, 120},
    {541, 233, 211, 131},
    {545, 358, 205, 108},
    {582, 464, 127, 107}
};

VA(0x004d54c0, 0x39B)
DC_ADDRESS(0x0c9164, 0x32c)
MAC_ADDRESS(0x0f0fa4, 0x590)
DC_LOC(59, 34)
TGameTypeWindow::TGameTypeWindow(bool loadGameMode)
    : heroWindow(0, 0, 800, 600, 0)
{
    g_gameTypeDlg = this;
    gpGame->is_tutorial = false;

    Widgets.reserve(NWIDGETS);
    int x = 114;
    int y = 312;
    Widgets.push_back(new bitmapBorder16(
        x, y, 300, 48, NEW_LOAD_ID,
        NewLoadPic[loadGameMode], 0x800));

    if (!gbNoCDRom) {
        Widgets.push_back(new button(
            g_gameTypeButtonRects[0].m_x, g_gameTypeButtonRects[0].m_y,
            g_gameTypeButtonRects[0].m_width, g_gameTypeButtonRects[0].m_height,
            SINGLE_ID, "gtsingl.def", 0, 1, false, 31, 2));

        Widgets.push_back(new button(
            g_gameTypeButtonRects[2].m_x, g_gameTypeButtonRects[2].m_y,
            g_gameTypeButtonRects[2].m_width, g_gameTypeButtonRects[2].m_height,
            CAMPAIGN_ID, "gtcampn.def", 0, 1, false, 46, 2));

        Widgets.push_back(new button(
            g_gameTypeButtonRects[3].m_x, g_gameTypeButtonRects[3].m_y,
            g_gameTypeButtonRects[3].m_width, g_gameTypeButtonRects[3].m_height,
            TUTORIAL_ID, "gttutor.def", 0, 1, false, 20, 2));
    }

    Widgets.push_back(new button(
        g_gameTypeButtonRects[1].m_x, g_gameTypeButtonRects[1].m_y,
        g_gameTypeButtonRects[1].m_width, g_gameTypeButtonRects[1].m_height,
        MULTIPLAYER_ID, "gtmulti.def", 0, 1, false, 50, 2));

    Widgets.push_back(new button(
        g_gameTypeButtonRects[4].m_x, g_gameTypeButtonRects[4].m_y,
        g_gameTypeButtonRects[4].m_width, g_gameTypeButtonRects[4].m_height,
        QUIT_ID, "gtback.def", 0, 1, false, 1, 2));

    // FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-14): the `first`
    // guard. Chinese SoD 0x567541 has the plain loop
    // `for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)` and no
    // `first`. Spelled that way the SoD body is exact, but Complete then
    // keeps vector::size() out of line inside reserve() and expands _Destroy
    // (93.71%): Complete's inliner needs one more free call site at or after
    // reserve(), which this guard supplies. The site Complete's source really
    // had is not recovered. English SoD 3.0 (0x4d5340) and 3.2 (0x4d56d0)
    // have this constructor instruction for instruction as Complete has it,
    // so the plain loop built retail's bytes in the developers' build; a
    // single release-evaluated check behind the last push_back measures
    // 96.70%.
    widget** first = Widgets.begin();
    if (first != Widgets.end()) {
        for (widget** it = first; it != Widgets.end(); ++it) {
            if (*it)
                AddWidget(*it, -1);
            else
                MemError();
        }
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

// DC GameTypeWindowHandler is a (static) procedure of this file.
static int GameTypeWindowHandler(message& msg);

VA(0x004d5910, 0x2C)
DC_ADDRESS(0x0c94f8, 0x2c)
MAC_ADDRESS(0x0f15e8, 0x58)
OD_ADDRESS(0x5677d0, 0x3d)
DC_LOC(105, 5)
void TGameTypeWindow::DoModal()
{
    gpSoundManager->StartMP3(
        DATA_COMPGEN(0x00660e08, gameTypeMainMenuMusic, "MainMenu"), 0, true);
    gpWindowManager->DoDialog(this, GameTypeWindowHandler, 0);
}

VA(0x004d5940, 0x220)
DC_ADDRESS(0x0c9524, 0x230)
MAC_ADDRESS(0x0f1640, 0x2c0)
DC_LOC(138, 94)
static int GameTypeWindowHandler(message& msg)
{
    DATA(0x006780f0) static int lastIMHoverID = -1;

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
                NormalDialog(gNewGameHelp[helpIndex].RightClick,
                    NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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

            if (hoverID != -1) {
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

// E:\gamedcs\gametypewindow.cpp:92
// The scalar deleting destructor is represented by VA_COMPGEN above.
