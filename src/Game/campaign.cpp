// campaign.cpp - the Complete-only campaign-set chooser: the five "CSS"
// plates (Shadow of Death, Armageddon's Blade, Restoration of Erathia, the
// custom-campaign chooser and Exit) that kb.cpp's DoCampaignWindow opens
// before any campaign page.

// THIS COMPILAND IS ABSENT FROM THE DREAMCAST ROSTER, and its NAME is an
// inference the link order bounds rather than proves (the netmsg.obj
// precedent). Retail's .text is laid out in strict alphabetical compiland
// order, so this object's name sorts strictly between `button` and
// `campaignbrief`: button.obj ends at 0x456e94 and campaignbrief.obj opens
// at 0x457990. `campaign` is the shortest spelling in that interval and the
// one the class's role suggests; treat it as provisional.

// The compiland's whole .text contribution is the ten bodies below,
// bracketed by two static-initializer runs of exactly the shape netmsg.obj
// carries - a 32-byte guard-byte row at 0x456ea0 opening the object, and
// 32/89/96/97 plus seven ~95-byte bitset initializers at 0x4575a0..0x45798f
// closing it. Those are the excluded initializer class and are not claimed.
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

static int campaignSetSodHandler(message& msg);
static int campaignSetArmHandler(message& msg);
static int campaignSetCusHandler(message& msg);
static int campaignSetExitHandler(message& msg);
static int campaignSetRoeHandler(message& msg);

// The rollover latch the handler keeps between messages: the widget id the
// mouse was last over, -1 for none. Retail .data 0x660dc8, the one dword in
// this compiland's own data band ahead of its string pool, written only by
// the handler below.
DATA(0x00660dc8)
static int g_campaignSetHoverId = -1;

// The three plate rectangles retail reads out of .rdata rather than folding.
// SoD's and Armageddon's Blade's are immediates in the constructor's own
// push run; these three are `movsx`-loaded word by word from 0x63bbf0,
// which is what fixes them as const-array elements and the element type as
// `short`. Layout order in .rdata is source order (roe, cus, exit), and the
// run ends exactly on this class's vtable at 0x63bc08. Names INVENTED.
DATA(0x0063bbf0) static const short g_campaignSetRoeRect[4] = { 494, 116, 287, 130 };
DATA(0x0063bbf8) static const short g_campaignSetCusRect[4] = { 554, 358, 169, 110 };
DATA(0x0063bc00) static const short g_campaignSetExitRect[4] = { 576, 464, 126, 108 };

// Retail 0x456ec0, the compiland's first real body. Five plates on an
// 800x600 heroWindow, each a type_func_button carrying its own callback and
// its own hotkey; the Armageddon's Blade plate exists only in
// video-game-state 3, so it also shifts every later widget id down by one
// when it is absent. `Widgets.reserve(4)` is retail's - one short of the
// five plates, which is why the vector still grows.

// One shared `plate` pointer, assigned inside each push_back argument. Mac
// stores every plate through the same frame word (0x54) while giving each
// hotkey temporary its own, which a single variable explains. Assigning it in
// the argument keeps the allocation's EH temporary live into the widget*
// conversion temporary, so VC6 alternates its two temporaries between
// [ebp-0x10] and [ebp-0x14] and spills `this` to [ebp-0x18] in retail's 0xc
// frame: exact (was 99.9458% with declare-then-push locals, which coalesce
// both temporaries into one slot and reserve 8). Per-plate locals assigned
// the same way are also exact; the shared local follows Mac's single slot.
// Failed controls: 66 pointer type/scope states and 243 container-entry
// states (implicit conversion, insertion-scoped and enclosing const locals)
// with the declare-then-push spelling, best 99.9639% with wrong slots.
VA(0x00456ec0, 0x337)
MAC_ADDRESS(0x21e104, 0x4cc)  // anchor-string CSSsod.def + anchor-vtable 0x63bc08 + DoCampaignWindow's stack object, retail-only
OD_ADDRESS(0x4a10c0, 0x378)
t_campaign_type_window::t_campaign_type_window()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    Widgets.reserve(4);

    int widgetId = SOD_PLATE_ID;

    type_func_button* plate;
    // Evidence: each plate is assigned inside its push_back argument. The
    // SoD 3.1 /Od body (0x4a10c0) gives the widget* conversion temporary its
    // frame slot ahead of the new-expression's temporaries, which only this
    // spelling produces; `plate = new ...; Widgets.push_back(plate);` moves
    // it behind them (and measures 99.95% in retail). The same body copies
    // widgetId for the Exit plate too, so that one is `widgetId++` as well.
    Widgets.push_back(plate = new type_func_button(
        534, 8, 201, 119, widgetId++,
        DATA_COMPGEN(0x00660dfc, campaignSetSodSprite, "CSSsod.def"),
        campaignSetSodHandler, 0, 1));
    plate->set_hotkey(KEYCODE_S);

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        Widgets.push_back(plate = new type_func_button(
            486, 242, 305, 119, widgetId++,
            DATA_COMPGEN(0x00660df0, campaignSetArmSprite, "CSSarm.def"),
            campaignSetArmHandler, 0, 1));
        plate->set_hotkey(KEYCODE_A);
    }

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetRoeRect[0], g_campaignSetRoeRect[1],
        g_campaignSetRoeRect[2], g_campaignSetRoeRect[3], widgetId++,
        DATA_COMPGEN(0x00660de4, campaignSetRoeSprite, "CSSroe.def"),
        campaignSetRoeHandler, 0, 1));
    plate->set_hotkey(KEYCODE_R);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetCusRect[0], g_campaignSetCusRect[1],
        g_campaignSetCusRect[2], g_campaignSetCusRect[3], widgetId++,
        DATA_COMPGEN(0x00660dd8, campaignSetCusSprite, "CSScus.def"),
        campaignSetCusHandler, 0, 1));
    plate->set_hotkey(KEYCODE_C);

    Widgets.push_back(plate = new type_func_button(
        g_campaignSetExitRect[0], g_campaignSetExitRect[1],
        g_campaignSetExitRect[2], g_campaignSetExitRect[3], widgetId++,
        DATA_COMPGEN(0x00660dcc, campaignSetExitSprite, "CSSexit.def"),
        campaignSetExitHandler, 0, 1));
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

// The five plate callbacks. Each answers a right-click with its own help
// row and a left-release with the modal result DoCampaignWindow switches
// on; the Exit plate answers the shared 0x7801 dialog-cancel id.
VA(0x00457280, 0x64)
MAC_ADDRESS(0x21e638, 0xb8)
OD_ADDRESS(0x4a15e0, 0x8d)
static int campaignSetSodHandler(message& msg)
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
static int campaignSetArmHandler(message& msg)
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
static int campaignSetCusHandler(message& msg)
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
static int campaignSetExitHandler(message& msg)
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
static int campaignSetRoeHandler(message& msg)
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
void t_campaign_type_window::doModal()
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
