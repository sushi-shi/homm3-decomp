#include "campaign.h"

#include "button.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "textresource.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

static int campaignSetSodHandler(message& msg);
static int campaignSetArmHandler(message& msg);
static int campaignSetCusHandler(message& msg);
static int campaignSetExitHandler(message& msg);
static int campaignSetRoeHandler(message& msg);

// The rollover latch the handler keeps between messages: the widget id the
// mouse was last over, -1 for none.
static int g_campaignSetHoverId = -1;

static const short g_campaignSetRoeRect[4] = { 494, 116, 287, 130 };
static const short g_campaignSetCusRect[4] = { 554, 358, 169, 110 };
static const short g_campaignSetExitRect[4] = { 576, 464, 126, 108 };

// Five plates on an 800x600 heroWindow, each a type_func_button carrying
// its own callback and its own hotkey; the Armageddon's Blade plate exists
// only in video-game-state 3 - one short of the five plates, which is why
// the vector still grows.

// One shared `plate` pointer, assigned inside each push_back argument.
// Assigning it in the argument keeps the allocation's EH temporary live into
// the widget* conversion temporary. Per-plate locals assigned the same way
// are also exact.
t_campaign_type_window::t_campaign_type_window()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    Widgets.reserve(4);

    int widgetId = SOD_PLATE_ID;

    type_func_button* plate;
    Widgets.push_back(plate = new type_func_button(
        534, 8, 201, 119, widgetId++,
        "CSSsod.def",
        campaignSetSodHandler, 0, 1));
    plate->set_hotkey(KEYCODE_S);

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        Widgets.push_back(plate = new type_func_button(
            486, 242, 305, 119, widgetId++,
            "CSSarm.def",
            campaignSetArmHandler, 0, 1));
        plate->set_hotkey(KEYCODE_A);
    }

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetRoeRect[0], g_campaignSetRoeRect[1],
        g_campaignSetRoeRect[2], g_campaignSetRoeRect[3], widgetId++,
        "CSSroe.def",
        campaignSetRoeHandler, 0, 1));
    plate->set_hotkey(KEYCODE_R);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetCusRect[0], g_campaignSetCusRect[1],
        g_campaignSetCusRect[2], g_campaignSetCusRect[3], widgetId++,
        "CSScus.def",
        campaignSetCusHandler, 0, 1));
    plate->set_hotkey(KEYCODE_C);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetExitRect[0], g_campaignSetExitRect[1],
        g_campaignSetExitRect[2], g_campaignSetExitRect[3], widgetId,
        "CSSexit.def",
        campaignSetExitHandler, 0, 1));
    plate->set_hotkey(KEYCODE_ESCAPE);

    AddWidgetsToMessageStream();
}

t_campaign_type_window::~t_campaign_type_window()
{
    delete_widgets();
}

// The five plate callbacks. Each answers a right-click with its own help
// row and a left-release with the modal result DoCampaignWindow switches
// on; the Exit plate answers the shared 0x7801 dialog-cancel id.
static int campaignSetSodHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_CAMPAIGN_SET_SHADOW_OF_DEATH_HELP),
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = t_campaign_type_window::CAMPAIGN_SET_SOD_ID;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

static int campaignSetArmHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_CAMPAIGN_SET_ARMAGEDDONS_BLADE_HELP),
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = t_campaign_type_window::CAMPAIGN_SET_AB_ID;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

static int campaignSetCusHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_CAMPAIGN_SET_CUSTOM_HELP),
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = t_campaign_type_window::CUSTOM_CAMPAIGN_ID;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

static int campaignSetExitHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_CAMPAIGN_SET_EXIT_HELP),
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = DIALOG_RETURN_CANCEL;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

static int campaignSetRoeHandler(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_CAMPAIGN_SET_RESTORATION_OF_ERATHIA_HELP),
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = t_campaign_type_window::CAMPAIGN_SET_ROE_ID;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

void t_campaign_type_window::doModal()
{
    gpSoundManager->StartMP3(
        "MainMenu", 0, true);
    gpWindowManager->DoDialog(this, HeroWindowHandler, 0);
}

int t_campaign_type_window::handle_message(message& msg)
{
    bool hoverChanged = false;

    PollSound();

    if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hovered = findWidget(msg.mouseX, msg.mouseY);
        if (hovered != g_campaignSetHoverId) {
            hoverChanged = true;
            if (g_campaignSetHoverId != -1)
                GetWidget(g_campaignSetHoverId)
                    ->send_message(widget::WIDGET_CLEAR_STATUS,
                                 widget::WIDGET_HIGHLIGHTED);
            if (hovered != -1)
                GetWidget(hovered)->send_message(widget::WIDGET_SET_STATUS,
                                                 widget::WIDGET_HIGHLIGHTED);
            g_campaignSetHoverId = hovered;
        }
    }

    if (VideoNeedsUpdate() || hoverChanged) {
        int lastPlate = LAST_PLATE_ID;
        if (g_installedGameContext == GAME_CONTEXT_COMPLETE)
            lastPlate = LAST_PLATE_WITH_AB_ID;
        DrawWindow(false, SOD_PLATE_ID, lastPlate);
        gpWindowManager->UpdateScreen(482, 9, 308, 562);
        VideoDrawRects();
    }

    return MESSAGE_DISPATCH_CONSUME;
}
