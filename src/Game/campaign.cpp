// DoCampaignWindow opens this chooser before selecting a campaign page.
#include "va.h"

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

// Hovered plate ID, or -1 while the pointer is over the background.
static int g_campaignSetHoverId = -1;

// Only the Restoration of Erathia, custom campaign and exit buttons
// have stored rectangles. The constructor places the others directly.
struct TCampaignSetButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};

static const TCampaignSetButtonRect g_campaignSetRoeRect = { 494, 116, 287, 130 };
static const TCampaignSetButtonRect g_campaignSetCusRect = { 554, 358, 169, 110 };
static const TCampaignSetButtonRect g_campaignSetExitRect = { 576, 464, 126, 108 };

// Reserve room for four buttons. A full installation adds a fifth
// for Armageddon's Blade.
t_campaign_type_window::t_campaign_type_window()
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    Widgets.reserve(4);

    int widgetId = SOD_PLATE_ID;

    type_func_button* plate;
    Widgets.push_back(plate = new type_func_button(
        534, 8, 201, 119, widgetId++,
        "CSSsod.def",
        select_shadow, 0, 1));
    plate->set_hotkey(KEYCODE_S);

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        Widgets.push_back(plate = new type_func_button(
            486, 242, 305, 119, widgetId++,
            "CSSarm.def",
            select_armageddon, 0, 1));
        plate->set_hotkey(KEYCODE_A);
    }

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetRoeRect.m_x, g_campaignSetRoeRect.m_y,
        g_campaignSetRoeRect.m_width, g_campaignSetRoeRect.m_height, widgetId++,
        "CSSroe.def",
        select_restoration, 0, 1));
    plate->set_hotkey(KEYCODE_R);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetCusRect.m_x, g_campaignSetCusRect.m_y,
        g_campaignSetCusRect.m_width, g_campaignSetCusRect.m_height, widgetId++,
        "CSScus.def",
        select_custom, 0, 1));
    plate->set_hotkey(KEYCODE_C);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetExitRect.m_x, g_campaignSetExitRect.m_y,
        g_campaignSetExitRect.m_width, g_campaignSetExitRect.m_height, widgetId++,
        "CSSexit.def",
        select_exit, 0, 1));
    plate->set_hotkey(KEYCODE_ESCAPE);

    AddWidgetsToMessageStream();
}

t_campaign_type_window::~t_campaign_type_window()
{
    delete_widgets();
}

// Right-click opens the plate's help. Left release ends the dialog
// with a campaign set or the common cancel result.
int t_campaign_type_window::select_shadow(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CAMPAIGN_SET_SHADOW_OF_DEATH_HELP],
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

int t_campaign_type_window::select_armageddon(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CAMPAIGN_SET_ARMAGEDDONS_BLADE_HELP],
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

int t_campaign_type_window::select_custom(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CAMPAIGN_SET_CUSTOM_HELP],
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

int t_campaign_type_window::select_exit(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CAMPAIGN_SET_EXIT_HELP],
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

int t_campaign_type_window::select_restoration(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CAMPAIGN_SET_RESTORATION_OF_ERATHIA_HELP],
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

void t_campaign_type_window::DoModal()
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
