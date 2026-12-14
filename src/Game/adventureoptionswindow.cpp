#include "va.h"

#include "adventureoptionswindow.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// DC public gAdventureOptionsHelp; retail consumers prove seven THelpText
// rows at 0x6a6530 (the sixth row is unused by this dialog's ID mapping).
// Do not conflate it with Dreamcast's separate gAdventureWindowHelp table.

VA(0x004051d0, 0x4AA)
DC_ADDRESS(0x004cf4, 0x458)
MAC_ADDRESS(0x005054, 0x828)
DC_LOC(40, 62)
TAdventureOptionsWindow::TAdventureOptionsWindow()
    : CAdvPopup(255, 106, 289, 387,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(8);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 289, 387, BACKGROUND_ID,
        "AdvOpts.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    button* action = new button(
        25, 24, 49, 51, VIEW_WORLD_ID,
        "AdvView.def", 0, 1, false, 0, 2);
    action->set_hotkey(ADVENTURE_OPTION_VIEW_HOTKEY);
    Widgets.push_back(action);

    action = new button(
        25, 82, 49, 51, VIEW_PUZZLE_ID,
        "AdvPuz.def", 0, 1, false, 0, 2);
    action->set_hotkey(ADVENTURE_OPTION_PUZZLE_HOTKEY);
    Widgets.push_back(action);

    action = new button(
        25, 140, 49, 51, DIG_ID,
        "AdvDig.def", 0, 1, false, 0, 2);
    action->set_hotkey(ADVENTURE_OPTION_DIG_HOTKEY);
    Widgets.push_back(action);

    action = new button(
        25, 198, 49, 51, VIEW_SCENARIO_ID,
        "AdvInfo.def", 0, 1, false, 0, 2);
    action->set_hotkey(ADVENTURE_OPTION_INFO_HOTKEY);
    Widgets.push_back(action);

    button* turn = new button(
        25, 256, 49, 51, REPLAY_ID,
        "AdvTurn.def", 0, 1, false, 0, 2);
    turn->enable(gpGame->replay_available());
    turn->set_hotkey(ADVENTURE_OPTION_TURN_HOTKEY);
    Widgets.push_back(turn);

    action = new button(
        203, 313, 64, 32, ADVENTURE_OPTION_ACCEPT_ID,
        "iOk6432.def", 0, 1, true, 0, 2);
    action->set_hotkey(ADVENTURE_OPTION_ACCEPT_HOTKEY_1);
    action->set_hotkey(ADVENTURE_OPTION_ACCEPT_HOTKEY_2);
    Widgets.push_back(action);

    RolloverWidget = new textWidget(
        6, 360, 275, 20, "", "smalfont.fnt", font::PRIMARY,
        ROLLOVER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(RolloverWidget);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (gpGame->GetCurrHeroId() == -1)
        GetWidget(DIG_ID)->enable(false);

    if (!gpCurPlayer->IsLocalHuman()) {
        GetWidget(REPLAY_ID)->enable(false);
        GetWidget(DIG_ID)->enable(false);
    }
}

VA_COMPGEN(0x00405690, 0x21, SCALAR_DELETING_DTOR, TAdventureOptionsWindow)

VA(0x004056c0, 0x6B)
DC_ADDRESS(0x00514c, 0x62)
MAC_ADDRESS(0x00587c, 0xac)
DC_LOC(105, 3)
TAdventureOptionsWindow::~TAdventureOptionsWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// Dreamcast emits this const helper out of line; inlined at both handler
// calls. DC proves the early negative return followed by a switch assigning
// one result for the final return; the upper-bound reject in Complete's
// expansion is the switch's own range test.
DC_ADDRESS(0x0051b0, 0x54)
MAC_ADDRESS(0x005928, 0x84)
DC_LOC(112, 19)
int TAdventureOptionsWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;

    int helpID;
    switch (id) {
    case VIEW_WORLD_ID: helpID = 0; break;
    case VIEW_PUZZLE_ID: helpID = 1; break;
    case VIEW_SCENARIO_ID: helpID = 2; break;
    case DIG_ID: helpID = 3; break;
    case REPLAY_ID: helpID = 4; break;
    case ADVENTURE_OPTION_ACCEPT_ID: helpID = 6; break;
    default: helpID = -1; break;
    }
    return helpID;
}

VA(0x00405730, 0x1FC)
DC_ADDRESS(0x005204, 0x1dc)
MAC_ADDRESS(0x0059ac, 0x220)  // derived vtable slot 9
DC_LOC(143, 100)
int TAdventureOptionsWindow::WindowHandler(message& msg)
{
    DATA(0x0065f46c) static int lastIMHoverID = -1;

    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    bool closeDialog = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int helpID = convertID2HelpID(msg.codeY);
            if (helpID >= 0)
                NormalDialog(gAdventureOptionsHelp[helpID].RightClick,
                    NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == ADVENTURE_OPTION_ACCEPT_ID) {
                closeDialog = true;
            } else {
                switch (msg.codeY) {
                case VIEW_WORLD_ID:
                case VIEW_PUZZLE_ID:
                case VIEW_SCENARIO_ID:
                case DIG_ID:
                case REPLAY_ID:
                    closeDialog = true;
                    break;
                }
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            const char* rollover = "";
            if (hoverID != -1) {
                gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);
                int helpID = convertID2HelpID(hoverID);
                if (helpID >= 0)
                    rollover = gAdventureOptionsHelp[helpID].Rollover;
            } else {
                gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            }
            RolloverWidget->SetText(rollover);
            DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    }

    if (closeDialog) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    return MESSAGE_DISPATCH_CONSUME;
}
