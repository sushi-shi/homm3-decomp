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

static TGameTypeWindow* g_gameTypeWindow;

// Defined ahead of the handler's hover ID.
static const char* NewLoadPic[2] = {
    "newgame.pcx", "loadgame.pcx"
};

static const TGameTypeButtonRect g_gameTypeButtonRects[5] = {
    {545,   4, 209, 123},
    {568, 120, 162, 120},
    {541, 233, 211, 131},
    {545, 358, 205, 108},
    {582, 464, 127, 107}
};

TGameTypeWindow::TGameTypeWindow(bool loadGameMode)
    : heroWindow(0, 0, 800, 600, 0)
{
    g_gameTypeWindow = this;
    gpGame->is_tutorial = false;

    Widgets.reserve(NWIDGETS);
    Widgets.push_back(new bitmapBorder16(
        114, 312, 300, 48, NEW_LOAD_ID,
        NewLoadPic[loadGameMode], 0x800));

    const TGameTypeButtonRect& single = g_gameTypeButtonRects[0];
    const TGameTypeButtonRect& multi = g_gameTypeButtonRects[1];
    const TGameTypeButtonRect& campaign = g_gameTypeButtonRects[2];
    const TGameTypeButtonRect& tutorial = g_gameTypeButtonRects[3];
    const TGameTypeButtonRect& back = g_gameTypeButtonRects[4];

    if (!gbNoCDRom) {
        Widgets.push_back(new button(
            single.m_x, single.m_y, single.m_width, single.m_height, SINGLE_ID,
            "gtsingl.def", 0, 1, false, 31, 2));

        Widgets.push_back(new button(
            campaign.m_x, campaign.m_y, campaign.m_width, campaign.m_height,
            CAMPAIGN_ID, "gtcampn.def", 0, 1, false, 46, 2));

        Widgets.push_back(new button(
            tutorial.m_x, tutorial.m_y, tutorial.m_width, tutorial.m_height,
            TUTORIAL_ID, "gttutor.def", 0, 1, false, 20, 2));
    }

    Widgets.push_back(new button(
        multi.m_x, multi.m_y, multi.m_width, multi.m_height,
        MULTIPLAYER_ID, "gtmulti.def", 0, 1, false, 50, 2));

    Widgets.push_back(new button(
        back.m_x, back.m_y, back.m_width, back.m_height, QUIT_ID,
        "gtback.def", 0, 1, false, 1, 2));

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

TGameTypeWindow::~TGameTypeWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    g_gameTypeWindow = NULL;
}

static int GameTypeWindowHandler(message& msg);

void TGameTypeWindow::DoModal()
{
    gpSoundManager->StartMP3(
        "MainMenu", 0, true);
    gpWindowManager->DoDialog(this, GameTypeWindowHandler, 0);
}

static int GameTypeWindowHandler(message& msg)
{
    static int lastIMHoverID = -1;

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
        if (msg.codeX == widget::WIDGET_DESELECT
            && msg.codeY >= TGameTypeWindow::SINGLE_ID
            && msg.codeY <= TGameTypeWindow::QUIT_ID) {
            gpWindowManager->dialogReturn = msg.codeY;
            exitFlag = true;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = g_gameTypeWindow->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            redraw = true;
            lastIMHoverID = hoverID;

            if (!gbNoCDRom) {
                for (int id = TGameTypeWindow::SINGLE_ID;
                     id <= TGameTypeWindow::QUIT_ID; ++id) {
                    g_gameTypeWindow->GetWidget(id)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
                }
            } else {
                g_gameTypeWindow->GetWidget(
                    TGameTypeWindow::MULTIPLAYER_ID)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
                g_gameTypeWindow->GetWidget(
                    TGameTypeWindow::QUIT_ID)->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
            }

            if (hoverID != -1) {
                g_gameTypeWindow->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || redraw) {
        g_gameTypeWindow->DrawWindow(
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
