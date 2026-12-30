// DoCampaignWindow opens this chooser before selecting a campaign page.

#include "campaign.h"

#include "button.h"
#include "hdoptions.h"
#include "kb.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "textresource.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"
#include "canvas.h"
#include "screengeometry.h"

// Hovered plate ID, or -1 while the pointer is over the background.
static i32 g_campaignSetHoverId = NO_WIDGET_ID;

// Only the Restoration of Erathia, custom campaign and exit buttons
// have stored rectangles. The constructor places the others directly.
struct TCampaignSetButtonRect {
    i16 m_x;
    i16 m_y;
    i16 m_width;
    i16 m_height;
};

static const TCampaignSetButtonRect g_campaignSetRoeRect = { 494, 116, 287, 130 };
static const TCampaignSetButtonRect g_campaignSetCusRect = { 554, 358, 169, 110 };
static const TCampaignSetButtonRect g_campaignSetExitRect = { 576, 464, 126, 108 };

// Reserve room for four buttons. A full installation adds a fifth
// for Armageddon's Blade.
t_campaign_type_window::t_campaign_type_window()
    : heroWindow(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                 SCREEN_BACKDROP)
{
    Widgets.reserve(4);

    i32 widgetId = SOD_PLATE_ID;

    type_func_button* plate;
    Widgets.push_back(plate = new type_func_button(
        534, 8, 201, 119, widgetId++,
        "CSSsod.def", select_shadow));
    plate->set_hotkey(KEYCODE_S);
    PlaceMenuItem(plate, MENU_SET_SHADOW_OF_DEATH);

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        Widgets.push_back(plate = new type_func_button(
            486, 242, 305, 119, widgetId++,
            "CSSarm.def", select_armageddon));
        plate->set_hotkey(KEYCODE_A);
        PlaceMenuItem(plate, MENU_SET_ARMAGEDDONS_BLADE);
    }

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetRoeRect.m_x, g_campaignSetRoeRect.m_y,
        g_campaignSetRoeRect.m_width, g_campaignSetRoeRect.m_height, widgetId++,
        "CSSroe.def", select_restoration));
    plate->set_hotkey(KEYCODE_R);
    PlaceMenuItem(plate, MENU_SET_RESTORATION_OF_ERATHIA);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetCusRect.m_x, g_campaignSetCusRect.m_y,
        g_campaignSetCusRect.m_width, g_campaignSetCusRect.m_height, widgetId++,
        "CSScus.def", select_custom));
    plate->set_hotkey(KEYCODE_C);
    PlaceMenuItem(plate, MENU_SET_CUSTOM);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetExitRect.m_x, g_campaignSetExitRect.m_y,
        g_campaignSetExitRect.m_width, g_campaignSetExitRect.m_height, widgetId++,
        "CSSexit.def", select_exit));
    plate->set_hotkey(KEYCODE_ESCAPE);
    PlaceMenuItem(plate, MENU_SET_EXIT);

    AddWidgetsToMessageStream();
}

t_campaign_type_window::~t_campaign_type_window()
{
    delete_widgets();
}

// Right-click opens the plate's help. Left release ends the dialog
// with a campaign set or the common cancel result.
i32 t_campaign_type_window::select_shadow(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog((*GameText)[GENERAL_TEXT_CAMPAIGN_SET_SHADOW_OF_DEATH_HELP],
                     NORMAL_DIALOG_POPUP);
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

i32 t_campaign_type_window::select_armageddon(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog((*GameText)[GENERAL_TEXT_CAMPAIGN_SET_ARMAGEDDONS_BLADE_HELP],
                     NORMAL_DIALOG_POPUP);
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

i32 t_campaign_type_window::select_custom(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog((*GameText)[GENERAL_TEXT_CAMPAIGN_SET_CUSTOM_HELP],
                     NORMAL_DIALOG_POPUP);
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

i32 t_campaign_type_window::select_exit(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog((*GameText)[GENERAL_TEXT_CAMPAIGN_SET_EXIT_HELP], NORMAL_DIALOG_POPUP);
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

i32 t_campaign_type_window::select_restoration(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog((*GameText)[GENERAL_TEXT_CAMPAIGN_SET_RESTORATION_OF_ERATHIA_HELP],
                     NORMAL_DIALOG_POPUP);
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
        "MainMenu");
    gpWindowManager->DoDialog(this, HeroWindowHandler);
}

i32 t_campaign_type_window::handle_message(message& msg)
{
    bool hoverChanged = false;

    PollSound();

    if (msg.id == MESSAGE_MOUSE_MOVE) {
        i32 hovered = findWidget(msg.mouseX, msg.mouseY);
        if (hovered != g_campaignSetHoverId) {
            hoverChanged = true;
            if (g_campaignSetHoverId != NO_WIDGET_ID)
                GetWidget(g_campaignSetHoverId)
                    ->send_message(widget::WIDGET_CLEAR_STATUS,
                                 widget::WIDGET_HIGHLIGHTED);
            if (hovered != NO_WIDGET_ID)
                GetWidget(hovered)->send_message(widget::WIDGET_SET_STATUS,
                                                 widget::WIDGET_HIGHLIGHTED);
            g_campaignSetHoverId = hovered;
        }
    }

    if (VideoNeedsUpdate() || hoverChanged) {
        i32 lastPlate = LAST_PLATE_ID;
        if (g_installedGameContext == GAME_CONTEXT_COMPLETE)
            lastPlate = LAST_PLATE_WITH_AB_ID;
        DrawWindow(false, SOD_PLATE_ID, lastPlate);
        // The high-resolution layout refreshes the whole right-hand
        // column of the menu.
        if (gScreen.highResolutionLayout)
            UpdateCanvas(480, 0, 320, 600);
        else
            UpdateCanvas(482, 9, 308, 562);
        VideoDrawRects();
    }

    return MESSAGE_DISPATCH_CONSUME;
}
