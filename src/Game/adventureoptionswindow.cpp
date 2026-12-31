#include "adventureoptionswindow.h"

#include "border.h"
#include "button.h"
#include "advmgr.h"
#include "hdoptions.h"
#include "dialogbox.h"
#include "game.h"
#include "iconwdgt.h"
#include "includes.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

TAdventureOptionsWindow::TAdventureOptionsWindow()
    : CAdvPopup(gScreen.originX + (LAYOUT_WIDTH - WIDTH) / 2,
                gScreen.originY + (LAYOUT_HEIGHT - HEIGHT) / 2, WIDTH, HEIGHT,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 289, 387, BACKGROUND_ID,
        "AdvOpts.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    button* action = new button(
        25, 24, 49, 51, VIEW_WORLD_ID,
        "AdvView.def");
    action->set_hotkey(KEYCODE_V);
    Widgets.push_back(action);

    action = new button(
        25, 82, 49, 51, VIEW_PUZZLE_ID,
        "AdvPuz.def");
    action->set_hotkey(KEYCODE_P);
    Widgets.push_back(action);

    action = new button(
        25, 140, 49, 51, DIG_ID,
        "AdvDig.def");
    action->set_hotkey(KEYCODE_D);
    Widgets.push_back(action);

    action = new button(
        25, 198, 49, 51, VIEW_SCENARIO_ID,
        "AdvInfo.def");
    action->set_hotkey(KEYCODE_I);
    Widgets.push_back(action);

    button* turn = new button(
        25, 256, 49, 51, REPLAY_ID,
        "AdvTurn.def");
    turn->enable(gpGame->replay_available());
    turn->set_hotkey(KEYCODE_R);
    Widgets.push_back(turn);

    action = new button(
        203, 313, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOk6432.def", button::eButtonNormal, button::eButtonSelected, true);
    action->set_hotkey(KEYCODE_ENTER);
    action->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(action);

    RolloverWidget = new textWidget(
        6, 360, 275, 20, "", "smalfont.fnt", font::PRIMARY,
        ROLLOVER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    Widgets.push_back(RolloverWidget);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if (gpGame->GetCurrHeroId() == eHeroNone)
        GetWidget(DIG_ID)->enable(false);

    if (!gpCurPlayer->IsLocalHuman()) {
        GetWidget(REPLAY_ID)->enable(false);
        GetWidget(DIG_ID)->enable(false);
    }
}

TAdventureOptionsWindow::~TAdventureOptionsWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// The sixth help row is unused. The OK button uses the seventh.
i32 TAdventureOptionsWindow::convertID2HelpID(i32 id) const
{
    if (id < 0)
        return -1;

    i32 helpID;
    switch (id) {
    case VIEW_WORLD_ID: helpID = 0; break;
    case VIEW_PUZZLE_ID: helpID = 1; break;
    case VIEW_SCENARIO_ID: helpID = 2; break;
    case DIG_ID: helpID = 3; break;
    case REPLAY_ID: helpID = 4; break;
    case DIALOG_RETURN_OK: helpID = 6; break;
    default: helpID = -1; break;
    }
    return helpID;
}

i32 TAdventureOptionsWindow::WindowHandler(message& msg)
{
    static i32 lastIMHoverID = NO_WIDGET_ID;

    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    bool closeDialog = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            i32 helpID = convertID2HelpID(msg.codeY);
            if (helpID >= 0)
                NormalDialog(gAdventureOptionsHelp[helpID].RightClick, NORMAL_DIALOG_POPUP);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_OK) {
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
        i32 hoverID = findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            const char* rollover = "";
            if (hoverID != NO_WIDGET_ID) {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_HOVER_POINTER, mouseManager::DEFAULT_SET);
                i32 helpID = convertID2HelpID(hoverID);
                if (helpID >= 0)
                    rollover = gAdventureOptionsHelp[helpID].Rollover;
            } else {
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
            }
            RolloverWidget->SetText(rollover);
            DrawWindow(true);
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

std::vector<TQuickMenuWindow::TItem> TQuickMenuWindow::Items()
{
    std::vector<TItem> items;
    TItem item;
    item.id = MARKETPLACE_ID;
    item.sprite = "TPMrkBu5.def";
    item.on = false;
    items.push_back(item);
    item.id = THIEVES_GUILD_ID;
    item.sprite = "tptav02.def";
    items.push_back(item);
    // The reach of Dimension Door and Scuttle Boat differs from the view
    // only on a larger screen.
    if (gScreen.width > LAYOUT_WIDTH || gScreen.height > LAYOUT_HEIGHT) {
        item.id = SPELL_REACH_ID;
        item.sprite = "ddb.def";
        item.on = gbShowSpellReach;
        items.push_back(item);
    }
    if (kHDMapGrid) {
        item.id = MAP_GRID_ID;
        item.sprite = "mapgrid.def";
        item.on = gpAdvManager->MapGridShown();
        items.push_back(item);
    }
    // The player's own moves of this turn, on that turn.
    if (kHDReplayOwnTurn && gpGame->GetLocalPlayer() == gpCurPlayer) {
        item.id = REPLAY_OWN_TURN_ID;
        item.sprite = "repmt.def";
        item.on = false;
        items.push_back(item);
    }
    return items;
}

i32 TQuickMenuWindow::Height(i32 itemCount)
{
    return 2 * MARGIN + (itemCount - 1) * BUTTON_STEP + BUTTON_HEIGHT;
}

TQuickMenuWindow::TQuickMenuWindow(i32 x, i32 y)
    : CAdvPopup(min(x, gScreen.width - CLEAR_RIGHT),
                min(y, gScreen.height - CLEAR_BOTTOM),
                WIDTH, Height(Items().size()), SAVEBACK | DROP_SHADOW)
{
    const std::vector<TItem> items = Items();
    AddPlayerFrame(Widgets, WIDTH, height, gpGame->GetLocalPlayerGamePos(), POPUP_FRAME_FIRST_ID);
    for (size_t i = 0; i < items.size(); ++i) {
        Widgets.push_back(new button(MARGIN, MARGIN + i * BUTTON_STEP,
            BUTTON_WIDTH, BUTTON_HEIGHT, items[i].id, items[i].sprite,
            items[i].on ? i32(SWITCH_ON_FRAME) : button::eButtonNormal,
            button::eButtonSelected));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TQuickMenuWindow::~TQuickMenuWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

i32 TQuickMenuWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    i32 chosen = NO_ITEM;
    bool close = false;
    if (msg.id == MESSAGE_MIDDLE_BUTTON_UP
        || (msg.id == MESSAGE_RIGHT_BUTTON_NOTICE && msg.codeX == RIGHT_BUTTON_NOTICE_UP)) {
        close = true;
    } else if (msg.id == MESSAGE_WIDGET
               && msg.codeX == widget::WIDGET_DESELECT) {
        chosen = msg.codeY;
        close = true;
    }
    if (!close)
        return MESSAGE_DISPATCH_CONSUME;

    gpWindowManager->dialogReturn = chosen;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_END_DIALOG;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}
