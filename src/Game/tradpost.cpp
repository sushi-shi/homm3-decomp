
#include "era.h"
#include <stdio.h>
#include <string.h>

#include "tradpost.h"

#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "customcampaign.h"
#include "game.h"
#include "hdoptions.h"
#include "advmgr.h"
#include "artifactpicture.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "netmsg.h"
#include "remote.h"
#include "resourcemanager.h"
#include "slider.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"
#include "screengeometry.h"

// The slider starts at 0..10. Selecting an offer resets it to 0..iMaxUnitsToTrade.
static const i32 MARKET_INITIAL_SLIDER_STEPS = 11;

// No offer or no payment is selected yet: leftResource, rightResource.
static const i32 MARKET_NO_SELECTION = -1;

// The frame round the HD edition's fifth miscellaneous slot.
enum EMarketMisc5Layout {
    MARKET_MISC5_FRAME_X = 17,
    MARKET_MISC5_FRAME_Y = 338,
    MARKET_MISC5_FRAME_SIZE = 48
};

static void DoMarket();

// DoMarket owns the active dialog. Each slider callback records the
// selected quantity before refreshing that dialog.
static i32 qtyToTrade;
static TTradeResourceWindow* tradingPost;
static TGiveResourceWindow* g_giveResourcesDialog;
static TSellCreatureWindow* g_freelancersDialog;

static void TradeResourceSlider(i32 state, heroWindow* parent_window)
{
    qtyToTrade = state;
    tradingPost->Update(true);
}

static void GiveResourceSlider(i32 state, heroWindow* parent_window)
{
    qtyToTrade = state;
    g_giveResourcesDialog->Update(true);
}

static void SellCreatureSlider(i32 state, heroWindow* parent_window)
{
    qtyToTrade = state;
    g_freelancersDialog->Update(true);
}

TTradeResourceWindow::TTradeResourceWindow(i32 x2, i32 y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        "TPMrkReS.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        141, 457, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_OFFER_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new iconWidget(
        429, 457, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_RECEIVE_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_HEADING_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_HEADING_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        306, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_DEAL_ID,
        "TPMrkB.def"));
    Widgets.push_back(new button(
        18, 521, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_GIVE_ID,
        "TPMrkBu1.def"));
    Widgets.push_back(new button(
        18, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_BUY_ARTIFACT_ID,
        "TPMrkBu2.def"));
    Widgets.push_back(new button(
        515, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_SELL_CREATURE_ID,
        "TPMrkBu4.def"));
    Widgets.push_back(new button(
        228, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_MAX_ID,
        "TPMrkBu6.def"));

    Widgets.push_back(new iconWidget(
        58, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        141, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        223, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        58, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        141, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        223, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        141, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        346, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        429, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        512, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        346, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        429, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        512, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        429, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    m_resourceSlider = new slider(231, 490, 137, SLIDER_FRAME_SIZE, MARKET_SLIDER_ID,
        MARKET_INITIAL_SLIDER_STEPS, TradeResourceSlider, slider::BROWN);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_STATUS_TEXT_ID, font::CENTER_JUSTIFIED));

    button* okButton = new button(
        515, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_COMMAND_ID,
        "iOk6432.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TTradeResourceWindow::~TTradeResourceWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

TGiveResourceWindow::TGiveResourceWindow(i32 x2, i32 y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(151);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        "TPMrkPtS.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(33, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        141, 457, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_OFFER_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new iconWidget(
        416, 451, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_RECIPIENT_ID,
        "crest58.def"));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 517, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_HEADING_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(317, 48, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_HEADING_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        306, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_DEAL_ID,
        "TPMrkB.def"));
    Widgets.push_back(new button(
        515, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_TRADE_ID,
        "TPMrkBu5.def"));
    Widgets.push_back(new button(
        18, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_BUY_ARTIFACT_ID,
        "TPMrkBu2.def"));
    Widgets.push_back(new button(
        228, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_MAX_ID,
        "TPMrkBu6.def"));

    Widgets.push_back(new iconWidget(
        58, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        141, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        223, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        58, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        141, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        223, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        141, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        333, 84, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID,
        "crest58.def"));
    Widgets.push_back(new iconWidget(
        416, 84, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 1,
        "crest58.def",
        1));
    Widgets.push_back(new iconWidget(
        499, 84, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 2,
        "crest58.def",
        2));
    Widgets.push_back(new iconWidget(
        333, 202, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 3,
        "crest58.def",
        3));
    Widgets.push_back(new iconWidget(
        416, 202, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 4,
        "crest58.def",
        4));
    Widgets.push_back(new iconWidget(
        499, 202, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 5,
        "crest58.def",
        5));
    Widgets.push_back(new iconWidget(
        416, 320, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, MARKET_CREST_FIRST_ID + 6,
        "crest58.def",
        6));

    Widgets.push_back(new textWidget(328, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(328, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 387, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(326, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_0_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_1_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(492, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_2_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(326, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_3_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_4_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(492, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_5_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 317, 72, 91,
        GIVE_RECIPIENT_SLOT_6_ID,
        "TPMrkSe2.pcx", widget::BITMAP_BORDER));

    m_resourceSlider = new slider(231, 490, 137, SLIDER_FRAME_SIZE, MARKET_SLIDER_ID,
        MARKET_INITIAL_SLIDER_STEPS, GiveResourceSlider, slider::BROWN);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_STATUS_TEXT_ID, font::CENTER_JUSTIFIED));

    button* okButton = new button(
        515, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_COMMAND_ID,
        "iOk6432.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TGiveResourceWindow::~TGiveResourceWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

hero* g_dealHero;

TBuyArtifactWindow::TBuyArtifactWindow(i32 x2, i32 y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        "TPMrkAbS.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        141, 457, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_OFFER_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new iconWidget(
        424, 448, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, MARKET_RECEIVE_ARTIFACT_ID,
        "artifact.def"));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_HEADING_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_HEADING_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        268, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_DEAL_ID,
        "TPMrkB.def"));
    Widgets.push_back(new button(
        515, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_TRADE_ID,
        "TPMrkBu5.def"));
    Widgets.push_back(new button(
        18, 521, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_GIVE_ID,
        "TPMrkBu1.def"));
    Widgets.push_back(new button(
        18, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_SELL_ARTIFACT_ID,
        "TPMrkBu3.def"));

    Widgets.push_back(new iconWidget(
        58, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        141, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        223, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        58, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        141, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        223, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        141, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_SELL_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        341, 182, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, MARKET_STOCK_ICON_FIRST_ID,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        424, 182, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 1,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        506, 182, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 2,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        341, 261, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 3,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        424, 261, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 4,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        506, 261, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 5,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        424, 340, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_STOCK_ICON_FIRST_ID + 6,
        "artifact.def"));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70,
        BUY_ARTIFACT_SLOT_0_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        BUY_ARTIFACT_SLOT_1_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70,
        BUY_ARTIFACT_SLOT_2_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70,
        BUY_ARTIFACT_SLOT_3_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        BUY_ARTIFACT_SLOT_4_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70,
        BUY_ARTIFACT_SLOT_5_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70,
        BUY_ARTIFACT_SLOT_6_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_STATUS_TEXT_ID, font::CENTER_JUSTIFIED));

    button* okButton = new button(
        515, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_COMMAND_ID,
        "iOk6432.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);
    if (Era::plugins() && g_dealHero) {
        // "wog native dialogs.era" (0x5EA785).
        Widgets.push_back(new bitmapBorder(126, 55, 62, 68, MARKET_BUYER_FRAME_ID,
            "TpTavSel.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new bitmapBorder(128, 57, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
            MARKET_BUYER_ID, akHeroTraits[g_dealHero->portrait].m_large_portrait_name,
            widget::BITMAP_BORDER));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TBuyArtifactWindow::~TBuyArtifactWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

TSellArtifactWindow::TSellArtifactWindow(i32 x2, i32 y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    // HE:A3 can leave gaps. The merchant scrolls over the first N slots,
    // so 0x5E5B30 closes those gaps even if the player sells nothing.
    if (Era::plugins() && g_dealHero)
        g_dealHero->compactBackpack(true);
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        "TPMrkAsS.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        429, 480, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_RECEIVE_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new iconWidget(
        135, 469, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, MARKET_OFFER_ARTIFACT_ID,
        "artifact.def"));
    Widgets.push_back(new textWidget(124, 519, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 520, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(28, 48, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_HEADING_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_HEADING_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        268, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_DEAL_ID,
        "TPMrkB.def"));
    Widgets.push_back(new button(
        515, 471, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_TRADE_ID,
        "TPMrkBu5.def"));
    Widgets.push_back(new button(
        18, 521, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_GIVE_ID,
        "TPMrkBu1.def"));
    Widgets.push_back(new button(
        18, 471, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_BUY_ARTIFACT_ID,
        "TPMrkBu2.def"));

    Widgets.push_back(new iconWidget(
        346, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        429, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        512, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        346, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        429, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        512, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        429, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        148, 76, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        207, 288, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 1,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        148, 126, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 2,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        22, 115, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 3,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        201, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 4,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        148, 177, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 5,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        70, 115, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 6,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        249, 230, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 7,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        154, 341, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 8,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        22, 189, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 9,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        38, 239, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 10,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        54, 290, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 11,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        70, 341, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 12,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        203, 76, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 13,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        249, 76, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 14,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        249, 122, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 15,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        249, 168, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 16,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        249, 357, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_ARTIFACT_ICON_FIRST_ID + 17,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        42, 411, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_BACKPACK_ICON_FIRST_ID,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        88, 411, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_BACKPACK_ICON_FIRST_ID + 1,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        134, 411, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_BACKPACK_ICON_FIRST_ID + 2,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        180, 411, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_BACKPACK_ICON_FIRST_ID + 3,
        "artifact.def"));
    Widgets.push_back(new iconWidget(
        226, 411, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        MARKET_BACKPACK_ICON_FIRST_ID + 4,
        "artifact.def"));

    Widgets.push_back(new button(
        18, 410, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        MARKET_ARTIFACT_LEFT_ARROW_ID,
        "hsbtns3.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_LEFT));
    Widgets.push_back(new button(
        271, 410, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        MARKET_ARTIFACT_RIGHT_ARROW_ID,
        "hsbtns5.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_RIGHT));

    Widgets.push_back(new bitmapBorder(146, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_00_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(205, 286, 48, 48,
        MARKET_ARTIFACT_SLOT_01_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(146, 124, 48, 48,
        MARKET_ARTIFACT_SLOT_02_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(20, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_03_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(199, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_04_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(146, 175, 48, 48,
        MARKET_ARTIFACT_SLOT_05_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(68, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_06_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_07_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(152, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_08_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(20, 187, 48, 48,
        MARKET_ARTIFACT_SLOT_09_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(36, 237, 48, 48,
        MARKET_ARTIFACT_SLOT_10_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(52, 288, 48, 48,
        MARKET_ARTIFACT_SLOT_11_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(68, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_12_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(201, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_13_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_14_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 120, 48, 48,
        MARKET_ARTIFACT_SLOT_15_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 166, 48, 48,
        MARKET_ARTIFACT_SLOT_16_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 355, 48, 48,
        MARKET_ARTIFACT_SLOT_17_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(40, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_18_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(86, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_19_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(132, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_20_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(178, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_21_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(224, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_22_ID,
        "TPMrkSe3.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_STATUS_TEXT_ID, font::CENTER_JUSTIFIED));

    button* okButton = new button(
        515, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_COMMAND_ID,
        "iOk6432.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    // The fifth miscellaneous slot, left of the fourth: a slot picture
    // of HD's when the player has it, the artifact and its frame.
    if (HasHDSellPane()) {
        if (ResourceManager::FindOverrideFile("artslot.bmp"))
            Widgets.push_back(new bitmapBorder(
                MARKET_MISC5_FRAME_X + 1, MARKET_MISC5_FRAME_Y + 1,
                ARTIFACT_SLOT_SIZE, ARTIFACT_SLOT_SIZE,
                MARKET_MISC5_BACKGROUND_ID, "artslot.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new iconWidget(
            MARKET_MISC5_FRAME_X + 2, MARKET_MISC5_FRAME_Y + 2,
            ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, MARKET_MISC5_ICON_ID,
            "artifact.def"));
        Widgets.push_back(new bitmapBorder(
            MARKET_MISC5_FRAME_X, MARKET_MISC5_FRAME_Y, MARKET_MISC5_FRAME_SIZE,
            MARKET_MISC5_FRAME_SIZE, MARKET_MISC5_SLOT_ID, "TPMrkSe3.pcx",
            widget::BITMAP_BORDER));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TSellArtifactWindow::~TSellArtifactWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

TSellCreatureWindow::TSellCreatureWindow(i32 x2, i32 y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        "TPMrkCrS.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(
        429, 457, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, MARKET_RECEIVE_RESOURCE_ID,
        "resource.def"));
    Widgets.push_back(new iconWidget(
        128, 450, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_OFFER_CREATURE_ID,
        "twcrport.def"));
    Widgets.push_back(new textWidget(124, 518, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(28, 93, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_HEADING_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_HEADING_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        306, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_DEAL_ID,
        "TPMrkB.def"));
    Widgets.push_back(new button(
        515, 451, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_TRADE_ID,
        "TPMrkBu5.def"));
    Widgets.push_back(new button(
        18, 521, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_TAB_GIVE_ID,
        "TPMrkBu1.def"));
    Widgets.push_back(new button(
        228, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_MAX_ID,
        "TPMrkBu6.def"));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new iconWidget(
        346, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + WOOD,
        "resource.def", WOOD));
    Widgets.push_back(new iconWidget(
        429, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + MERCURY,
        "resource.def", MERCURY));
    Widgets.push_back(new iconWidget(
        512, 190, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + ORE,
        "resource.def", ORE));
    Widgets.push_back(new iconWidget(
        346, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + SULFUR,
        "resource.def", SULFUR));
    Widgets.push_back(new iconWidget(
        429, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        "resource.def", CRYSTAL));
    Widgets.push_back(new iconWidget(
        512, 269, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GEMS,
        "resource.def", GEMS));
    Widgets.push_back(new iconWidget(
        429, 348, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        MARKET_BUY_ICON_FIRST_ID + GOLD,
        "resource.def", GOLD));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(
        45, 123, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        128, 123, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 1,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        211, 123, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 2,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        45, 221, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 3,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        128, 221, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 4,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        211, 221, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 5,
        "twcrport.def"));
    Widgets.push_back(new iconWidget(
        128, 319, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, MARKET_CREATURE_ICON_FIRST_ID + 6,
        "twcrport.def"));

    Widgets.push_back(new bitmapBorder(38, 120, 72, 90, MARKET_CREATURE_SLOT_0_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 120, 72, 90,
        MARKET_CREATURE_SLOT_1_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(204, 120, 72, 90,
        MARKET_CREATURE_SLOT_2_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(38, 218, 72, 90,
        MARKET_CREATURE_SLOT_3_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 218, 72, 90,
        MARKET_CREATURE_SLOT_4_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(204, 218, 72, 90,
        MARKET_CREATURE_SLOT_5_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 316, 72, 90,
        MARKET_CREATURE_SLOT_6_ID,
        "TPMrkSe4.pcx",
        widget::BITMAP_BORDER));

    m_creatureSlider = new slider(231, 490, 137, SLIDER_FRAME_SIZE, MARKET_SLIDER_ID,
        MARKET_INITIAL_SLIDER_STEPS, SellCreatureSlider, slider::BROWN);
    Widgets.push_back(m_creatureSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, MARKET_STATUS_TEXT_ID, font::CENTER_JUSTIFIED));

    button* okButton = new button(
        515, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, MARKET_COMMAND_ID,
        "iOk6432.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TSellCreatureWindow::~TSellCreatureWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// A town uses the player's marketplaces. The adventure map buildings
// all use the rate for five marketplaces.
static u8 g_tradeBackpackScroll;

// Towns share the game's stock. Each Black Market owns its stock.
static TArtifact* g_availableGoods;
static i32 leftResource;
static i32 g_numMarketplaces;
static i32 g_tradePane;
static i32 marketType;

static TBuyArtifactWindow* g_buyWindow = NULL;
static TSellArtifactWindow* g_artifactMerchantWindow;

// The right-hand selection is a resource, recipient or artifact.
static i32 bTradeMade;
static i32 rightResource;

// The three outputs of ComputeTradeRatios.
static i32 bLeftDenominated;
static i32 iMaxUnitsToTrade;
static i32 iTradeRatio;

static i32 tpX;
static i32 tpY;

// A selection of -1 indexes the zero before the seven resource values.
// Each resource is worth this much gold: 250 for wood and ore, 500 for
// the four rare resources. The artifact purchase table halves them and
// keeps gold at 1.
static u16 g_marketValues[NUM_RESOURCES + 1] = {
    0, 250, 500, 250, 500, 500, 500, 1
};
static u16 g_artifactMarketValues[NUM_RESOURCES + 1] = {
    0, 125, 250, 125, 250, 250, 250, 1
};

// The resource and creature rows end with the Y coordinate of the
// bottom label. The update loops use only the first seven positions.
//
// The left panel keeps the seven resources in rows of three, three and
// one, 74 x 70 cells 83 pixels apart across and 79 down. The right
// panel repeats it 288 pixels farther right. The creature rows follow
// the same pattern, with labels at y 191, 289 and 387.
//
//   x    37        120       203
//        +-------+ +-------+ +-------+   y 180
//        | wood  | |mercury| |  ore  |   value at y 230
//        +-------+ +-------+ +-------+
//        +-------+ +-------+ +-------+   y 259
//        | sulfur| |crystal| | gems  |   value at y 309
//        +-------+ +-------+ +-------+
//                  +-------+             y 338
//                  | gold  |             value at y 388
//                  +-------+
static i32 g_resourceValueWidgetY[NUM_RESOURCES + 1] = {
    230, 230, 230, 309, 309, 309, 388, 497
};
static i32 g_creatureRowY[armyGroup::ARMY_GROUP_SLOT_COUNT + 1] = {
    191, 191, 191, 289, 289, 289, 387, 518
};

// Only active marketplaces count, up to ten. The best creature rate
// starts at eight markets. Resources and artifacts need nine.
static void CountMarkets()
{
    g_numMarketplaces = 0;
    for (i32 i = 0; i < gpCurPlayer->numTowns; ++i) {
        if (gpGame->GetTown(gpCurPlayer->towns[i])->HasBuilding(MARKETPLACE_ID, true))
            ++g_numMarketplaces;
    }
    if (g_numMarketplaces > MARKETPLACE_COUNT_LIMIT)
        g_numMarketplaces = MARKETPLACE_COUNT_LIMIT;
}

void DoArtifactMerchants()
{
    if (gpTownManager->currTown->occupyingHero == eHeroNone) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[gpTownManager->currTown->townType]
                    [ARTIFACT_MERCHANTS_ID - SPECIAL_BUILDING_ID]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        return;
    }

    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    g_dealHero = gpGame->GetHero(
        gpTownManager->currTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_BUY;
    marketType = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

// The adventure map guild takes the visiting hero directly.
void DoFreelancersGuild(hero* inHero)
{
    g_availableGoods = gpGame->marketArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_dealHero = inHero;
    g_tradePane = MARKET_WINDOW_SELL_CREATURE;
    marketType = MARKET_SOURCE_FREELANCER;
    DoMarket();
}

void DoFreelancersGuild(const town* currentTown)
{
    if (currentTown->occupyingHero == eHeroNone) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[currentTown->townType]
                    [const_freelancers_guild - SPECIAL_BUILDING_ID]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        return;
    }

    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    g_dealHero = gpGame->GetHero(currentTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_SELL_CREATURE;
    marketType = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

void DoMarketplace()
{
    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    if (gpTownManager->currTown->occupyingHero == eHeroNone)
        g_dealHero = NULL;
    else
        g_dealHero = gpGame->GetHero(gpTownManager->currTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_TRADE;
    marketType = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

void DoTradingPost()
{
    g_availableGoods = gpGame->marketArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_tradePane = MARKET_WINDOW_TRADE;
    marketType = MARKET_SOURCE_TRADING_POST;
    DoMarket();
}

void DoBlackMarket(hero* inHero, TArtifact* blackArtifacts)
{
    g_dealHero = inHero;
    g_availableGoods = blackArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_tradePane = MARKET_WINDOW_BUY;
    marketType = MARKET_SOURCE_BLACK_MARKET;
    DoMarket();
}

// A tab closes the current dialog and passes the next pane in dialogReturn.
static void DoMarket()
{
    message msg;

    tpX = gScreen.originX + 0x64;
    tpY = gScreen.originY + 3;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);

    while (g_tradePane != MARKET_COMMAND_ID) {
        switch (g_tradePane) {
        case MARKET_WINDOW_TRADE:
            tradingPost = new TTradeResourceWindow(tpX, tpY);
            if (tradingPost == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            tradingPost->BroadcastMessage(msg);
            bTradeMade = 0;
            g_tradeBackpackScroll = 0;
            leftResource = -1;
            rightResource = -1;
            qtyToTrade = 0;
            tradingPost->Update(false);
            tradingPost->DoModal(false);
            delete tradingPost;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_GIVE: {
            g_giveResourcesDialog = new TGiveResourceWindow(tpX, tpY);
            if (g_giveResourcesDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_giveResourcesDialog->BroadcastMessage(msg);
            bTradeMade = 0;
            g_tradeBackpackScroll = 0;
            leftResource = -1;
            rightResource = -1;
            qtyToTrade = 0;
            g_giveResourcesDialog->m_recipientCount = 0;
            for (i32 i = 0; i < kNumPlayers; ++i) {
                if (i != giCurPlayer && gpGame->playerDead[i] == 0) {
                    g_giveResourcesDialog->m_slotPlayerColor[g_giveResourcesDialog->m_recipientCount] = i;
                    ++g_giveResourcesDialog->m_recipientCount;
                }
            }
            g_giveResourcesDialog->Update(false);
            g_giveResourcesDialog->DoModal(false);
            delete g_giveResourcesDialog;
            g_tradePane = gpWindowManager->dialogReturn;
            break;
        }

        case MARKET_WINDOW_BUY:
            g_buyWindow = new TBuyArtifactWindow(tpX, tpY);
            if (g_buyWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_buyWindow->BroadcastMessage(msg);
            bTradeMade = 0;
            g_tradeBackpackScroll = 0;
            leftResource = -1;
            rightResource = -1;
            qtyToTrade = 0;
            g_buyWindow->Update(false);
            g_buyWindow->DoModal(false);
            delete g_buyWindow;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_ARTIFACT:
            // The sale pane counts the backpack from its first place, so
            // a gap left by damaged data is closed first. The original
            // showed and sold an empty entry or skipped an artifact.
            if (g_dealHero)
                g_dealHero->compact_backpack();
            g_artifactMerchantWindow = new TSellArtifactWindow(tpX, tpY);
            if (g_artifactMerchantWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_artifactMerchantWindow->BroadcastMessage(msg);
            bTradeMade = 0;
            g_tradeBackpackScroll = 0;
            leftResource = -1;
            rightResource = -1;
            qtyToTrade = 0;
            g_artifactMerchantWindow->Update(false);
            g_artifactMerchantWindow->DoModal(false);
            delete g_artifactMerchantWindow;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_CREATURE:
            g_freelancersDialog = new TSellCreatureWindow(tpX, tpY);
            if (g_freelancersDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_freelancersDialog->BroadcastMessage(msg);
            bTradeMade = 0;
            g_tradeBackpackScroll = 0;
            leftResource = -1;
            rightResource = -1;
            qtyToTrade = 0;
            g_freelancersDialog->Update(false);
            g_freelancersDialog->DoModal(false);
            delete g_freelancersDialog;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        default:
            g_tradePane = MARKET_COMMAND_ID;
            break;
        }
    }
}

void TSellArtifactWindow::update_sell_artifact_widget(message& msg, i32 i)
{
    type_artifact artifact;
    if (i < kNumRoEArtifactSlots) {
        artifact = g_dealHero->get_artifact(TArtifactSlot(i));
    } else {
        i32 numInBackpack = g_dealHero->get_number_in_backpack(true);
        if (numInBackpack < MARKET_BACKPACK_SLOTS + 1)
            artifact = g_dealHero->get_backpack(i - kNumRoEArtifactSlots);
        else
            artifact = g_dealHero->get_backpack(
                (i + g_tradeBackpackScroll - kNumRoEArtifactSlots) % numInBackpack);
    }

    if (artifact.type == eArtifactNone) {
        msg.codeY = i + MARKET_ARTIFACT_ICON_FIRST_ID;
        BroadcastMessage(msg);
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = i + MARKET_ARTIFACT_ICON_FIRST_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        BroadcastMessage(msg);
        SetArtifactIcon(*this, msg.codeY, artifact);
    }
    if (leftResource == i)
        msg.codeX = widget::WIDGET_SET_STATUS;
    else
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.codeY = i + MARKET_ARTIFACT_SLOT_00_ID;
    msg.extra = widget::WIDGET_DRAWN;
}

void TTradeResourceWindow::SetWidgetOn(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TTradeResourceWindow::SetWidgetOff(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TTradeResourceWindow::SetWidgetDisabled(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TGiveResourceWindow::SetWidgetOn(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TGiveResourceWindow::SetWidgetOff(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TGiveResourceWindow::SetWidgetDisabled(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TBuyArtifactWindow::SetWidgetOn(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TBuyArtifactWindow::SetWidgetOff(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TBuyArtifactWindow::SetWidgetDisabled(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellArtifactWindow::SetWidgetOn(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellArtifactWindow::SetWidgetOff(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TSellArtifactWindow::SetWidgetDisabled(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellCreatureWindow::SetWidgetOn(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellCreatureWindow::SetWidgetOff(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TSellCreatureWindow::SetWidgetDisabled(i16 id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Each column shows the available amount or the exchange rate. The
// preview uses the same calculation as a deal, ignoring the maximum.
void TTradeResourceWindow::Update(bool bUpdate)
{
    message msg;
    i32 side;
    i32 i;
    i32 iTempTradeRatio;
    i32 bTempLeftDenominated;
    i32 iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (leftResource != -1 && rightResource != -1 &&
        leftResource != rightResource) {
        i32 rightQty, iLeftQty;
        const char* wordRight;
        const char* wordLeft;
        if (bLeftDenominated) {
            rightQty = 1;
            iLeftQty = iTradeRatio;
        } else {
            rightQty = iTradeRatio;
            iLeftQty = 1;
        }
        if (rightQty > 1)
            wordRight = (*GameText)[GENERAL_TEXT_UNITS];
        else
            wordRight = (*GameText)[GENERAL_TEXT_UNIT];
        if (iLeftQty > 1)
            wordLeft = (*GameText)[GENERAL_TEXT_UNITS];
        else
            wordLeft = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_RESOURCE_OFFER_FORMAT],
                iLeftQty, wordLeft, gResourceNames[rightResource],
                rightQty, wordRight, gResourceNames[leftResource]);
    } else {
        if (bTradeMade)
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    switch (marketType) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_MARKETPLACE]);
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(gText, (*GameText)[GENERAL_TEXT_TRADING_POST]);
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(gText, gQuickViewText[FREELANCERS_GUILD]);
        break;
    }
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (leftResource != -1 && rightResource != -1 &&
        leftResource != rightResource) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(MARKET_MAX_ID);
        SetWidgetOn(MARKET_OFFER_RESOURCE_ID);
        SetWidgetOn(MARKET_OFFER_TEXT_ID);
        SetWidgetOn(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOn(MARKET_RECEIVE_TEXT_ID);
        m_resourceSlider->enable(true);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetDisabled(MARKET_MAX_ID);
        SetWidgetOff(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOff(MARKET_OFFER_TEXT_ID);
        SetWidgetOff(MARKET_OFFER_RESOURCE_ID);
        SetWidgetOff(MARKET_RECEIVE_TEXT_ID);
        m_resourceSlider->SetState(0);
        SetWidgetDisabled(MARKET_SLIDER_ID);
    }

    if (marketType == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        marketType == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != eTownTower &&
         gpTownManager->currTown->townType != eTownDungeon) ||
        !gpTownManager->currTown->HasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    if (marketType == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        marketType == MARKET_SOURCE_FREELANCER ||
        gpTownManager->currTown->townType != eTownStronghold ||
        !gpTownManager->currTown->HasBuilding(const_freelancers_guild, false)) {
        SetWidgetOff(MARKET_TAB_SELL_CREATURE_ID);
    } else {
        SetWidgetOn(MARKET_TAB_SELL_CREATURE_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (leftResource != -1 && rightResource != -1 &&
            leftResource != rightResource) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = leftResource;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (bLeftDenominated)
                    sprintf(gText, "%d",
                            qtyToTrade);
                else
                    sprintf(gText, "%d",
                            qtyToTrade * iTradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = rightResource;
                BroadcastMessage(msg);
                if (bLeftDenominated)
                    sprintf(gText, "%d",
                            qtyToTrade * iTradeRatio);
                else
                    sprintf(gText, "%d",
                            qtyToTrade);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = MARKET_SELL_ICON_FIRST_ID + i;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                BroadcastMessage(msg);
                msg.extra = reinterpret_cast<intptr_t>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                sprintf(gText, "%d", gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                if (leftResource == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = MARKET_BUY_ICON_FIRST_ID + i;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (leftResource != -1) {
                    if (leftResource == i) {
                        sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_NOT_AVAILABLE]);
                    } else {
                        ComputeTradeRatios(leftResource, i,
                            &iTempTradeRatio, &bTempLeftDenominated,
                            &iTempMaxUnitsToTrade);
                        if (bTempLeftDenominated || iTempTradeRatio == 1)
                            sprintf(gText, "%d", iTempTradeRatio);
                        else
                            sprintf(gText, "1/%d", iTempTradeRatio);
                    }
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);
                if (rightResource == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true);
}

void TGiveResourceWindow::Update(bool bUpdate)
{
    message msg;
    i32 side;
    i32 row;
    msg.id = MESSAGE_WIDGET;

    if (leftResource != -1 && rightResource != -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_RESOURCE_FORMAT],
                gResourceNames[leftResource],
                gColors[
                    m_slotPlayerColor[rightResource]]);
    } else {
        if (bTradeMade)
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_GIVE_MORE_PROMPT]);
        else
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_GIVE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    switch (marketType) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_MARKETPLACE]);
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(gText, (*GameText)[GENERAL_TEXT_TRADING_POST]);
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(gText, gQuickViewText[FREELANCERS_GUILD]);
        break;
    }
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_PLAYERS]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (leftResource != -1 && rightResource != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(MARKET_OFFER_TEXT_ID);
        SetWidgetOn(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOn(MARKET_MAX_ID);
        SetWidgetOn(MARKET_OFFER_RESOURCE_ID);
        SetWidgetOn(MARKET_RECIPIENT_ID);
        m_resourceSlider->enable(true);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(MARKET_OFFER_TEXT_ID);
        SetWidgetOff(MARKET_RECEIVE_TEXT_ID);
        SetWidgetDisabled(MARKET_MAX_ID);
        SetWidgetOff(MARKET_OFFER_RESOURCE_ID);
        SetWidgetOff(MARKET_RECIPIENT_ID);
        m_resourceSlider->SetState(0);
        SetWidgetDisabled(MARKET_SLIDER_ID);
    }

    if (marketType == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        marketType == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != eTownTower &&
         gpTownManager->currTown->townType != eTownDungeon) ||
        !gpTownManager->currTown->HasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (leftResource != -1 && rightResource != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = leftResource;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (bLeftDenominated)
                    sprintf(gText,
                            "%d",
                            qtyToTrade);
                else
                    sprintf(gText,
                            "%d",
                            qtyToTrade * iTradeRatio);
            } else {
                msg.extra = m_slotPlayerColor[rightResource];
                msg.codeY = MARKET_RECIPIENT_ID;
                BroadcastMessage(msg);
                strcpy(gText,
                       gColors[
                           m_slotPlayerColor[rightResource]]);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            BroadcastMessage(msg);
        }

        // Side 0 walks resources, side 1 the recipient slots (up to seven
        // other players, the same bound).
        for (row = 0; row < NUM_RESOURCES; ++row) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = row + MARKET_SELL_ICON_FIRST_ID;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + row;
                BroadcastMessage(msg);
                msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                BroadcastMessage(msg);

                msg.extra = reinterpret_cast<intptr_t>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                sprintf(gText, "%d", gpCurPlayer->resources[row]);
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[row];
                BroadcastMessage(msg);

                if (leftResource == row)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_SELL_WOOD_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                if (row < m_recipientCount) {
                    strcpy(gText,
                           gColors[m_slotPlayerColor[row]]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = row + MARKET_RIGHT_LABEL_FIRST_ID;
                    msg.extra = reinterpret_cast<intptr_t>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = row + MARKET_CREST_FIRST_ID;
                    msg.extra = m_slotPlayerColor[row];
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);
                } else {
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = row + MARKET_RIGHT_LABEL_FIRST_ID;
                    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);
                    msg.codeY = row + MARKET_CREST_FIRST_ID;
                    BroadcastMessage(msg);
                }

                msg.extra = widget::WIDGET_ACTIVE;
                msg.codeY = GIVE_RECIPIENT_SLOT_0_ID + row;
                BroadcastMessage(msg);

                if (rightResource == row)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = GIVE_RECIPIENT_SLOT_0_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true);
}

// HD+: in the market of a town the hero of another player (an ally's
// visiting hero) neither trades nor gives resources: the two tabs are
// hidden.
static void HideTabsForAnotherPlayersHero(heroWindow* window)
{
    if (!gHDOptions.active || !gHDOptions.hdPlus || !gpTownManager
        || !gpTownManager->currTown || !g_dealHero
        || g_dealHero->playerOwner == gpTownManager->currTown->playerOwner)
        return;
    const i32 hidden =
        widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN | widget::WIDGET_DIMMED_NODRAW;
    window->WidgetClearStatus(MARKET_TAB_TRADE_ID, hidden);
    window->WidgetClearStatus(MARKET_TAB_GIVE_ID, hidden);
}

// The right column quotes each available artifact in the resource
// selected on the left.
void TBuyArtifactWindow::Update(bool bUpdate)
{
    HideTabsForAnotherPlayersHero(this);
    message msg;
    i32 col;
    i32 i;
    i32 iTempTradeRatio;
    i32 bTempLeftDenominated;
    i32 iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (leftResource != -1 && rightResource != -1) {
        const i32 iLeftQty = bLeftDenominated ? 1 : iTradeRatio;
        const char* word;
        if (iLeftQty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_BUY_ARTIFACT_FORMAT],
                akArtifactTraits[g_availableGoods[rightResource]].m_name,
                iLeftQty, word, gResourceNames[leftResource]);
    } else {
        if (bTradeMade)
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    switch (marketType) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, gSpecialBuildingNames[eTownTower]
                          [ARTIFACT_MERCHANTS_ID - SPECIAL_BUILDING_ID]);
        break;
    case MARKET_SOURCE_BLACK_MARKET:
        sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_BLACK_MARKET]);
        break;
    }

    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (leftResource != -1 && rightResource != -1) {
        if (qtyToTrade != 0) {
            SetWidgetOn(MARKET_DEAL_ID);
        } else {
            SetWidgetDisabled(MARKET_DEAL_ID);
        }
        SetWidgetOn(MARKET_OFFER_TEXT_ID);
        SetWidgetOn(MARKET_OFFER_RESOURCE_ID);
        SetWidgetOn(MARKET_RECEIVE_ARTIFACT_ID);
        SetWidgetOn(MARKET_RECEIVE_TEXT_ID);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(MARKET_OFFER_TEXT_ID);
        SetWidgetOff(MARKET_RECEIVE_ARTIFACT_ID);
        SetWidgetOff(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOff(MARKET_OFFER_RESOURCE_ID);
    }

    if (marketType == MARKET_SOURCE_BLACK_MARKET ||
        marketType == MARKET_SOURCE_FREELANCER) {
        SetWidgetOff(MARKET_TAB_TRADE_ID);
        SetWidgetOff(MARKET_TAB_GIVE_ID);
        SetWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_TRADE_ID);
        SetWidgetOn(MARKET_TAB_GIVE_ID);
        SetWidgetOn(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (col = 0; col < 2; ++col) {
        if (leftResource != -1 && rightResource != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (col == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = leftResource;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (bLeftDenominated)
                    sprintf(gText, "%d",
                            qtyToTrade);
                else
                    sprintf(gText, "%d",
                            qtyToTrade * iTradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_ARTIFACT_ID;
                msg.extra = g_availableGoods[rightResource];
                BroadcastMessage(msg);
                sprintf(gText, "%d",
                        qtyToTrade);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            // Both columns share the quantity-text broadcast.
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (col == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = MARKET_SELL_ICON_FIRST_ID + i;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                BroadcastMessage(msg);
                msg.extra = reinterpret_cast<intptr_t>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                sprintf(gText, "%d", gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                if (leftResource == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                if (g_availableGoods[i] != eArtifactNone) {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.codeY = MARKET_STOCK_ICON_FIRST_ID + i;
                    BroadcastMessage(msg);
                    msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                    BroadcastMessage(msg);
                    msg.extra = widget::WIDGET_ACTIVE;
                    msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    BroadcastMessage(msg);
                    if (leftResource != -1) {
                        ComputeTradeRatios(leftResource, i,
                            &iTempTradeRatio, &bTempLeftDenominated,
                            &iTempMaxUnitsToTrade);
                        sprintf(gText, "1/%d", iTempTradeRatio);
                    } else {
                        sprintf(gText, "");
                    }
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                    msg.extra = reinterpret_cast<intptr_t>(gText);
                    BroadcastMessage(msg);
                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = MARKET_STOCK_ICON_FIRST_ID + i;
                    msg.extra = g_availableGoods[i];
                    BroadcastMessage(msg);
                } else {
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = MARKET_STOCK_ICON_FIRST_ID + i;
                    BroadcastMessage(msg);
                    msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                    BroadcastMessage(msg);
                    msg.extra = widget::WIDGET_ACTIVE;
                    msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    BroadcastMessage(msg);
                }
                if (rightResource == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true);
}

bool TSellArtifactWindow::HasHDSellPane()
{
    return gHDOptions.active && (kHDArtifactMerchantExtensions & HD_MERCHANT_SALE);
}

// The fifth miscellaneous slot's icon and frame, as
// update_sell_artifact_widget sets the other places.
void TSellArtifactWindow::UpdateMisc5Place()
{
    const type_artifact artifact = g_dealHero->get_artifact(eArtifactSlotMisc5);
    if (artifact.type == eArtifactNone) {
        WidgetClearStatus(MARKET_MISC5_ICON_ID, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        WidgetClearStatus(MARKET_MISC5_SLOT_ID, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        return;
    }
    WidgetSetStatus(MARKET_MISC5_SLOT_ID, widget::WIDGET_ACTIVE);
    WidgetSetStatus(MARKET_MISC5_ICON_ID, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    SetArtifactIcon(*this, MARKET_MISC5_ICON_ID, artifact);
    if (leftResource == MARKET_MISC5_OFFER)
        WidgetSetStatus(MARKET_MISC5_SLOT_ID, widget::WIDGET_DRAWN);
    else
        WidgetClearStatus(MARKET_MISC5_SLOT_ID, widget::WIDGET_DRAWN);
}

// After a sale from a backpack place the artifact that moved into the
// place is offered at once, for the same resource, so that Deal sells
// it next. A strip of five or fewer artifacts goes back to its start.
bool TSellArtifactWindow::OfferNextFromBackpack(i32 soldOffer)
{
    const i32 count = g_dealHero->get_number_in_backpack(true);
    if (!HasHDSellPane() || soldOffer < kNumRoEArtifactSlots
        || soldOffer >= MARKET_ARTIFACT_SLOTS || count == 0)
        return false;
    if (count <= MARKET_BACKPACK_SLOTS)
        g_tradeBackpackScroll = 0;
    if (soldOffer - kNumRoEArtifactSlots >= count)
        return false;
    leftResource = soldOffer;
    SetupNewTrade();
    Update(true);
    return true;
}

void TSellArtifactWindow::Update(bool bUpdate)
{
    HideTabsForAnotherPlayersHero(this);
    message msg;
    i32 side;
    i32 i;
    i32 iTempTradeRatio;
    i32 bTempLeftDenominated;
    i32 iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (leftResource != -1 && rightResource != -1) {
        const i32 iRightQty = bLeftDenominated ? iTradeRatio : 1;
        i32 art;
        const char* word;
        if (leftResource == MARKET_MISC5_OFFER) {
            art = g_dealHero->get_artifact(eArtifactSlotMisc5).type;
        } else if (leftResource < kNumRoEArtifactSlots) {
            art = g_dealHero->get_artifact(TArtifactSlot(leftResource)).type;
        } else {
            // Retail bug: the backpack can have gaps. Put one artifact into
            // the third backpack slot and leave the first two empty.
            // SetRolloverText does the same, so the game crashes as soon as
            // the mouse is over the artifact. With artifacts in the first
            // and third slot, choosing the third names and sells the first.
            art = g_dealHero->get_backpack(
                (leftResource + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                % g_dealHero->get_number_in_backpack(true)).type;
        }
        if (iRightQty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_SELL_ARTIFACT_FORMAT],
                iRightQty, word,
                gResourceNames[rightResource], akArtifactTraits[art].m_name);
    } else if (bTradeMade) {
        sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
    } else {
        sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[eTownTower]
                      [ARTIFACT_MERCHANTS_ID - SPECIAL_BUILDING_ID]);
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ARTIFACTS_FORMAT], g_dealHero->get_name());
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (leftResource != -1 && rightResource != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(MARKET_OFFER_TEXT_ID);
        SetWidgetOn(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOn(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOn(MARKET_OFFER_ARTIFACT_ID);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(MARKET_OFFER_TEXT_ID);
        SetWidgetOff(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOff(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOff(MARKET_OFFER_ARTIFACT_ID);
    }

    if (g_dealHero->get_number_in_backpack(true) < MARKET_BACKPACK_SLOTS + 1) {
        SetWidgetDisabled(MARKET_ARTIFACT_LEFT_ARROW_ID);
        SetWidgetDisabled(MARKET_ARTIFACT_RIGHT_ARROW_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (leftResource != -1 && rightResource != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                type_artifact offered;
                if (leftResource == MARKET_MISC5_OFFER) {
                    offered = g_dealHero->get_artifact(eArtifactSlotMisc5);
                } else if (leftResource < kNumRoEArtifactSlots) {
                    offered = g_dealHero->get_artifact(TArtifactSlot(leftResource));
                } else {
                    offered = g_dealHero->get_backpack(
                        (leftResource + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                        % g_dealHero->get_number_in_backpack(true));
                }
                SetArtifactIcon(*this, MARKET_OFFER_ARTIFACT_ID, offered);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (bLeftDenominated)
                    sprintf(gText, "%d", qtyToTrade);
                else
                    sprintf(gText, "%d",
                            qtyToTrade * iTradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = rightResource;
                BroadcastMessage(msg);
                if (bLeftDenominated)
                    sprintf(gText, "%d",
                            qtyToTrade * iTradeRatio);
                else
                    sprintf(gText, "%d", qtyToTrade);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (side == 1) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = i + MARKET_BUY_ICON_FIRST_ID;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = i + MARKET_RIGHT_LABEL_FIRST_ID;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = i + MARKET_RIGHT_LABEL_FIRST_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (leftResource != -1) {
                    ComputeTradeRatios(leftResource, i,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    sprintf(gText, "%d",
                            iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);
                if (rightResource == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
        if (side == 0) {
            for (i = 0; i < MARKET_ARTIFACT_SLOTS; ++i) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_ARTIFACT_SLOT_00_ID + i;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                update_sell_artifact_widget(msg, i);
                BroadcastMessage(msg);
            }
            if (HasHDSellPane())
                UpdateMisc5Place();
        }
    }

    if (bUpdate)
        DrawWindow(true);
}

void TSellCreatureWindow::Update(bool bUpdate)
{
    HideTabsForAnotherPlayersHero(this);
    message msg;
    i32 side;
    i32 row;
    i32 iTempTradeRatio;
    i32 bTempLeftDenominated;
    i32 iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (leftResource != -1 && rightResource != -1) {
        i32 iRightQty, iLeftQty;
        if (bLeftDenominated) {
            iRightQty = 1;
            iLeftQty = iTradeRatio;
        } else {
            iRightQty = iTradeRatio;
            iLeftQty = 1;
        }
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_SELL_CREATURE_FORMAT], iLeftQty,
                iLeftQty > 1 ? (*GameText)[GENERAL_TEXT_UNITS]
                             : (*GameText)[GENERAL_TEXT_UNIT],
                gResourceNames[rightResource], iRightQty,
                iRightQty > 1
                    ? akCreatureTypeTraits[
                          g_dealHero->heroArmy.armies[leftResource]]
                          .m_plural_name
                    : akCreatureTypeTraits[
                          g_dealHero->heroArmy.armies[leftResource]]
                          .m_name);
    } else {
        if (bTradeMade)
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, "%s", (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[eTownStronghold]
                      [const_freelancers_guild - SPECIAL_BUILDING_ID]);
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT], g_dealHero->get_name());
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (leftResource != -1 && rightResource != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(MARKET_MAX_ID);
        SetWidgetOn(MARKET_OFFER_TEXT_ID);
        SetWidgetOn(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOn(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOn(MARKET_OFFER_CREATURE_ID);
        m_creatureSlider->enable(true);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetDisabled(MARKET_MAX_ID);
        SetWidgetOff(MARKET_OFFER_TEXT_ID);
        SetWidgetOff(MARKET_RECEIVE_RESOURCE_ID);
        SetWidgetOff(MARKET_RECEIVE_TEXT_ID);
        SetWidgetOff(MARKET_OFFER_CREATURE_ID);
        m_creatureSlider->SetState(0);
        SetWidgetDisabled(MARKET_SLIDER_ID);
    }

    if (marketType == MARKET_SOURCE_FREELANCER) {
        SetWidgetOff(MARKET_TAB_TRADE_ID);
        SetWidgetOff(MARKET_TAB_GIVE_ID);
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
        SetWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (leftResource != -1 && rightResource != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_CREATURE_ID;
                msg.extra = g_dealHero->heroArmy.armies[leftResource]
                    + CREATURE_PORTRAIT_FIRST_FRAME;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (bLeftDenominated)
                    sprintf(gText,
                            "%d",
                            qtyToTrade);
                else
                    sprintf(gText,
                            "%d",
                            qtyToTrade * iTradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = rightResource;
                BroadcastMessage(msg);
                if (bLeftDenominated)
                    sprintf(gText,
                            "%d",
                            qtyToTrade * iTradeRatio);
                else
                    sprintf(gText,
                            "%d",
                            qtyToTrade);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
            }
            BroadcastMessage(msg);
        }

        // The seven army slots line up with the seven resources.
        for (row = 0; row < NUM_RESOURCES; ++row) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_CREATURE_SLOT_0_ID + row;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);

                if (g_dealHero->heroArmy.numTroops[row] == 0) {
                    msg.codeY = row + MARKET_CREATURE_ICON_FIRST_ID;
                    BroadcastMessage(msg);
                    msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                } else {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widget::WIDGET_ACTIVE;
                    BroadcastMessage(msg);

                    msg.codeY = row + MARKET_CREATURE_ICON_FIRST_ID;
                    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                    BroadcastMessage(msg);

                    msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = row + MARKET_CREATURE_ICON_FIRST_ID;
                    msg.extra = g_dealHero->heroArmy.armies[row]
                        + CREATURE_PORTRAIT_FIRST_FRAME;
                    BroadcastMessage(msg);

                    sprintf(gText,
                            "%d",
                            g_dealHero->heroArmy.numTroops[row]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                    msg.extra = reinterpret_cast<intptr_t>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_Y;
                    msg.extra = g_creatureRowY[row];
                }
                BroadcastMessage(msg);

                if (leftResource == row)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_CREATURE_SLOT_0_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = row + MARKET_BUY_ICON_FIRST_ID;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + row;
                BroadcastMessage(msg);
                msg.codeY = row + MARKET_RIGHT_LABEL_FIRST_ID;
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + MARKET_RIGHT_LABEL_FIRST_ID;
                msg.extra = reinterpret_cast<intptr_t>(gText);
                if (leftResource != -1) {
                    ComputeTradeRatios(leftResource, row,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    if (bTempLeftDenominated || iTempTradeRatio == 1)
                        sprintf(gText,
                                "%d",
                                iTempTradeRatio);
                    else
                        sprintf(gText,
                                "1/%d",
                                iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);

                if (rightResource == row)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_BUY_WOOD_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true);
}

// The ratio functions use the table directly.
i32 get_market_value(EGameResource resource)
{
    return g_marketValues[resource + 1];
}

// With two marketplaces, wood trades at 15 percent of its 250 gold
// value. One mercury (500 gold) works out to 13 1/3 wood. The AI
// pays 14 here. The trade window below rounds to the nearest unit
// and asks for 13.
double get_trade_ratio(EGameResource source, EGameResource dest, double efficiency)
{
    double result = static_cast<double>(g_marketValues[dest + 1])
                 / (static_cast<double>(g_marketValues[source + 1]) * efficiency);
    if (result >= 1.0)
        result = static_cast<double>(static_cast<i32>(result + 0.999));
    else
        result = 1.0 / static_cast<double>(static_cast<i32>(1.0 / result));
    return result;
}

void TTradeResourceWindow::ComputeTradeRatios(i32 inLeftResource,
    i32 inRightResource, i32* iInTradeRatio, i32* bInLeftDenominated,
    i32* iInMaxUnitsToTrade)
{
    float leftValue = static_cast<float>(g_marketValues[inLeftResource + 1])
        * fTradingPostEfficency[g_numMarketplaces];
    float rightValue = static_cast<float>(g_marketValues[inRightResource + 1]);
    float ratio = rightValue / leftValue;
    if (ratio >= 1.0f) {
        *bInLeftDenominated = 0;
        *iInTradeRatio = static_cast<i32>(ratio + 0.5);
        *iInMaxUnitsToTrade =
            gpCurPlayer->resources[inLeftResource] / *iInTradeRatio;
    } else {
        *bInLeftDenominated = 1;
        *iInTradeRatio = static_cast<i32>(1.0f / ratio + 0.5);
        *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource];
    }
}

void TGiveResourceWindow::ComputeTradeRatios(i32 inLeftResource,
    i32 inRightResource, i32* iInTradeRatio, i32* bInLeftDenominated,
    i32* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    *iInTradeRatio = 1;
    *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource];
}

// A remembered Black Market offer uses the same table and rounding as
// the purchase dialog. Looking up an offer never changes the active deal.
i32 artifactOfferPrice(TArtifact item, i32 resource, i32 markets)
{
    if (u32(item)>=kNumArtifactTypes || u32(resource)>=NUM_RESOURCES ||
        u32(markets)>MARKETPLACE_COUNT_LIMIT)
        return 0;
    float leftValue = static_cast<float>(g_artifactMarketValues[resource + 1]) * fArtifactEfficency[markets];
    float artifactValue = static_cast<float>(akArtifactTraits[item].m_cost);
    if (leftValue <= 0.0f || artifactValue <= 0.0f)
        return 0;
    float ratio = artifactValue / leftValue;
    return static_cast<i32>(ratio + 0.5);
}

void TBuyArtifactWindow::ComputeTradeRatios(i32 inLeftResource,
    i32 inRightResource, i32* iInTradeRatio, i32* bInLeftDenominated,
    i32* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    *iInTradeRatio = u32(inRightResource)<MARKET_ARTIFACT_COUNT ?
        artifactOfferPrice(g_availableGoods[inRightResource],inLeftResource,g_numMarketplaces) : 0;
    *iInMaxUnitsToTrade = *iInTradeRatio ? gpCurPlayer->resources[inLeftResource] / *iInTradeRatio : 0;
}

void TSellArtifactWindow::ComputeTradeRatios(i32 inLeftResource, i32 inRightResource, i32* iInTradeRatio, i32* bInLeftDenominated, i32* iInMaxUnitsToTrade)
{
    float leftValue;
    float marketValue;
    float result;
    type_artifact artifact;
    const i32 numInBackpack = g_dealHero->get_number_in_backpack(true);
    if (inLeftResource == MARKET_MISC5_OFFER)
        artifact = g_dealHero->get_artifact(eArtifactSlotMisc5);
    else if (inLeftResource < kNumRoEArtifactSlots)
        artifact = g_dealHero->get_artifact(TArtifactSlot(inLeftResource));
    else if (gHDOptions.hdPlus && numInBackpack > 0)
        // HD+ prices the artifact shown and sold.
        artifact = g_dealHero->get_backpack(
            (inLeftResource + g_tradeBackpackScroll - kNumRoEArtifactSlots)
            % numInBackpack);
    else
        // Retail bug: The price ignores the scroll offset, even though
        // the display and the sale both use the visible backpack slot.
        //
        // Six artifacts, scrolled forward one place
        //
        //     visible slot   18 19 20 21 22
        //     shown and sold  B  C  D  E  F
        //     priced          A  B  C  D  E
        // ERA takes the visible artifact ("artefact merchant fix.dll",
        // 0x5EC7F5).
        artifact = g_dealHero->get_backpack(Era::plugins()
            ? (inLeftResource + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                  % std::max(1, i32(g_dealHero->get_number_in_backpack(true)))
            : inLeftResource - kNumRoEArtifactSlots);

    leftValue =
        static_cast<float>(akArtifactTraits[artifact.type].m_cost)
        * fArtifactEfficency[g_numMarketplaces];
    marketValue =
        static_cast<float>(g_marketValues[inRightResource + 1]);
    result = leftValue / marketValue;
    if (result < 1.0f)
        result = 1.0f;

    *bInLeftDenominated = 1;
    *iInTradeRatio = static_cast<i32>(result + 0.5);
    *iInMaxUnitsToTrade = 1;
}

// A trade exchanges several creatures for one resource unit or one
// creature for several units. Keep one creature in the last stack.
void TSellCreatureWindow::ComputeTradeRatios(i32 inLeftResource, i32 inRightResource, i32* iInTradeRatio, i32* bInLeftDenominated, i32* iInMaxUnitsToTrade)
{
    float denominator = static_cast<float>(akCreatureTypeTraits[
                            g_dealHero->heroArmy.armies[inLeftResource]].cost[GOLD])
                      * fCreatureEfficency[g_numMarketplaces];
    float marketValue = static_cast<float>(g_marketValues[inRightResource + 1]);
    float ratio = marketValue / denominator;
    if (ratio >= 1.0f) {
        *bInLeftDenominated = 0;
        *iInTradeRatio = static_cast<i32>(ratio + 0.5);
        if (g_dealHero->heroArmy.GetNumArmies() == 1)
            *iInMaxUnitsToTrade =
                (g_dealHero->heroArmy.numTroops[inLeftResource] - 1) / *iInTradeRatio;
        else
            *iInMaxUnitsToTrade =
                g_dealHero->heroArmy.numTroops[inLeftResource] / *iInTradeRatio;
    } else {
        if (ratio == 0.0f) {
            *bInLeftDenominated = 1;
            *iInTradeRatio = 0;
            *iInMaxUnitsToTrade = 0;
        } else {
            *bInLeftDenominated = 1;
            *iInTradeRatio = static_cast<i32>(1.0f / ratio + 0.5);
            if (g_dealHero->heroArmy.GetNumArmies() == 1)
                *iInMaxUnitsToTrade =
                    g_dealHero->heroArmy.numTroops[inLeftResource] - 1;
            else
                *iInMaxUnitsToTrade =
                    g_dealHero->heroArmy.numTroops[inLeftResource];
        }
    }
}

void TTradeResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(leftResource, rightResource,
        &iTradeRatio, &bLeftDenominated, &iMaxUnitsToTrade);
    m_resourceSlider->SetResolution(iMaxUnitsToTrade + 1);
    qtyToTrade = 0;
}

void TGiveResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(leftResource, rightResource,
        &iTradeRatio, &bLeftDenominated, &iMaxUnitsToTrade);
    m_resourceSlider->SetResolution(iMaxUnitsToTrade + 1);
    qtyToTrade = 0;
}

void TBuyArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(leftResource, rightResource,
        &iTradeRatio, &bLeftDenominated, &iMaxUnitsToTrade);
    if (gpCurPlayer->resources[leftResource] >= iTradeRatio)
        qtyToTrade = 1;
    else
        qtyToTrade = 0;
}

void TSellArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(leftResource, rightResource,
        &iTradeRatio, &bLeftDenominated, &iMaxUnitsToTrade);
    qtyToTrade = 1;
}

void TSellCreatureWindow::SetupNewTrade()
{
    ComputeTradeRatios(leftResource, rightResource,
        &iTradeRatio, &bLeftDenominated, &iMaxUnitsToTrade);
    m_creatureSlider->SetResolution(iMaxUnitsToTrade + 1);
    qtyToTrade = 0;
}

void TSellArtifactWindow::UpdateMarketBackpack()
{
    i32 k = 0;
    i32 numInBackpack = g_dealHero->get_number_in_backpack(true);
    while (k < MARKET_BACKPACK_SLOTS && k < numInBackpack) {
        SetArtifactIcon(*this, k + MARKET_BACKPACK_ICON_FIRST_ID,
                        g_dealHero->get_backpack(
                            (g_tradeBackpackScroll + k) % numInBackpack));
        k++;
    }
}

void TSellArtifactWindow::increment_backpack_start()
{
    i32 numInBackpack = g_dealHero->get_number_in_backpack(true);
    if (numInBackpack > MARKET_BACKPACK_SLOTS) {
        g_tradeBackpackScroll = static_cast<u8>(
            (g_tradeBackpackScroll + 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

void TSellArtifactWindow::decrement_backpack_start()
{
    i32 numInBackpack = g_dealHero->get_number_in_backpack(true);
    if (numInBackpack > MARKET_BACKPACK_SLOTS) {
        g_tradeBackpackScroll = static_cast<u8>(
            (g_tradeBackpackScroll + numInBackpack - 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

i32 TTradeResourceWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result != 0)
        return result;

    i32 exitFlag = 0;
    i32 updateFlag = 0;
    i32 slot;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID:
                slot = msg.codeY - MARKET_SELL_WOOD_ID;
                if (slot != leftResource) {
                    leftResource = slot;
                    updateFlag = 1;
                    if (rightResource != -1)
                        SetupNewTrade();
                }
                break;
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID:
                slot = msg.codeY - MARKET_BUY_WOOD_ID;
                if (slot != rightResource) {
                    rightResource = slot;
                    updateFlag = 1;
                    if (leftResource != -1)
                        SetupNewTrade();
                }
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (qtyToTrade == 0)
                    break;
                if (bLeftDenominated) {
                    gpCurPlayer->resources[rightResource] +=
                        qtyToTrade * iTradeRatio;
                    gpCurPlayer->resources[leftResource] -= qtyToTrade;
                } else {
                    gpCurPlayer->resources[leftResource] -=
                        qtyToTrade * iTradeRatio;
                    gpCurPlayer->resources[rightResource] += qtyToTrade;
                }
                bTradeMade = 1;
                leftResource = rightResource = -1;
                updateFlag = 1;
                break;
            case MARKET_MAX_ID:
                qtyToTrade = iMaxUnitsToTrade;
                m_resourceSlider->SetState(qtyToTrade);
                updateFlag = 1;
                break;
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
            case MARKET_TAB_SELL_CREATURE_ID:
                gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
                leftResource = rightResource = -1;
                updateFlag = 1;
                bTradeMade = 0;
                exitFlag = 1;
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TTradeResourceWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_BUY_WOOD_ID]);
        break;
    case MARKET_DEAL_ID: strcpy(gText, gResourceWindowHelp[0].Rollover); break;
    case MARKET_MAX_ID: strcpy(gText, gResourceWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gResourceWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gResourceWindowHelp[3].Rollover); break;
    case MARKET_TAB_SELL_CREATURE_ID: strcpy(gText, gResourceWindowHelp[4].Rollover); break;
    case MARKET_COMMAND_ID: strcpy(gText, gResourceWindowHelp[5].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// A gift updates the recipient's funds locally. A remote human player
// also gets a gift message.
i32 TGiveResourceWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result != 0)
        return result;

    i32 exitFlag = 0;
    i32 updateFlag = 0;
    i32 slot;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID:
                slot = msg.codeY - MARKET_SELL_WOOD_ID;
                if (slot != leftResource) {
                    leftResource = slot;
                    updateFlag = 1;
                    if (rightResource != -1)
                        SetupNewTrade();
                }
                break;
            case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
            case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
            case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
            case GIVE_RECIPIENT_SLOT_6_ID:
                slot = msg.codeY - GIVE_RECIPIENT_SLOT_0_ID;
                if (slot != rightResource) {
                    rightResource = slot;
                    updateFlag = 1;
                    if (leftResource != -1)
                        SetupNewTrade();
                }
                break;
            default:
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (qtyToTrade != 0) {
                    gpCurPlayer->resources[leftResource] -= qtyToTrade;
                    i32 dest = m_slotPlayerColor[rightResource];
                    gpGame->player[dest].resources[leftResource] += qtyToTrade;
                    if (gbRemoteOn && gpGame->player[dest].IsHuman()) {
                        CGiftMsg msg(gpGame->GetLocalPlayerGamePos(),
                                   leftResource, qtyToTrade);
                        TransmitRemoteData(&msg, dest, false, true);
                    }
                    bTradeMade = 1;
                    leftResource = rightResource = -1;
                    updateFlag = 1;
                }
                break;
            case MARKET_MAX_ID:
                qtyToTrade = iMaxUnitsToTrade;
                m_resourceSlider->SetState(qtyToTrade);
                updateFlag = 1;
                break;
            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
                leftResource = rightResource = -1;
                updateFlag = 1;
                bTradeMade = 0;
                exitFlag = 1;
                break;
            default:
                break;
            }
            break;

        default:
            break;
        }

        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;

    default:
        break;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TGiveResourceWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
    case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
    case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
    case GIVE_RECIPIENT_SLOT_6_ID:
        sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_FORMAT],
                gColors[m_slotPlayerColor[codeY - GIVE_RECIPIENT_SLOT_0_ID]]);
        break;
    case MARKET_DEAL_ID: strcpy(gText, gGiveResourceWindowHelp[0].Rollover); break;
    case MARKET_MAX_ID: strcpy(gText, gGiveResourceWindowHelp[1].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gGiveResourceWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gGiveResourceWindowHelp[3].Rollover); break;
    case MARKET_COMMAND_ID: strcpy(gText, gGiveResourceWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

i32 TBuyArtifactWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (Era::plugins() && result != MESSAGE_DISPATCH_FORWARD && msg.id == MESSAGE_WIDGET
        && msg.codeY == MARKET_BUYER_ID && msg.codeX != widget::WIDGET_DESELECT)
        HeroView(g_dealHero->id, true, true, msg.codeX == widget::WIDGET_RIGHT_SELECT);
    if (result)
        return result;

    i32 exitFlag = 0;
    i32 updateFlag = 0;
    i32 slot;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID:
                slot = msg.codeY - MARKET_SELL_WOOD_ID;
                if (slot != leftResource) {
                    leftResource = slot;
                    updateFlag = 1;
                    if (rightResource != -1)
                        SetupNewTrade();
                }
                break;

            case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
            case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
            case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
            case BUY_ARTIFACT_SLOT_6_ID:
                slot = msg.codeY - BUY_ARTIFACT_SLOT_0_ID;
                if (slot != rightResource) {
                    rightResource = slot;
                    updateFlag = 1;
                    if (leftResource != -1)
                        SetupNewTrade();
                }
                break;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
            case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
            case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
            case BUY_ARTIFACT_SLOT_6_ID: {
                slot = msg.codeY - BUY_ARTIFACT_SLOT_0_ID;
                type_artifact artifact(g_availableGoods[slot]);
                g_dealHero->ViewArtifact(artifact, 1);
                break;
            }
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (qtyToTrade == 0)
                    break;
                if (bLeftDenominated) {
                    gpCurPlayer->resources[rightResource] +=
                        qtyToTrade * iTradeRatio;
                } else {
                    gpCurPlayer->resources[leftResource] -=
                        qtyToTrade * iTradeRatio;
                    type_artifact artifact(
                        g_availableGoods[rightResource]);
                    g_dealHero->GiveArtifact(artifact);
                    g_availableGoods[rightResource] =
                        eArtifactNone;
                }
                bTradeMade = 1;
                leftResource = rightResource = -1;
                updateFlag = 1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_SELL_ARTIFACT_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                leftResource = rightResource = -1;
                updateFlag = 1;
                bTradeMade = 0;
                exitFlag = 1;
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TBuyArtifactWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
    case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
    case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
    case BUY_ARTIFACT_SLOT_6_ID: {
        TArtifact art =
            g_availableGoods[codeY - BUY_ARTIFACT_SLOT_0_ID];
        if (art == eArtifactNone)
            strcpy(gText, "");
        else
            strcpy(gText, akArtifactTraits[art].m_name);
        break;
    }
    case MARKET_DEAL_ID: strcpy(gText, gBuyArtifactWindowHelp[0].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gBuyArtifactWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gBuyArtifactWindowHelp[2].Rollover); break;
    case MARKET_TAB_SELL_ARTIFACT_ID: strcpy(gText, gBuyArtifactWindowHelp[3].Rollover); break;
    case MARKET_BUYER_ID:
        sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT], g_dealHero->get_name(),
                g_dealHero->get_class_name());
        break;
    case MARKET_COMMAND_ID: strcpy(gText, gBuyArtifactWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The spell book and war machines cannot be sold. Right-clicking a
// war machine still shows its details.
i32 TSellArtifactWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    // The wheel turns the backpack strip as its arrows do (HD edition).
    if (msg.id == MESSAGE_MOUSE_WHEEL && gHDOptions.active
        && (kHDArtifactMerchantExtensions & HD_MERCHANT_WHEEL)) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = msg.codeX > 0 ? MARKET_ARTIFACT_LEFT_ARROW_ID
                                  : MARKET_ARTIFACT_RIGHT_ARROW_ID;
        msg.codeX = widget::WIDGET_DESELECT;
        msg.qualifier = 0;
    }

    i32 exitFlag = 0;
    i32 updateFlag = 0;
    i32 slot;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID:
                slot = msg.codeY - MARKET_BUY_WOOD_ID;
                if (slot != rightResource) {
                    rightResource = slot;
                    updateFlag = 1;
                    if (leftResource != -1)
                        SetupNewTrade();
                }
                break;

            case MARKET_ARTIFACT_SLOT_00_ID: case MARKET_ARTIFACT_SLOT_01_ID:
            case MARKET_ARTIFACT_SLOT_02_ID: case MARKET_ARTIFACT_SLOT_03_ID:
            case MARKET_ARTIFACT_SLOT_04_ID: case MARKET_ARTIFACT_SLOT_05_ID:
            case MARKET_ARTIFACT_SLOT_06_ID: case MARKET_ARTIFACT_SLOT_07_ID:
            case MARKET_ARTIFACT_SLOT_08_ID: case MARKET_ARTIFACT_SLOT_09_ID:
            case MARKET_ARTIFACT_SLOT_10_ID: case MARKET_ARTIFACT_SLOT_11_ID:
            case MARKET_ARTIFACT_SLOT_12_ID: case MARKET_ARTIFACT_SLOT_18_ID:
            case MARKET_ARTIFACT_SLOT_19_ID: case MARKET_ARTIFACT_SLOT_20_ID:
            case MARKET_ARTIFACT_SLOT_21_ID: case MARKET_ARTIFACT_SLOT_22_ID:
                slot = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                if (slot != leftResource) {
                    leftResource = slot;
                    updateFlag = 1;
                    if (rightResource != -1)
                        SetupNewTrade();
                }
                break;

            case MARKET_MISC5_SLOT_ID:
                if (leftResource != MARKET_MISC5_OFFER) {
                    leftResource = MARKET_MISC5_OFFER;
                    updateFlag = true;
                    if (rightResource != MARKET_NO_SELECTION)
                        SetupNewTrade();
                }
                break;

            case MARKET_ARTIFACT_SLOT_13_ID: case MARKET_ARTIFACT_SLOT_14_ID:
            case MARKET_ARTIFACT_SLOT_15_ID: case MARKET_ARTIFACT_SLOT_16_ID:
            case MARKET_ARTIFACT_SLOT_17_ID:
                NormalDialog((*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                             NORMAL_DIALOG_DEFAULT);
                break;

            default:
                break;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case MARKET_ARTIFACT_SLOT_00_ID: case MARKET_ARTIFACT_SLOT_01_ID:
            case MARKET_ARTIFACT_SLOT_02_ID: case MARKET_ARTIFACT_SLOT_03_ID:
            case MARKET_ARTIFACT_SLOT_04_ID: case MARKET_ARTIFACT_SLOT_05_ID:
            case MARKET_ARTIFACT_SLOT_06_ID: case MARKET_ARTIFACT_SLOT_07_ID:
            case MARKET_ARTIFACT_SLOT_08_ID: case MARKET_ARTIFACT_SLOT_09_ID:
            case MARKET_ARTIFACT_SLOT_10_ID: case MARKET_ARTIFACT_SLOT_11_ID:
            case MARKET_ARTIFACT_SLOT_12_ID: case MARKET_ARTIFACT_SLOT_13_ID:
            case MARKET_ARTIFACT_SLOT_14_ID: case MARKET_ARTIFACT_SLOT_15_ID:
            case MARKET_ARTIFACT_SLOT_16_ID: case MARKET_ARTIFACT_SLOT_18_ID:
            case MARKET_ARTIFACT_SLOT_19_ID: case MARKET_ARTIFACT_SLOT_20_ID:
            case MARKET_ARTIFACT_SLOT_21_ID: case MARKET_ARTIFACT_SLOT_22_ID: {
                slot = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                type_artifact artifact;
                if (slot < kNumRoEArtifactSlots)
                    artifact = g_dealHero->get_artifact(TArtifactSlot(slot));
                else
                    artifact = g_dealHero->get_backpack(
                        (slot + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                        % g_dealHero->get_number_in_backpack(true));
                g_dealHero->ViewArtifact(artifact, 1);
                break;
            }
            case MARKET_MISC5_SLOT_ID:
                g_dealHero->ViewArtifact(g_dealHero->get_artifact(eArtifactSlotMisc5), true);
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (qtyToTrade == 0)
                    break;
                if (bLeftDenominated) {
                    gpCurPlayer->resources[rightResource] +=
                        qtyToTrade * iTradeRatio;
                    if (leftResource == MARKET_MISC5_OFFER)
                        g_dealHero->remove_artifact(eArtifactSlotMisc5);
                    else if (leftResource < kNumRoEArtifactSlots)
                        g_dealHero->remove_artifact(TArtifactSlot(leftResource));
                    else
                        g_dealHero->remove_backpack_artifact(
                            (g_tradeBackpackScroll + leftResource - kNumRoEArtifactSlots)
                            % g_dealHero->get_number_in_backpack(true));
                }
                if (OfferNextFromBackpack(leftResource))
                    return MESSAGE_DISPATCH_CONSUME;
                bTradeMade = 1;
                // Retail bug: the scroll position stays. With six artifacts,
                // scroll one place and sell one. The five left are shown
                // from the first slot, but a click on one of them offers and
                // sells the next.
                leftResource = rightResource = -1;
                updateFlag = 1;
                break;

            // Both arrows recompute the price only once an artifact is
            // selected. The original also recomputed it with no
            // selection and priced the artifact in slot -1.
            case MARKET_ARTIFACT_LEFT_ARROW_ID:
                decrement_backpack_start();
                updateFlag = 1;
                if (leftResource != MARKET_NO_SELECTION)
                    SetupNewTrade();
                break;

            case MARKET_ARTIFACT_RIGHT_ARROW_ID:
                increment_backpack_start();
                updateFlag = 1;
                if (leftResource != MARKET_NO_SELECTION)
                    SetupNewTrade();
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                leftResource = rightResource = -1;
                updateFlag = 1;
                bTradeMade = 0;
                exitFlag = 1;
                break;

            default:
                break;
            }
            break;

        default:
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        // In the HD edition the status line changes only while the
        // pointer is over the window.
        if (HasHDSellPane() && !Contains(msg.mouseX, msg.mouseY))
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TSellArtifactWindow::SetRolloverText(i32 codeY)
{
    i32 slot;
    type_artifact artifact;
    switch (codeY) {
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_BUY_WOOD_ID]);
        break;
    case MARKET_ARTIFACT_SLOT_00_ID: case MARKET_ARTIFACT_SLOT_01_ID:
    case MARKET_ARTIFACT_SLOT_02_ID: case MARKET_ARTIFACT_SLOT_03_ID:
    case MARKET_ARTIFACT_SLOT_04_ID: case MARKET_ARTIFACT_SLOT_05_ID:
    case MARKET_ARTIFACT_SLOT_06_ID: case MARKET_ARTIFACT_SLOT_07_ID:
    case MARKET_ARTIFACT_SLOT_08_ID: case MARKET_ARTIFACT_SLOT_09_ID:
    case MARKET_ARTIFACT_SLOT_10_ID: case MARKET_ARTIFACT_SLOT_11_ID:
    case MARKET_ARTIFACT_SLOT_12_ID: case MARKET_ARTIFACT_SLOT_13_ID:
    case MARKET_ARTIFACT_SLOT_14_ID: case MARKET_ARTIFACT_SLOT_15_ID:
    case MARKET_ARTIFACT_SLOT_16_ID: case MARKET_ARTIFACT_SLOT_17_ID:
    case MARKET_ARTIFACT_SLOT_18_ID: case MARKET_ARTIFACT_SLOT_19_ID:
    case MARKET_ARTIFACT_SLOT_20_ID: case MARKET_ARTIFACT_SLOT_21_ID:
    case MARKET_ARTIFACT_SLOT_22_ID:
        slot = codeY - MARKET_ARTIFACT_SLOT_00_ID;
        if (slot < kNumRoEArtifactSlots)
            artifact = g_dealHero->get_artifact(TArtifactSlot(slot));
        else
            artifact = g_dealHero->get_backpack(
                (slot + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                % g_dealHero->get_number_in_backpack(true));
        strcpy(gText, akArtifactTraits[artifact.type].m_name);
        break;
    case MARKET_MISC5_SLOT_ID:
        strcpy(gText, akArtifactTraits[g_dealHero->get_artifact(eArtifactSlotMisc5).type].m_name);
        break;
    case MARKET_DEAL_ID: strcpy(gText, gSellArtifactWindowHelp[0].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gSellArtifactWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gSellArtifactWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gSellArtifactWindowHelp[3].Rollover); break;
    case MARKET_COMMAND_ID: strcpy(gText, gSellArtifactWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

i32 TSellCreatureWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    i32 exitFlag = 0;
    i32 updateFlag = 0;
    i32 slot;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID:
                slot = msg.codeY - MARKET_BUY_WOOD_ID;
                if (slot != rightResource) {
                    rightResource = slot;
                    updateFlag = 1;
                    if (leftResource != -1)
                        SetupNewTrade();
                }
                break;

            case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
            case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
            case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
            case MARKET_CREATURE_SLOT_6_ID:
                slot = msg.codeY - MARKET_CREATURE_SLOT_0_ID;
                if (slot != leftResource) {
                    leftResource = slot;
                    updateFlag = 1;
                    if (rightResource != -1)
                        SetupNewTrade();
                }
                break;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
            case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
            case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
            case MARKET_CREATURE_SLOT_6_ID:
                slot = msg.codeY - MARKET_CREATURE_SLOT_0_ID;
                gpGame->ViewArmy(g_dealHero->heroArmy, slot,
                                 g_dealHero, NULL,
                                 VIEW_ARMY_X, VIEW_ARMY_Y, false, true);
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (qtyToTrade == 0)
                    break;
                if (bLeftDenominated) {
                    gpCurPlayer->resources[rightResource] +=
                        qtyToTrade * iTradeRatio;
                    g_dealHero->heroArmy.numTroops[leftResource] -=
                        qtyToTrade;
                } else {
                    g_dealHero->heroArmy.numTroops[leftResource] -=
                        qtyToTrade * iTradeRatio;
                    gpCurPlayer->resources[rightResource] +=
                        qtyToTrade;
                }
                if (g_dealHero->heroArmy.numTroops[leftResource] == 0)
                    g_dealHero->heroArmy.armies[leftResource] =
                        eCreatureNone;
                bTradeMade = 1;
                leftResource = rightResource = -1;
                updateFlag = 1;
                break;

            case MARKET_MAX_ID:
                qtyToTrade = iMaxUnitsToTrade;
                m_creatureSlider->SetState(qtyToTrade);
                updateFlag = 1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                leftResource = rightResource = -1;
                updateFlag = 1;
                bTradeMade = 0;
                exitFlag = 1;
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TSellCreatureWindow::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(gText, gResourceNames[codeY - MARKET_BUY_WOOD_ID]);
        break;
    case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
    case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
    case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
    case MARKET_CREATURE_SLOT_6_ID: {
        i32 slot = codeY - MARKET_CREATURE_SLOT_0_ID;
        sprintf(gText, "%s", GetArmyName(g_dealHero->heroArmy.armies[slot]));
        break;
    }
    case MARKET_DEAL_ID:
        strcpy(gText, gSellCreatureWindowHelp[0].Rollover);
        break;
    case MARKET_MAX_ID:
        strcpy(gText, gSellCreatureWindowHelp[1].Rollover);
        break;
    case MARKET_TAB_TRADE_ID:
        strcpy(gText, gSellCreatureWindowHelp[2].Rollover);
        break;
    case MARKET_TAB_GIVE_ID:
        strcpy(gText, gSellCreatureWindowHelp[3].Rollover);
        break;
    case MARKET_COMMAND_ID:
        strcpy(gText, gSellCreatureWindowHelp[4].Rollover);
        break;
    default:
        strcpy(gText, "");
        break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

bool DoKingdomMarketplace(town* currentTown)
{
    CountMarkets();
    if (g_numMarketplaces == 0)
        return false;
    g_availableGoods = gpGame->marketArtifacts;
    g_dealHero = NULL;
    if (currentTown && currentTown->HasBuilding(MARKETPLACE_ID, true)
        && currentTown->occupyingHero != eHeroNone)
        g_dealHero = gpGame->GetHero(currentTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_TRADE;
    marketType = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
    return true;
}
