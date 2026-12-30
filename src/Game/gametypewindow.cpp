#include "text.h"

#include "gametypewindow.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "systemoptionswindow.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"
#include "canvas.h"
#include "screengeometry.h"

// The modal handler uses this pointer to find the active window.
static TGameTypeWindow* g_gameTypeDlg;

const char* const NewLoadPic[2] = {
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
static const TGameTypeButtonRect g_singlePlayerRect = { 545, 4, 209, 123 };
static const TGameTypeButtonRect g_multiplayerRect = { 568, 120, 162, 120 };
static const TGameTypeButtonRect g_campaignRect = { 541, 233, 211, 131 };
static const TGameTypeButtonRect g_tutorialRect = { 545, 358, 205, 108 };
static const TGameTypeButtonRect g_backRect = { 582, 464, 127, 107 };

TGameTypeWindow::TGameTypeWindow(bool loadGameMode)
    : heroWindow(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                 SCREEN_BACKDROP)
{
    g_gameTypeDlg = this;
    gpGame->is_tutorial = false;

    Widgets.reserve(NWIDGETS);
    i32 x = 114;
    i32 y = 312;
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

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    // Without the disc only two of the buttons are there.
    PlaceMenuItem(GetWidget(SINGLE_ID), MENU_SINGLE_PLAYER);
    PlaceMenuItem(GetWidget(MULTIPLAYER_ID), MENU_MULTIPLAYER);
    PlaceMenuItem(GetWidget(CAMPAIGN_ID), MENU_CAMPAIGN);
    PlaceMenuItem(GetWidget(TUTORIAL_ID), MENU_TUTORIAL);
    PlaceMenuItem(GetWidget(QUIT_ID), MENU_BACK);
    PlaceMenuItem(GetWidget(NEW_LOAD_ID), MENU_NEW_LOAD_SIGN);
}

TGameTypeWindow::~TGameTypeWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
    g_gameTypeDlg = NULL;
}

static i32 GameTypeWindowHandler(message& msg);

void TGameTypeWindow::DoModal()
{
    gpSoundManager->StartMP3(
        "MainMenu");
    gpWindowManager->DoDialog(this, GameTypeWindowHandler);
}

static i32 GameTypeWindowHandler(message& msg)
{
    static i32 lastIMHoverID = NO_WIDGET_ID;

    bool exitFlag = false;
    bool redraw = false;

    PollSound();
    OpenHDSystemOptions(msg);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            i32 helpIndex;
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
        i32 hoverID = g_gameTypeDlg->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            redraw = true;
            lastIMHoverID = hoverID;

            if (!gbNoCDRom) {
                for (i32 id = TGameTypeWindow::SINGLE_ID;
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
        // The high-resolution layout refreshes the whole right-hand
        // column of the menu.
        if (gScreen.highResolutionLayout)
            UpdateCanvas(480, 0, 320, 600);
        else
            UpdateCanvas(526, 7, 250, 560);
        const widget* sign = g_gameTypeDlg->GetWidget(TGameTypeWindow::NEW_LOAD_ID);
        UpdateCanvas(sign->x, sign->y, sign->width, sign->height);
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
