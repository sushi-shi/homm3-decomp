// DoCampaignWindow opens this chooser before selecting a campaign page.
//
// The unit is absent from Dreamcast. Its name is inferred from its role
// and its position between button and campaignbrief in the Windows image.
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
DATA(0x00660dc8)
static int g_campaignSetHoverId = -1;

// The first two plates use immediate coordinates. The other three use
// the same four-short layout as the main and game-type menus.
//
// Complete loads the fields with movsx at 0x456ec0. In SoD the first
// rectangle starts on an eight-byte boundary at 0x7b1240 after the
// type_func_button vtable. VC6 gives a record this alignment and a
// short array only four. The type and field names are inferred.
struct TCampaignSetButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};

DATA(0x0063bbf0) static const TCampaignSetButtonRect g_campaignSetRoeRect = { 494, 116, 287, 130 };
DATA(0x0063bbf8) static const TCampaignSetButtonRect g_campaignSetCusRect = { 554, 358, 169, 110 };
DATA(0x0063bc00) static const TCampaignSetButtonRect g_campaignSetExitRect = { 576, 464, 126, 108 };

// The four reserved slots cover a partial installation. Complete adds
// the Armageddon's Blade plate and grows the vector.
//
// Mac 0x21e104 stores each plate in the same frame slot. In Chinese SoD
// the widget pointer conversion precedes the allocation temporaries.
// A separate assignment reverses their order and changes the Windows
// frame. The final plate still copies and increments the widget ID.
VA(0x00456ec0, 0x337)
MAC_ADDRESS(0x21e104, 0x4cc)
OD_ADDRESS(0x4a10c0, 0x378)
t_campaign_type_window::t_campaign_type_window()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    Widgets.reserve(4);

    int widgetId = SOD_PLATE_ID;

    type_func_button* plate;
    Widgets.push_back(plate = new type_func_button(
        534, 8, 201, 119, widgetId++,
        DATA_COMPGEN(0x00660dfc, campaignSetSodSprite, "CSSsod.def"),
        select_shadow, 0, 1));
    plate->set_hotkey(KEYCODE_S);

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        Widgets.push_back(plate = new type_func_button(
            486, 242, 305, 119, widgetId++,
            DATA_COMPGEN(0x00660df0, campaignSetArmSprite, "CSSarm.def"),
            select_armageddon, 0, 1));
        plate->set_hotkey(KEYCODE_A);
    }

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetRoeRect.m_x, g_campaignSetRoeRect.m_y,
        g_campaignSetRoeRect.m_width, g_campaignSetRoeRect.m_height, widgetId++,
        DATA_COMPGEN(0x00660de4, campaignSetRoeSprite, "CSSroe.def"),
        select_restoration, 0, 1));
    plate->set_hotkey(KEYCODE_R);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetCusRect.m_x, g_campaignSetCusRect.m_y,
        g_campaignSetCusRect.m_width, g_campaignSetCusRect.m_height, widgetId++,
        DATA_COMPGEN(0x00660dd8, campaignSetCusSprite, "CSScus.def"),
        select_custom, 0, 1));
    plate->set_hotkey(KEYCODE_C);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetExitRect.m_x, g_campaignSetExitRect.m_y,
        g_campaignSetExitRect.m_width, g_campaignSetExitRect.m_height, widgetId++,
        DATA_COMPGEN(0x00660dcc, campaignSetExitSprite, "CSSexit.def"),
        select_exit, 0, 1));
    plate->set_hotkey(KEYCODE_ESCAPE);

    AddWidgetsToMessageStream();
}

VA_COMPGEN(0x00457200, 0x21, SCALAR_DELETING_DTOR, t_campaign_type_window)

VA(0x00457230, 0x4E)
MAC_ADDRESS(0x21e5d0, 0x68)
OD_ADDRESS(0x4a1570, 0x59)
t_campaign_type_window::~t_campaign_type_window()
{
    delete_widgets();
}

// Right-click opens the plate's help. Left release ends the dialog
// with a campaign set or the common cancel result.
VA(0x00457280, 0x64)
MAC_ADDRESS(0x21e638, 0xb8)
OD_ADDRESS(0x4a15e0, 0x8d)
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

VA(0x004572f0, 0x64)
MAC_ADDRESS(0x21e6f0, 0xb8)
OD_ADDRESS(0x4a1690, 0x8d)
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

VA(0x00457360, 0x64)
MAC_ADDRESS(0x21e7a8, 0xb8)
OD_ADDRESS(0x4a1740, 0x8d)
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

VA(0x004573d0, 0x64)
MAC_ADDRESS(0x21e860, 0xb8)
OD_ADDRESS(0x4a17f0, 0x8d)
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

VA(0x00457440, 0x60)
MAC_ADDRESS(0x21e918, 0xb8)
OD_ADDRESS(0x4a18a0, 0x8d)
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

VA(0x004574a0, 0x2C)
MAC_ADDRESS(0x21e9d0, 0x58)
OD_ADDRESS(0x4a1950, 0x3d)
void t_campaign_type_window::DoModal()
{
    gpSoundManager->StartMP3(
        DATA_COMPGEN(0x00660e08, campaignSetMusic, "MainMenu"), 0, true);
    gpWindowManager->DoDialog(this, HeroWindowHandler, 0);
}

VA(0x004574d0, 0xC4)
MAC_ADDRESS(0x21ea28, 0x144)
OD_ADDRESS(0x4a19a0, 0x102)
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
