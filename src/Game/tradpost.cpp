#include "va.h"

#include <stdio.h>
#include <string.h>

#include "tradpost.h"

#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "customcampaign.h"
#include "game.h"
#include "advmgr.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "netmsg.h"
#include "remote.h"
#include "slider.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"

static void DoMarket();

// DoMarket owns the active dialog. Each slider callback records the
// selected quantity before refreshing that dialog.
//
// Evidence: These four names and most uninitialized market statics
// below were fitted to .bss order. Original spellings are unknown.
// See docs/reference/link-layout.md.
DATA(0x006aaab0) static int g_selectedUnits;
DATA(0x006aaab4) static TTradeResourceWindow* g_resourceMarketDialog;
DATA(0x006aaa8c) static TGiveResourceWindow* g_giveResourcesDialog;
DATA(0x006aaabc) static TSellCreatureWindow* g_freelancersDialog;

// Dreamcast 0x181a34 and Mac 0x1e3560 put all three callbacks first.
// VC6 emits each after the constructor that takes its address.
VA(0x005e1600, 0x14)
DC_ADDRESS(0x181a34, 0x1a)
MAC_ADDRESS(0x1e3560, 0x30)
OD_ADDRESS(0x702c00, 0x25)
DC_LOC(74, 4)
static void TradeResourceSlider(int state, heroWindow* parent_window)
{
    g_selectedUnits = state;
    g_resourceMarketDialog->Update(true);
}

VA(0x005e3670, 0x14)
DC_ADDRESS(0x181a50, 0x1a)
MAC_ADDRESS(0x1e3590, 0x30)
OD_ADDRESS(0x7053f0, 0x25)
DC_LOC(80, 4)
static void GiveResourceSlider(int state, heroWindow* parent_window)
{
    g_selectedUnits = state;
    g_giveResourcesDialog->Update(true);
}

VA(0x005e9c60, 0x14)
DC_ADDRESS(0x181a6c, 0x1a)
MAC_ADDRESS(0x1e35c0, 0x30)
OD_ADDRESS(0x70db60, 0x25)
DC_LOC(86, 4)
static void SellCreatureSlider(int state, heroWindow* parent_window)
{
    g_selectedUnits = state;
    g_freelancersDialog->Update(true);
}

VA(0x005df5f0, 0x200c)
DC_ADDRESS(0x181a88, 0x1338)
MAC_ADDRESS(0x1e35f0, 0x3378)
OD_ADDRESS(0x7004c0, 0x1f66)
DC_LOC(93, 91)
TTradeResourceWindow::TTradeResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        DATA_COMPGEN(0x0068c53c, tradeResourcesBackground, "TPMrkReS.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, MARKET_OFFER_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, MARKET_RECEIVE_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(306, 520, 64, 32, MARKET_DEAL_ID,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 521, 64, 32, MARKET_TAB_GIVE_ID,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 451, 64, 32, MARKET_TAB_BUY_ARTIFACT_ID,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(515, 451, 64, 32, MARKET_TAB_SELL_CREATURE_ID,
        DATA_COMPGEN(0x0068c500, marketButton4Sprite, "TPMrkBu4.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(228, 520, 64, 32, MARKET_MAX_ID,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, MARKET_SELL_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, MARKET_BUY_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    m_resourceSlider = new slider(231, 490, 137, 16, MARKET_SLIDER_ID, 11,
        TradeResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_STATUS_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, KEYCODE_ENTER, widget::BUTTON);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005e1620, 0x21, SCALAR_DELETING_DTOR, TTradeResourceWindow)

VA(0x005e1650, 0x6B)
DC_ADDRESS(0x182dc0, 0x62)
MAC_ADDRESS(0x1e6968, 0xb0)
OD_ADDRESS(0x702c80, 0xa8)
DC_LOC(187, 5)
TTradeResourceWindow::~TTradeResourceWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005e16c0, 0x1fab)
DC_ADDRESS(0x182e24, 0x10a8)
MAC_ADDRESS(0x1e6a18, 0x3288)
OD_ADDRESS(0x702d60, 0x1ed0)
DC_LOC(196, 91)
TGiveResourceWindow::TGiveResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(151);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        DATA_COMPGEN(0x0068c56c, giveResourcesBackground, "TPMrkPtS.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(33, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, MARKET_OFFER_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(416, 451, 58, 64, MARKET_RECIPIENT_ID,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 517, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(317, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(306, 520, 64, 32, MARKET_DEAL_ID,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(515, 451, 64, 32, MARKET_TAB_TRADE_ID,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 451, 64, 32, MARKET_TAB_BUY_ARTIFACT_ID,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(228, 520, 64, 32, MARKET_MAX_ID,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, MARKET_SELL_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(333, 84, 58, 64, MARKET_CREST_FIRST_ID,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(416, 84, 58, 64, MARKET_CREST_FIRST_ID + 1,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        1, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(499, 84, 58, 64, MARKET_CREST_FIRST_ID + 2,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        2, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(333, 202, 58, 64, MARKET_CREST_FIRST_ID + 3,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        3, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(416, 202, 58, 64, MARKET_CREST_FIRST_ID + 4,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        4, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(499, 202, 58, 64, MARKET_CREST_FIRST_ID + 5,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        5, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(416, 320, 58, 64, MARKET_CREST_FIRST_ID + 6,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        6, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(328, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(328, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 387, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(326, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(492, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(326, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(492, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(409, 317, 72, 91,
        GIVE_RECIPIENT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), widget::BITMAP_BORDER));

    m_resourceSlider = new slider(231, 490, 137, 16, MARKET_SLIDER_ID, 11,
        GiveResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_STATUS_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, KEYCODE_ENTER, widget::BUTTON);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005e3690, 0x21, SCALAR_DELETING_DTOR, TGiveResourceWindow)

VA(0x005e36c0, 0x6B)
DC_ADDRESS(0x183ecc, 0x62)
MAC_ADDRESS(0x1e9ca0, 0xb0)
OD_ADDRESS(0x705470, 0xa8)
DC_LOC(290, 5)
TGiveResourceWindow::~TGiveResourceWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005e3730, 0x1f56)
DC_ADDRESS(0x183f30, 0x1274)
MAC_ADDRESS(0x1e9d50, 0x31a4)
OD_ADDRESS(0x705550, 0x1e4b)
DC_LOC(299, 82)
TBuyArtifactWindow::TBuyArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        DATA_COMPGEN(0x0068c58c, buyArtifactBackground, "TPMrkAbS.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, MARKET_OFFER_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(424, 448, 44, 44, MARKET_RECEIVE_ARTIFACT_ID,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(268, 520, 64, 32, MARKET_DEAL_ID,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(515, 451, 64, 32, MARKET_TAB_TRADE_ID,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 521, 64, 32, MARKET_TAB_GIVE_ID,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 451, 64, 32, MARKET_TAB_SELL_ARTIFACT_ID,
        DATA_COMPGEN(0x0068c57c, marketButton3Sprite, "TPMrkBu3.def"),
        0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, MARKET_SELL_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, MARKET_SELL_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, MARKET_SELL_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + WOOD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + MERCURY,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + ORE,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + SULFUR,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + CRYSTAL,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GEMS,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + GOLD,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(341, 182, 44, 44, MARKET_STOCK_ICON_FIRST_ID,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(424, 182, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 1,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(506, 182, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 2,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(341, 261, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 3,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(424, 261, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 4,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(506, 261, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 5,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(424, 340, 44, 44, MARKET_STOCK_ICON_FIRST_ID + 6,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70,
        BUY_ARTIFACT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        BUY_ARTIFACT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70,
        BUY_ARTIFACT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70,
        BUY_ARTIFACT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        BUY_ARTIFACT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70,
        BUY_ARTIFACT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70,
        BUY_ARTIFACT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_STATUS_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, KEYCODE_ENTER, widget::BUTTON);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005e5690, 0x21, SCALAR_DELETING_DTOR, TBuyArtifactWindow)

VA(0x005e56c0, 0x6B)
DC_ADDRESS(0x1851a4, 0x62)
MAC_ADDRESS(0x1ecef4, 0xb0)
OD_ADDRESS(0x707b80, 0xa8)
DC_LOC(384, 5)
TBuyArtifactWindow::~TBuyArtifactWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005e5730, 0x24a7)
DC_ADDRESS(0x185208, 0x1a2c)
MAC_ADDRESS(0x1ecfa4, 0x4748)
OD_ADDRESS(0x707c60, 0x2c08)
DC_LOC(393, 117)
TSellArtifactWindow::TSellArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        DATA_COMPGEN(0x0068c5ac, sellArtifactBackground, "TPMrkAsS.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(429, 480, 32, 32, MARKET_RECEIVE_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(135, 469, 44, 44, MARKET_OFFER_ARTIFACT_ID,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(124, 519, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 520, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(28, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(268, 520, 64, 32, MARKET_DEAL_ID,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(515, 471, 64, 32, MARKET_TAB_TRADE_ID,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 521, 64, 32, MARKET_TAB_GIVE_ID,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 471, 64, 32, MARKET_TAB_BUY_ARTIFACT_ID,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, MARKET_BUY_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(148, 76, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(207, 288, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 1,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(148, 126, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 2,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(22, 115, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 3,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(201, 230, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 4,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(148, 177, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 5,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(70, 115, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 6,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(249, 230, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 7,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(154, 341, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 8,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(22, 189, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 9,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(38, 239, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 10,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(54, 290, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 11,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(70, 341, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 12,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(203, 76, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 13,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(249, 76, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 14,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(249, 122, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 15,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(249, 168, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 16,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(249, 357, 44, 44, MARKET_ARTIFACT_ICON_FIRST_ID + 17,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(42, 411, 44, 44, MARKET_BACKPACK_ICON_FIRST_ID,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(88, 411, 44, 44, MARKET_BACKPACK_ICON_FIRST_ID + 1,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(134, 411, 44, 44, MARKET_BACKPACK_ICON_FIRST_ID + 2,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(180, 411, 44, 44, MARKET_BACKPACK_ICON_FIRST_ID + 3,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(226, 411, 44, 44, MARKET_BACKPACK_ICON_FIRST_ID + 4,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new button(18, 410, 22, 46,
        MARKET_ARTIFACT_LEFT_ARROW_ID,
        DATA_COMPGEN(0x00679d48, heroScreenLeftArrowSprite, "hsbtns3.def"),
        0, 1, false, KEYCODE_LEFT, widget::BUTTON));
    Widgets.push_back(new button(271, 410, 22, 46,
        MARKET_ARTIFACT_RIGHT_ARROW_ID,
        DATA_COMPGEN(0x00679d3c, heroScreenRightArrowSprite, "hsbtns5.def"),
        0, 1, false, KEYCODE_RIGHT, widget::BUTTON));

    Widgets.push_back(new bitmapBorder(146, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_00_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(205, 286, 48, 48,
        MARKET_ARTIFACT_SLOT_01_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(146, 124, 48, 48,
        MARKET_ARTIFACT_SLOT_02_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(20, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_03_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(199, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_04_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(146, 175, 48, 48,
        MARKET_ARTIFACT_SLOT_05_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(68, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_06_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_07_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(152, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_08_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(20, 187, 48, 48,
        MARKET_ARTIFACT_SLOT_09_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(36, 237, 48, 48,
        MARKET_ARTIFACT_SLOT_10_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(52, 288, 48, 48,
        MARKET_ARTIFACT_SLOT_11_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(68, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_12_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(201, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_13_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_14_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 120, 48, 48,
        MARKET_ARTIFACT_SLOT_15_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 166, 48, 48,
        MARKET_ARTIFACT_SLOT_16_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(247, 355, 48, 48,
        MARKET_ARTIFACT_SLOT_17_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(40, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_18_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(86, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_19_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(132, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_20_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(178, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_21_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(224, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_22_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_STATUS_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, KEYCODE_ENTER, widget::BUTTON);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005e7be0, 0x21, SCALAR_DELETING_DTOR, TSellArtifactWindow)

VA(0x005e7c10, 0x6B)
DC_ADDRESS(0x186c34, 0x62)
MAC_ADDRESS(0x1f16ec, 0xb0)
OD_ADDRESS(0x70b3c0, 0xa8)
DC_LOC(513, 5)
TSellArtifactWindow::~TSellArtifactWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005e7c80, 0x1fd5)
DC_ADDRESS(0x186c98, 0x16f4)
MAC_ADDRESS(0x1f179c, 0x3288)
OD_ADDRESS(0x70b4a0, 0x1ef7)
DC_LOC(522, 85)
TSellCreatureWindow::TSellCreatureWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, MARKET_BACKGROUND_ID,
        DATA_COMPGEN(0x0068c5cc, sellCreatureBackground, "TPMrkCrS.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, MARKET_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_MESSAGE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, MARKET_RECEIVE_RESOURCE_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(128, 450, 58, 64, MARKET_OFFER_CREATURE_ID,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(124, 518, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_OFFER_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RECEIVE_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(28, 93, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_HEADING_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new button(306, 520, 64, 32, MARKET_DEAL_ID,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(515, 451, 64, 32, MARKET_TAB_TRADE_ID,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(18, 521, 64, 32, MARKET_TAB_GIVE_ID,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(228, 520, 64, 32, MARKET_MAX_ID,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_LEFT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + WOOD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        WOOD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + MERCURY,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        MERCURY, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, MARKET_BUY_ICON_FIRST_ID + ORE,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        ORE, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + SULFUR,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        SULFUR, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + CRYSTAL,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        CRYSTAL, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, MARKET_BUY_ICON_FIRST_ID + GEMS,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GEMS, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, MARKET_BUY_ICON_FIRST_ID + GOLD,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_RIGHT_LABEL_FIRST_ID + 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), widget::BITMAP_BORDER));

    Widgets.push_back(new iconWidget(45, 123, 58, 64, MARKET_CREATURE_ICON_FIRST_ID,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(128, 123, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 1,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(211, 123, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 2,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(45, 221, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 3,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(128, 221, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 4,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(211, 221, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 5,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(128, 319, 58, 64, MARKET_CREATURE_ICON_FIRST_ID + 6,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, widget::ICON_WIDGET));

    Widgets.push_back(new bitmapBorder(38, 120, 72, 90, MARKET_CREATURE_SLOT_0_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 120, 72, 90,
        MARKET_CREATURE_SLOT_1_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(204, 120, 72, 90,
        MARKET_CREATURE_SLOT_2_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(38, 218, 72, 90,
        MARKET_CREATURE_SLOT_3_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 218, 72, 90,
        MARKET_CREATURE_SLOT_4_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(204, 218, 72, 90,
        MARKET_CREATURE_SLOT_5_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(121, 316, 72, 90,
        MARKET_CREATURE_SLOT_6_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        widget::BITMAP_BORDER));

    m_creatureSlider = new slider(231, 490, 137, 16, MARKET_SLIDER_ID, 11,
        SellCreatureSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_creatureSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, MARKET_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, MARKET_STATUS_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, KEYCODE_ENTER, widget::BUTTON);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x005e9c80, 0x21, SCALAR_DELETING_DTOR, TSellCreatureWindow)

VA(0x005e9cb0, 0x6B)
DC_ADDRESS(0x18838c, 0x64)
MAC_ADDRESS(0x1f4a24, 0xb0)
OD_ADDRESS(0x70dbe0, 0xa8)
DC_LOC(610, 5)
TSellCreatureWindow::~TSellCreatureWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// A town uses the player's marketplaces. The adventure map buildings
// all use the rate for five marketplaces.
DATA(0x006aaa70) static unsigned char g_tradeBackpackScroll;

// Towns share the game's stock. Each Black Market owns its stock.
DATA(0x006aaa74) static TArtifact* g_availableGoods;
DATA(0x006aaa78) static hero* g_dealHero;
DATA(0x006aaa90) static int g_offeredSelection;
DATA(0x006aaa98) static int g_numMarketplaces;
DATA(0x006aaaa4) static int g_tradePane;
DATA(0x006aaac4) static int g_marketSource;

// The explicit NULL puts g_buyWindow after the other market statics
// at 0x6aaae4 in Complete and 0x83bb58 in Chinese SoD.
DATA(0x006aaae4) static TBuyArtifactWindow* g_buyWindow = NULL;
DATA(0x006aaac8) static TSellArtifactWindow* g_artMerchantDialog;

// The right-hand selection is a resource, recipient or artifact.
DATA(0x006aaaac) static int g_dealCompleted;
DATA(0x006aaacc) static int g_wantedSelection;

// The three outputs of ComputeTradeRatios.
DATA(0x006aaa80) static int g_dealLeftDenom;
DATA(0x006aaa94) static int g_maxDealAmount;
DATA(0x006aaac0) static int g_priceRatio;

DATA(0x006aaa9c) static int g_tradeWindowOriginX;
DATA(0x006aaaa0) static int g_tradeWindowOriginY;

// One unused word lies between the Water and Grass masks in .bss.
// Its type is unknown. The placeholder spelling determines placement.
DATA(0x006aaad8) static int g_marketUnreadFlag;

// A selection of -1 indexes the zero before the seven resource values.
// Each resource is worth this much gold: 250 for wood and ore, 500 for
// the four rare resources. The artifact purchase table halves them and
// keeps gold at 1.
DATA(0x0068c480) static unsigned short g_marketValues[8] = {
    0, 250, 500, 250, 500, 500, 500, 1
};
DATA(0x0068c490) static unsigned short g_artifactMarketValues[8] = {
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
//
// Mac section 1 + 0x583e0 and 0x58400 retain both eight-word tables.
DATA(0x0068c4a0) static int g_resourceValueWidgetY[8] = {
    230, 230, 230, 309, 309, 309, 388, 497
};
DATA(0x0068c4c0) static int g_creatureRowY[8] = {
    191, 191, 191, 289, 289, 289, 387, 518
};

// Only active marketplaces count, up to ten. The best creature rate
// starts at eight markets. Resources and artifacts need nine.
//
// Evidence: Dreamcast 0x1883f0 checks for an active Marketplace in each
// town. The market subtitles use gSpecialBuildingNames[2][0] and [6][4]
// at 0x6a542c and 0x6a54ec. The guild also uses quick-view entry 213
// at 0x6a7d40. All three are part of existing text tables.
DC_ADDRESS(0x1883f0, 0x62)
MAC_ADDRESS(0x1f4ad4, 0xcc)
DC_LOC(618, 9)
static void CountMarkets()
{
    g_numMarketplaces = 0;
    for (int i = 0; i < gpCurPlayer->numTowns; ++i) {
        if (gpGame->GetTown(gpCurPlayer->towns[i])->HasBuilding(MARKETPLACE_ID, true))
            ++g_numMarketplaces;
    }
    if (g_numMarketplaces > MARKETPLACE_COUNT_LIMIT)
        g_numMarketplaces = MARKETPLACE_COUNT_LIMIT;
}

VA(0x005e9d20, 0x139)
DC_ADDRESS(0x188454, 0xc4)
MAC_ADDRESS(0x1f4ba0, 0x138)
OD_ADDRESS(0x70dcc0, 0xc2)
DC_LOC(629, 17)
void DoArtifactMerchants()
{
    if (gpTownManager->currTown->occupyingHero == eHeroNone) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[gpTownManager->currTown->townType][0]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        return;
    }

    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    g_dealHero = gpGame->GetHero(
        gpTownManager->currTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

// The adventure map guild takes the visiting hero directly.
//
// Evidence: Chinese SoD 0x70de70 jump slot 5131 spans buckets 3552..3553.
// The hero overload maps to 3553.
VA(0x005e9e60, 0x38)
MAC_ADDRESS(0x1f4cd8, 0x50)
OD_ADDRESS(0x70de70, 0x4b)
void DoFreelancersGuild(hero* inHero)
{
    g_availableGoods = gpGame->marketArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_dealHero = inHero;
    g_tradePane = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_FREELANCER;
    DoMarket();
}

// Dreamcast reads the displayed town globally. The const town
// parameter agrees with Chinese SoD 0x70ded0 and the Complete caller.
VA(0x005e9ea0, 0x13b)
DC_ADDRESS(0x188518, 0x126)
MAC_ADDRESS(0x1f4d28, 0x120)
OD_ADDRESS(0x70ded0, 0xb4)
DC_LOC(648, 17)
void DoFreelancersGuild(const town* currentTown)
{
    if (currentTown->occupyingHero == eHeroNone) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[currentTown->townType][4]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        return;
    }

    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    g_dealHero = gpGame->GetHero(currentTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

VA(0x005e9fe0, 0xdc)
DC_ADDRESS(0x188640, 0x5c)
MAC_ADDRESS(0x1f4e48, 0xb0)
OD_ADDRESS(0x70dfc0, 0x74)
DC_LOC(667, 14)
void DoMarketplace()
{
    g_availableGoods = gpGame->marketArtifacts;
    CountMarkets();
    if (gpTownManager->currTown->occupyingHero == eHeroNone)
        g_dealHero = NULL;
    else
        g_dealHero = gpGame->GetHero(gpTownManager->currTown->occupyingHero);
    g_tradePane = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

VA(0x005ea0c0, 0x32)
DC_ADDRESS(0x18869c, 0x36)
MAC_ADDRESS(0x1f4ef8, 0x4c)
OD_ADDRESS(0x70e060, 0x42)
DC_LOC(683, 8)
void DoTradingPost()
{
    g_availableGoods = gpGame->marketArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_tradePane = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_TRADING_POST;
    DoMarket();
}

VA(0x005ea100, 0x2A)
DC_ADDRESS(0x1886d4, 0x32)
MAC_ADDRESS(0x1f4f44, 0x40)
OD_ADDRESS(0x70e0c0, 0x44)
DC_LOC(693, 9)
void DoBlackMarket(hero* inHero, TArtifact* blackArtifacts)
{
    g_dealHero = inHero;
    g_availableGoods = blackArtifacts;
    g_numMarketplaces = ADVENTURE_MARKET_COUNT;
    g_tradePane = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_BLACK_MARKET;
    DoMarket();
}

// A tab closes the current dialog and passes the next pane in dialogReturn.
//
// Dreamcast calls each modal handler and deletes its dialog in the same
// case. The last case reads dialogReturn immediately after the delete.
// Moving that assignment outside the switch merges two distinct tails
// in Complete.
VA(0x005ea130, 0x49c)
DC_ADDRESS(0x188708, 0x4cc)
MAC_ADDRESS(0x1f4f84, 0x5d8)  // anchor-callee (from 6 entry points) + linkorder
OD_ADDRESS(0x70e120, 0x71b)
DC_LOC(704, 150)
static void DoMarket()
{
    message msg;

    g_tradeWindowOriginX = 0x64;
    g_tradeWindowOriginY = 3;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);

    while (g_tradePane != MARKET_COMMAND_ID) {
        switch (g_tradePane) {
        case MARKET_WINDOW_TRADE:
            g_resourceMarketDialog = new TTradeResourceWindow(g_tradeWindowOriginX, g_tradeWindowOriginY);
            if (g_resourceMarketDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_resourceMarketDialog->BroadcastMessage(msg);
            g_dealCompleted = 0;
            g_tradeBackpackScroll = 0;
            g_offeredSelection = -1;
            g_wantedSelection = -1;
            g_selectedUnits = 0;
            g_resourceMarketDialog->Update(false);
            g_resourceMarketDialog->DoModal(false);
            delete g_resourceMarketDialog;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_GIVE: {
            g_giveResourcesDialog = new TGiveResourceWindow(g_tradeWindowOriginX, g_tradeWindowOriginY);
            if (g_giveResourcesDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_giveResourcesDialog->BroadcastMessage(msg);
            g_dealCompleted = 0;
            g_tradeBackpackScroll = 0;
            g_offeredSelection = -1;
            g_wantedSelection = -1;
            g_selectedUnits = 0;
            g_giveResourcesDialog->m_recipientCount = 0;
            for (int i = 0; i < kNumPlayers; ++i) {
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
            g_buyWindow = new TBuyArtifactWindow(g_tradeWindowOriginX, g_tradeWindowOriginY);
            if (g_buyWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_buyWindow->BroadcastMessage(msg);
            g_dealCompleted = 0;
            g_tradeBackpackScroll = 0;
            g_offeredSelection = -1;
            g_wantedSelection = -1;
            g_selectedUnits = 0;
            g_buyWindow->Update(false);
            g_buyWindow->DoModal(false);
            delete g_buyWindow;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_ARTIFACT:
            g_artMerchantDialog = new TSellArtifactWindow(g_tradeWindowOriginX, g_tradeWindowOriginY);
            if (g_artMerchantDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_artMerchantDialog->BroadcastMessage(msg);
            g_dealCompleted = 0;
            g_tradeBackpackScroll = 0;
            g_offeredSelection = -1;
            g_wantedSelection = -1;
            g_selectedUnits = 0;
            g_artMerchantDialog->Update(false);
            g_artMerchantDialog->DoModal(false);
            delete g_artMerchantDialog;
            g_tradePane = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_CREATURE:
            g_freelancersDialog = new TSellCreatureWindow(g_tradeWindowOriginX, g_tradeWindowOriginY);
            if (g_freelancersDialog == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = MARKET_BACKGROUND_ID;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_freelancersDialog->BroadcastMessage(msg);
            g_dealCompleted = 0;
            g_tradeBackpackScroll = 0;
            g_offeredSelection = -1;
            g_wantedSelection = -1;
            g_selectedUnits = 0;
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

VA(0x005ea5d0, 0x103)
DC_ADDRESS(0x188bd4, 0xf4)
MAC_ADDRESS(0x1f555c, 0x194)
DC_LOC(860, 43)
void TSellArtifactWindow::update_sell_artifact_widget(message& msg, long i)
{
    type_artifact artifact;
    if (i < kNumRoEArtifactSlots) {
        artifact = g_dealHero->get_artifact(TArtifactSlot(i));
    } else {
        long numInBackpack = g_dealHero->get_number_in_backpack(true);
        if (numInBackpack < MARKET_BACKPACK_SLOTS + 1)
            artifact = g_dealHero->get_backpack(i - kNumRoEArtifactSlots);
        else
            artifact = g_dealHero->get_backpack(
                (i + g_tradeBackpackScroll - kNumRoEArtifactSlots) % numInBackpack);
    }

    if (artifact.type == eArtifactNone) {
        msg.codeY = i + MARKET_ARTIFACT_ICON_FIRST_ID;
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = i + MARKET_ARTIFACT_ICON_FIRST_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact.type;
    }
    BroadcastMessage(msg);
    if (g_offeredSelection == i)
        msg.codeX = widget::WIDGET_SET_STATUS;
    else
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.codeY = i + MARKET_ARTIFACT_SLOT_00_ID;
    msg.extra = widget::WIDGET_DRAWN;
}

// Dreamcast SetWidgetOff also clears widget::focusable after GetWidget
// at 0x188d00. Complete and Mac only send the status command.
DC_ADDRESS(0x188cc8, 0x38)
MAC_ADDRESS(0x1f56f0, 0x60)
DC_LOC(905, 4)
void TTradeResourceWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188d00, 0x34)
MAC_ADDRESS(0x1f5750, 0x34)
DC_LOC(911, 5)
void TTradeResourceWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x188d34, 0x1c)
MAC_ADDRESS(0x1f5784, 0x34)
DC_LOC(918, 3)
void TTradeResourceWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188d50, 0x38)
MAC_ADDRESS(0x1f57b8, 0x60)
DC_LOC(923, 4)
void TGiveResourceWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188d88, 0x34)
MAC_ADDRESS(0x1f5818, 0x34)
DC_LOC(929, 5)
void TGiveResourceWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x188dbc, 0x1c)
MAC_ADDRESS(0x1f584c, 0x34)
DC_LOC(936, 3)
void TGiveResourceWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188dd8, 0x38)
MAC_ADDRESS(0x1f5880, 0x60)
DC_LOC(941, 4)
void TBuyArtifactWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188e10, 0x68)
MAC_ADDRESS(0x1f58e0, 0x34)
DC_LOC(947, 5)
void TBuyArtifactWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x188e78, 0x1c)
MAC_ADDRESS(0x1f5914, 0x34)
DC_LOC(954, 3)
void TBuyArtifactWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188e94, 0x38)
MAC_ADDRESS(0x1f5948, 0x60)
DC_LOC(959, 4)
void TSellArtifactWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188ecc, 0x34)
MAC_ADDRESS(0x1f59a8, 0x34)
DC_LOC(965, 5)
void TSellArtifactWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x188f00, 0x1c)
MAC_ADDRESS(0x1f59dc, 0x34)
DC_LOC(972, 3)
void TSellArtifactWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188f1c, 0x38)
MAC_ADDRESS(0x1f5a10, 0x60)
DC_LOC(977, 4)
void TSellCreatureWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x188f54, 0x34)
MAC_ADDRESS(0x1f5a70, 0x34)
DC_LOC(983, 5)
void TSellCreatureWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

DC_ADDRESS(0x188f88, 0x1c)
MAC_ADDRESS(0x1f5aa4, 0x34)
DC_LOC(990, 3)
void TSellCreatureWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Each column shows the available amount or the exchange rate. The
// preview uses the same calculation as a deal, ignoring the maximum.
//
// Evidence: Mac 0x1f5b80 selects both quantities before the word lookups and
// 0x1f6148 and 0x1f6230 set widget IDs before the status masks.
// Dreamcast 0x188fa4 passes all three outputs to ComputeTradeRatios.
// Moving g_priceRatio out of file scope changes the creature update.
VA(0x005ea6e0, 0x862)
DC_ADDRESS(0x188fa4, 0x602)
MAC_ADDRESS(0x1f5ad8, 0x900)  // ordermap clean run + arity ret 4
OD_ADDRESS(0x70f020, 0x803)
DC_LOC(995, 243)
void TTradeResourceWindow::Update(bool bUpdate)
{
    message msg;
    int side;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x70f037, unconfirmed in Complete):
    int unusedValue = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1 &&
        g_offeredSelection != g_wantedSelection) {
        int rightQty, iLeftQty;
        const char* wordRight;
        const char* wordLeft;
        if (g_dealLeftDenom) {
            rightQty = 1;
            iLeftQty = g_priceRatio;
        } else {
            rightQty = g_priceRatio;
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
                iLeftQty, wordLeft, gResourceNames[g_wantedSelection],
                rightQty, wordRight, gResourceNames[g_offeredSelection]);
    } else {
        if (g_dealCompleted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_MARKETPLACE]);
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(gText, (*GameText)[GENERAL_TEXT_TRADING_POST]);
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(gText, gQuickViewText[213]);
        break;
    }
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1 &&
        g_offeredSelection != g_wantedSelection) {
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

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != eTownTower &&
         gpTownManager->currTown->townType != eTownDungeon) ||
        !gpTownManager->currTown->HasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        gpTownManager->currTown->townType != eTownStronghold ||
        !gpTownManager->currTown->HasBuilding(const_freelancers_guild, false)) {
        SetWidgetOff(MARKET_TAB_SELL_CREATURE_ID);
    } else {
        SetWidgetOn(MARKET_TAB_SELL_CREATURE_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1 &&
            g_offeredSelection != g_wantedSelection) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = g_wantedSelection;
                BroadcastMessage(msg);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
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
                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                if (g_offeredSelection == i)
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
                msg.extra = reinterpret_cast<int>(gText);
                if (g_offeredSelection != -1) {
                    if (g_offeredSelection == i) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_NOT_AVAILABLE]);
                    } else {
                        ComputeTradeRatios(g_offeredSelection, i,
                            &iTempTradeRatio, &bTempLeftDenominated,
                            &iTempMaxUnitsToTrade);
                        if (bTempLeftDenominated || iTempTradeRatio == 1)
                            sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), iTempTradeRatio);
                        else
                            sprintf(gText, DATA_COMPGEN(0x0068c5dc, inverseRatioFormat, "1/%d"), iTempTradeRatio);
                    }
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);
                if (g_wantedSelection == i)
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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x005eaf50, 0x744)
DC_ADDRESS(0x1895a8, 0x504)
MAC_ADDRESS(0x1f63d8, 0x794)
OD_ADDRESS(0x70fa30, 0x6d9)
DC_LOC(1240, 224)
void TGiveResourceWindow::Update(bool bUpdate)
{
    message msg;
    int side;
    int row;
    // Dead in retail (never read; SoD 3.1 /Od 0x70fa44, unconfirmed in Complete):
    int unusedValue = 0;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        // Dead in retail (never read; SoD 3.1 /Od 0x70fa6d, unconfirmed in Complete):
        // The gift caption names the resource and recipient only.
        int rightQty, iLeftQty;
        if (g_dealLeftDenom) {
            rightQty = 1;
            iLeftQty = g_priceRatio;
        } else {
            rightQty = g_priceRatio;
            iLeftQty = 1;
        }
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_RESOURCE_FORMAT],
                gResourceNames[g_offeredSelection],
                gColors[
                    m_slotPlayerColor[g_wantedSelection]]);
    } else {
        if (g_dealCompleted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_MORE_PROMPT]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, (*GameText)[GENERAL_TEXT_MARKETPLACE]);
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(gText, (*GameText)[GENERAL_TEXT_TRADING_POST]);
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(gText, gQuickViewText[213]);
        break;
    }
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_PLAYERS]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != eTownTower &&
         gpTownManager->currTown->townType != eTownDungeon) ||
        !gpTownManager->currTown->HasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.extra = m_slotPlayerColor[g_wantedSelection];
                msg.codeY = MARKET_RECIPIENT_ID;
                BroadcastMessage(msg);
                strcpy(gText,
                       gColors[
                           m_slotPlayerColor[g_wantedSelection]]);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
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

                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                sprintf(gText,
                        DATA_COMPGEN(0x00660a1c, decimalFormat,
                                     "%d"),
                        gpCurPlayer->resources[row]);
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[row];
                BroadcastMessage(msg);

                if (g_offeredSelection == row)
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
                    msg.extra = reinterpret_cast<int>(gText);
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

                if (g_wantedSelection == row)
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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// The right column quotes each available artifact in the resource
// selected on the left.
VA(0x005eb6a0, 0x7d9)
DC_ADDRESS(0x189aac, 0x580)
MAC_ADDRESS(0x1f6b6c, 0x774)  // ordermap clean run + arity ret 4
DC_LOC(1466, 248)
void TBuyArtifactWindow::Update(bool bUpdate)
{
    message msg;
    int col;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x7102d7, unconfirmed in Complete):
    int unusedValue = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        // Dead in retail (never read; SoD 3.1 /Od 0x710322, unconfirmed in Complete):
        // Only the left quantity appears in the purchase caption.
        int iLeftQty, iRightQty;
        const char* word;
        if (g_dealLeftDenom) {
            iLeftQty = 1;
            iRightQty = g_priceRatio;
        } else {
            iLeftQty = g_priceRatio;
            iRightQty = 1;
        }
        if (iLeftQty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_BUY_ARTIFACT_FORMAT],
                akArtifactTraits[g_availableGoods[g_wantedSelection]].m_name,
                iLeftQty, word, gResourceNames[g_offeredSelection]);
    } else {
        if (g_dealCompleted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, gSpecialBuildingNames[eTownTower][0]);
        break;
    case MARKET_SOURCE_BLACK_MARKET:
        sprintf(gText, (*GameText)[GENERAL_TEXT_BLACK_MARKET]);
        break;
    }

    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        if (g_selectedUnits != 0) {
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

    if (g_marketSource == MARKET_SOURCE_BLACK_MARKET ||
        g_marketSource == MARKET_SOURCE_FREELANCER) {
        SetWidgetOff(MARKET_TAB_TRADE_ID);
        SetWidgetOff(MARKET_TAB_GIVE_ID);
        SetWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_TRADE_ID);
        SetWidgetOn(MARKET_TAB_GIVE_ID);
        SetWidgetOn(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (col = 0; col < 2; ++col) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (col == 0) {
                msg.codeY = MARKET_OFFER_RESOURCE_ID;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_ARTIFACT_ID;
                msg.extra = g_availableGoods[g_wantedSelection];
                BroadcastMessage(msg);
                sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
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
                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_LEFT_LABEL_FIRST_ID + i;
                sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                if (g_offeredSelection == i)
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
                    if (g_offeredSelection != -1) {
                        ComputeTradeRatios(g_offeredSelection, i,
                            &iTempTradeRatio, &bTempLeftDenominated,
                            &iTempMaxUnitsToTrade);
                        sprintf(gText, DATA_COMPGEN(0x0068c5dc, inverseRatioFormat, "1/%d"), iTempTradeRatio);
                    } else {
                        sprintf(gText, "");
                    }
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = MARKET_RIGHT_LABEL_FIRST_ID + i;
                    msg.extra = reinterpret_cast<int>(gText);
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
                if (g_wantedSelection == i)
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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x005ebe80, 0x6cb)
DC_ADDRESS(0x18a02c, 0x522)
MAC_ADDRESS(0x1f72e0, 0x684)
DC_LOC(1716, 202)
void TSellArtifactWindow::Update(bool bUpdate)
{
    message msg;
    int side;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x710b97, unconfirmed in Complete):
    int unusedValue = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        // Dead in retail (never read; SoD 3.1 /Od 0x710bc8, unconfirmed in Complete):
        // Only the right quantity appears in the sale caption.
        int iLeftQty, iRightQty;
        int art;
        const char* word;
        if (g_dealLeftDenom) {
            iLeftQty = 1;
            iRightQty = g_priceRatio;
        } else {
            iLeftQty = g_priceRatio;
            iRightQty = 1;
        }
        if (g_offeredSelection < kNumRoEArtifactSlots) {
            art = g_dealHero->get_artifact(TArtifactSlot(g_offeredSelection)).type;
        } else {
            art = g_dealHero->get_backpack(
                (g_offeredSelection + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                % g_dealHero->get_number_in_backpack(true)).type;
        }
        if (iRightQty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_SELL_ARTIFACT_FORMAT],
                iRightQty, word,
                gResourceNames[g_wantedSelection], akArtifactTraits[art].m_name);
    } else if (g_dealCompleted) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
    } else {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[eTownTower][0]);
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ARTIFACTS_FORMAT], g_dealHero->name);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_ARTIFACT_ID;
                if (g_offeredSelection < kNumRoEArtifactSlots) {
                    msg.extra = g_dealHero->get_artifact(TArtifactSlot(
                        g_offeredSelection)).type;
                } else {
                    msg.extra = g_dealHero->get_backpack(
                        (g_offeredSelection + g_tradeBackpackScroll - kNumRoEArtifactSlots)
                        % g_dealHero->get_number_in_backpack(true)).type;
                }
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = g_wantedSelection;
                BroadcastMessage(msg);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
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
                msg.extra = reinterpret_cast<int>(gText);
                if (g_offeredSelection != -1) {
                    ComputeTradeRatios(g_offeredSelection, i,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);
                if (g_wantedSelection == i)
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
        }
    }

    if (bUpdate)
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x005ec550, 0x7ba)
DC_ADDRESS(0x18a550, 0x63a)
MAC_ADDRESS(0x1f7964, 0x7e0)  // ordermap clean run + arity ret 4
OD_ADDRESS(0x711340, 0x770)
DC_LOC(1920, 235)
void TSellCreatureWindow::Update(bool bUpdate)
{
    message msg;
    int side;
    int row;
    // Dead in retail (never read; SoD 3.1 /Od 0x711357, unconfirmed in Complete):
    int unusedValue = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        int iRightQty, iLeftQty;
        if (g_dealLeftDenom) {
            iRightQty = 1;
            iLeftQty = g_priceRatio;
        } else {
            iRightQty = g_priceRatio;
            iLeftQty = 1;
        }
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_SELL_CREATURE_FORMAT], iLeftQty,
                iLeftQty > 1 ? (*GameText)[GENERAL_TEXT_UNITS]
                             : (*GameText)[GENERAL_TEXT_UNIT],
                gResourceNames[g_wantedSelection], iRightQty,
                iRightQty > 1
                    ? akCreatureTypeTraits[
                          g_dealHero->heroArmy.armies[g_offeredSelection]]
                          .m_plural_name
                    : akCreatureTypeTraits[
                          g_dealHero->heroArmy.armies[g_offeredSelection]]
                          .m_name);
    } else {
        if (g_dealCompleted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_MESSAGE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[eTownStronghold][4]);
    msg.codeY = MARKET_TITLE_ID;
    BroadcastMessage(msg);

    msg.codeY = MARKET_LEFT_HEADING_ID;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT], g_dealHero->name);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MARKET_RIGHT_HEADING_ID;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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

    if (g_marketSource == MARKET_SOURCE_FREELANCER) {
        SetWidgetOff(MARKET_TAB_TRADE_ID);
        SetWidgetOff(MARKET_TAB_GIVE_ID);
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
        SetWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = MARKET_OFFER_CREATURE_ID;
                msg.extra = g_dealHero->heroArmy.armies[g_offeredSelection] + 2;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_OFFER_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = MARKET_RECEIVE_RESOURCE_ID;
                msg.extra = g_wantedSelection;
                BroadcastMessage(msg);
                if (g_dealLeftDenom)
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits * g_priceRatio);
                else
                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = MARKET_RECEIVE_TEXT_ID;
                msg.extra = reinterpret_cast<int>(gText);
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
                    msg.extra = g_dealHero->heroArmy.armies[row] + 2;
                    BroadcastMessage(msg);

                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_dealHero->heroArmy.numTroops[row]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = row + MARKET_LEFT_LABEL_FIRST_ID;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_Y;
                    msg.extra = g_creatureRowY[row];
                }
                BroadcastMessage(msg);

                if (g_offeredSelection == row)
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
                msg.extra = reinterpret_cast<int>(gText);
                if (g_offeredSelection != -1) {
                    ComputeTradeRatios(g_offeredSelection, row,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    if (bTempLeftDenominated || iTempTradeRatio == 1)
                        sprintf(gText,
                                DATA_COMPGEN(0x00660a1c,
                                             decimalFormat,
                                             "%d"),
                                iTempTradeRatio);
                    else
                        sprintf(gText,
                                DATA_COMPGEN(0x0068c5dc,
                                             creatureInverseFormat,
                                             "1/%d"),
                                iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);

                if (g_wantedSelection == row)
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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// The ratio functions use the table directly. Chinese SoD 0x711cce
// and 0x711ce1 and Mac 0x1f816c and 0x1f8174 load the halfwords.
VA(0x005ecd10, 0x0B)
DC_ADDRESS(0x18ab8c, 0xe)
MAC_ADDRESS(0x1f8144, 0x14)
OD_ADDRESS(0x711c90, 0x1f)
DC_LOC(2160, 2)
long get_market_value(EGameResource resource)
{
    return g_marketValues[resource + 1];
}

// With two marketplaces, wood trades at 15 percent of its 250 gold
// value. One mercury (500 gold) works out to 13 1/3 wood. The AI
// pays 14 here. The trade window below rounds to the nearest unit
// and asks for 13.
VA(0x005ecd20, 0x94)
DC_ADDRESS(0x18ab9c, 0x1ac)
MAC_ADDRESS(0x1f8158, 0xe4)
OD_ADDRESS(0x711cc0, 0x87)
DC_LOC(2168, 10)
double get_trade_ratio(EGameResource source, EGameResource dest, double efficiency)
{
    double result = static_cast<double>(g_marketValues[dest + 1])
                 / (static_cast<double>(g_marketValues[source + 1]) * efficiency);
    if (result >= 1.0)
        result = static_cast<double>(static_cast<long>(result + 0.999));
    else
        result = 1.0 / static_cast<double>(static_cast<long>(1.0 / result));
    return result;
}

// Chinese SoD 0x711d70 stores rightValue between leftValue and ratio.
// Combining it with the division changes the inlined resource update.
// The creature calculation at 0x7120e0 uses the same intermediate.
DC_ADDRESS(0x18ad48, 0x140)
MAC_ADDRESS(0x1f823c, 0xc0)
DC_LOC(2181, 19)
void TTradeResourceWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    float leftValue = static_cast<float>(g_marketValues[inLeftResource + 1])
        * fTradingPostEfficency[g_numMarketplaces];
    float rightValue = static_cast<float>(g_marketValues[inRightResource + 1]);
    float ratio = rightValue / leftValue;
    if (ratio >= 1.0f) {
        *bInLeftDenominated = 0;
        *iInTradeRatio = static_cast<long>(ratio + 0.5);
        *iInMaxUnitsToTrade =
            gpCurPlayer->resources[inLeftResource] / *iInTradeRatio;
    } else {
        *bInLeftDenominated = 1;
        *iInTradeRatio = static_cast<long>(1.0f / ratio + 0.5);
        *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource];
    }
}

DC_ADDRESS(0x18ae88, 0x6c)
MAC_ADDRESS(0x1f833c, 0x2c)
DC_LOC(2202, 4)
void TGiveResourceWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    *iInTradeRatio = 1;
    *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource];
}

DC_ADDRESS(0x18aef4, 0xe0)
MAC_ADDRESS(0x1f8368, 0xf4)
DC_LOC(2209, 18)
void TBuyArtifactWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    float leftValue = static_cast<float>(g_artifactMarketValues[inLeftResource + 1])
        * fArtifactEfficency[g_numMarketplaces];
    float artifactValue = static_cast<float>(
        akArtifactTraits[g_availableGoods[inRightResource]].m_cost);
    if (leftValue == 0.0f || artifactValue == 0.0f) {
        *iInTradeRatio = 0;
        *iInMaxUnitsToTrade = 0;
    } else {
        float ratio = artifactValue / leftValue;
        *iInTradeRatio = static_cast<long>(ratio + 0.5);
        *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource]
            / *iInTradeRatio;
    }
}

// Chinese SoD 0x711fd0 puts all three floats before the artifact.
// Dreamcast converts the market value before the division.
VA(0x005ecdc0, 0xbb)
DC_ADDRESS(0x18afd4, 0x140)
MAC_ADDRESS(0x1f845c, 0x118)
OD_ADDRESS(0x711fd0, 0xd9)
DC_LOC(2229, 19)
void TSellArtifactWindow::ComputeTradeRatios(int inLeftResource, int inRightResource, int* iInTradeRatio, int* bInLeftDenominated, int* iInMaxUnitsToTrade)
{
    float leftValue;
    float marketValue;
    float result;
    type_artifact artifact;
    if (inLeftResource < kNumRoEArtifactSlots)
        artifact = g_dealHero->get_artifact(TArtifactSlot(inLeftResource));
    else
        // Retail bug: The price ignores the scroll offset, even though
        // the display and the sale both use the visible backpack slot.
        //
        // Six artifacts, scrolled forward one place
        //
        //     visible slot   18 19 20 21 22
        //     shown and sold  B  C  D  E  F
        //     priced          A  B  C  D  E
        artifact = g_dealHero->get_backpack(inLeftResource - kNumRoEArtifactSlots);

    leftValue =
        static_cast<float>(akArtifactTraits[artifact.type].m_cost)
        * fArtifactEfficency[g_numMarketplaces];
    marketValue =
        static_cast<float>(g_marketValues[inRightResource + 1]);
    result = leftValue / marketValue;
    if (result < 1.0f)
        result = 1.0f;

    *bInLeftDenominated = 1;
    *iInTradeRatio = static_cast<long>(result + 0.5);
    *iInMaxUnitsToTrade = 1;
}

// A trade exchanges several creatures for one resource unit or one
// creature for several units. Keep one creature in the last stack.
VA(0x005ece80, 0x157)
DC_ADDRESS(0x18b114, 0x1d4)
MAC_ADDRESS(0x1f8574, 0x1e4)  // anchor-callee (TSellCreatureWindow::Update+WindowHandler) + GetNumArmies
OD_ADDRESS(0x7120e0, 0x172)
DC_LOC(2250, 34)
void TSellCreatureWindow::ComputeTradeRatios(int inLeftResource, int inRightResource, int* iInTradeRatio, int* bInLeftDenominated, int* iInMaxUnitsToTrade)
{
    float denominator = static_cast<float>(akCreatureTypeTraits[
                            g_dealHero->heroArmy.armies[inLeftResource]].cost[GOLD])
                      * fCreatureEfficency[g_numMarketplaces];
    float marketValue = static_cast<float>(g_marketValues[inRightResource + 1]);
    float ratio = marketValue / denominator;
    if (ratio >= 1.0f) {
        *bInLeftDenominated = 0;
        *iInTradeRatio = static_cast<long>(ratio + 0.5);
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
            *iInTradeRatio = static_cast<long>(1.0f / ratio + 0.5);
            if (g_dealHero->heroArmy.GetNumArmies() == 1)
                *iInMaxUnitsToTrade =
                    g_dealHero->heroArmy.numTroops[inLeftResource] - 1;
            else
                *iInMaxUnitsToTrade =
                    g_dealHero->heroArmy.numTroops[inLeftResource];
        }
    }
}

// Dreamcast and Mac keep all five SetupNewTrade definitions together
// after the ratio calculations.

DC_ADDRESS(0x18b2e8, 0x40)
MAC_ADDRESS(0x1f8758, 0x64)
DC_LOC(2286, 6)
void TTradeResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_offeredSelection, g_wantedSelection,
        &g_priceRatio, &g_dealLeftDenom, &g_maxDealAmount);
    m_resourceSlider->SetResolution(g_maxDealAmount + 1);
    g_selectedUnits = 0;
}

DC_ADDRESS(0x18b328, 0x40)
MAC_ADDRESS(0x1f87bc, 0x64)
DC_LOC(2294, 6)
void TGiveResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_offeredSelection, g_wantedSelection,
        &g_priceRatio, &g_dealLeftDenom, &g_maxDealAmount);
    m_resourceSlider->SetResolution(g_maxDealAmount + 1);
    g_selectedUnits = 0;
}

DC_ADDRESS(0x18b368, 0x40)
MAC_ADDRESS(0x1f8820, 0x6c)
DC_LOC(2302, 8)
void TBuyArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_offeredSelection, g_wantedSelection,
        &g_priceRatio, &g_dealLeftDenom, &g_maxDealAmount);
    if (gpCurPlayer->resources[g_offeredSelection] >= g_priceRatio)
        g_selectedUnits = 1;
    else
        g_selectedUnits = 0;
}

DC_ADDRESS(0x18b3a8, 0x2a)
MAC_ADDRESS(0x1f888c, 0x3c)
DC_LOC(2312, 5)
void TSellArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_offeredSelection, g_wantedSelection,
        &g_priceRatio, &g_dealLeftDenom, &g_maxDealAmount);
    g_selectedUnits = 1;
}

DC_ADDRESS(0x18b3d4, 0x40)
MAC_ADDRESS(0x1f88c8, 0x64)
DC_LOC(2319, 6)
void TSellCreatureWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_offeredSelection, g_wantedSelection,
        &g_priceRatio, &g_dealLeftDenom, &g_maxDealAmount);
    m_creatureSlider->SetResolution(g_maxDealAmount + 1);
    g_selectedUnits = 0;
}

// Dreamcast 0x18b424 and Complete 0x5ee17a set the counter to zero
// before reading the backpack count.
DC_ADDRESS(0x18b414, 0x76)
MAC_ADDRESS(0x1f892c, 0xf4)
DC_LOC(2327, 14)
void TSellArtifactWindow::UpdateMarketBackpack()
{
    int k = 0;
    long numInBackpack = g_dealHero->get_number_in_backpack(true);
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    while (k < MARKET_BACKPACK_SLOTS && k < numInBackpack) {
        msg.codeY = k + MARKET_BACKPACK_ICON_FIRST_ID;
        msg.extra = g_dealHero->get_backpack(
            (g_tradeBackpackScroll + k) % numInBackpack).type;
        BroadcastMessage(msg);
        k++;
    }
}

DC_ADDRESS(0x18b48c, 0x3a)
MAC_ADDRESS(0x1f8a20, 0x60)
DC_LOC(2344, 10)
void TSellArtifactWindow::increment_backpack_start()
{
    long numInBackpack = g_dealHero->get_number_in_backpack(true);
    if (numInBackpack > MARKET_BACKPACK_SLOTS) {
        g_tradeBackpackScroll = static_cast<unsigned char>(
            (g_tradeBackpackScroll + 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

DC_ADDRESS(0x18b4c8, 0x78)
MAC_ADDRESS(0x1f8a80, 0x64)
DC_LOC(2356, 10)
void TSellArtifactWindow::decrement_backpack_start()
{
    long numInBackpack = g_dealHero->get_number_in_backpack(true);
    if (numInBackpack > MARKET_BACKPACK_SLOTS) {
        g_tradeBackpackScroll = static_cast<unsigned char>(
            (g_tradeBackpackScroll + numInBackpack - 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

VA(0x005ecfe0, 0x3ba)
DC_ADDRESS(0x18b540, 0x284)
MAC_ADDRESS(0x1f8ae4, 0x2c8)  // anchor-vtable 0x6439f8 slot 9
DC_LOC(2368, 133)
int TTradeResourceWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result != 0)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    int slot;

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
                if (slot != g_offeredSelection) {
                    g_offeredSelection = slot;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
                        SetupNewTrade();
                }
                break;
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID:
                slot = msg.codeY - MARKET_BUY_WOOD_ID;
                if (slot != g_wantedSelection) {
                    g_wantedSelection = slot;
                    updateFlag = 1;
                    if (g_offeredSelection != -1)
                        SetupNewTrade();
                }
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_selectedUnits == 0)
                    break;
                if (g_dealLeftDenom) {
                    gpCurPlayer->resources[g_wantedSelection] +=
                        g_selectedUnits * g_priceRatio;
                    gpCurPlayer->resources[g_offeredSelection] -= g_selectedUnits;
                } else {
                    gpCurPlayer->resources[g_offeredSelection] -=
                        g_selectedUnits * g_priceRatio;
                    gpCurPlayer->resources[g_wantedSelection] += g_selectedUnits;
                }
                g_dealCompleted = 1;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                break;
            case MARKET_MAX_ID:
                g_selectedUnits = g_maxDealAmount;
                m_resourceSlider->SetState(g_selectedUnits);
                updateFlag = 1;
                break;
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
            case MARKET_TAB_SELL_CREATURE_ID:
                gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                g_dealCompleted = 0;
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
        return 1;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 1;
}

VA(0x005ed3a0, 0x1a2)
DC_ADDRESS(0x18b7c4, 0x110)
MAC_ADDRESS(0x1f8dac, 0x1a4)
DC_LOC(2507, 57)
void TTradeResourceWindow::SetRolloverText(int codeY)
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
                     reinterpret_cast<int>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// A gift updates the recipient's funds locally. A remote human player
// also gets a gift message.
VA(0x005ed550, 0x2f1)
DC_ADDRESS(0x18b8d4, 0x26c)
MAC_ADDRESS(0x1f8f50, 0x314)  // anchor-vtable 0x643a34 slot 9
DC_LOC(2566, 116)
int TGiveResourceWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result != 0)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    int slot;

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
                if (slot != g_offeredSelection) {
                    g_offeredSelection = slot;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
                        SetupNewTrade();
                }
                break;
            case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
            case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
            case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
            case GIVE_RECIPIENT_SLOT_6_ID:
                slot = msg.codeY - GIVE_RECIPIENT_SLOT_0_ID;
                if (slot != g_wantedSelection) {
                    g_wantedSelection = slot;
                    updateFlag = 1;
                    if (g_offeredSelection != -1)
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
                if (g_selectedUnits != 0) {
                    gpCurPlayer->resources[g_offeredSelection] -= g_selectedUnits;
                    int dest = m_slotPlayerColor[g_wantedSelection];
                    gpGame->player[dest].resources[g_offeredSelection] += g_selectedUnits;
                    if (gbRemoteOn && gpGame->player[dest].IsHuman()) {
                        CGiftMsg msg(gpGame->GetLocalPlayerGamePos(),
                                   g_offeredSelection, g_selectedUnits);
                        TransmitRemoteData(&msg, dest, false, true);
                    }
                    g_dealCompleted = 1;
                    g_offeredSelection = g_wantedSelection = -1;
                    updateFlag = 1;
                }
                break;
            case MARKET_MAX_ID:
                g_selectedUnits = g_maxDealAmount;
                m_resourceSlider->SetState(g_selectedUnits);
                updateFlag = 1;
                break;
            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                g_dealCompleted = 0;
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
        return 1;

    default:
        break;
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 1;
}

VA(0x005ed850, 0x190)
DC_ADDRESS(0x18bb40, 0x124)
MAC_ADDRESS(0x1f9264, 0x1b8)
DC_LOC(2688, 53)
void TGiveResourceWindow::SetRolloverText(int codeY)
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
                     reinterpret_cast<int>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

VA(0x005ed9e0, 0x3e2)
DC_ADDRESS(0x18bc64, 0x284)
MAC_ADDRESS(0x1f941c, 0x30c)  // anchor-vtable 0x643a70 slot 9
DC_LOC(2743, 122)
int TBuyArtifactWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    int slot;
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
                if (slot != g_offeredSelection) {
                    g_offeredSelection = slot;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
                        SetupNewTrade();
                }
                break;

            case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
            case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
            case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
            case BUY_ARTIFACT_SLOT_6_ID:
                slot = msg.codeY - BUY_ARTIFACT_SLOT_0_ID;
                if (slot != g_wantedSelection) {
                    g_wantedSelection = slot;
                    updateFlag = 1;
                    if (g_offeredSelection != -1)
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
                if (g_selectedUnits == 0)
                    break;
                if (g_dealLeftDenom) {
                    gpCurPlayer->resources[g_wantedSelection] +=
                        g_selectedUnits * g_priceRatio;
                } else {
                    gpCurPlayer->resources[g_offeredSelection] -=
                        g_selectedUnits * g_priceRatio;
                    type_artifact artifact(
                        g_availableGoods[g_wantedSelection]);
                    g_dealHero->GiveArtifact(artifact, true, true);
                    g_availableGoods[g_wantedSelection] =
                        eArtifactNone;
                }
                g_dealCompleted = 1;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_SELL_ARTIFACT_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                g_dealCompleted = 0;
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

VA(0x005eddd0, 0x188)
DC_ADDRESS(0x18bee8, 0x124)
MAC_ADDRESS(0x1f9728, 0x1b4)
DC_LOC(2871, 59)
void TBuyArtifactWindow::SetRolloverText(int codeY)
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
    case MARKET_COMMAND_ID: strcpy(gText, gBuyArtifactWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The spell book and war machines cannot be sold. Right-clicking a
// war machine still shows its details.
//
// Dreamcast 0x18c00c checks for a changed selection in each arm.
// Mac 0x1f99a4 and 0x1f99d8 join the flag checks, while mouse movement
// returns separately at 0x1f9c98. Splitting ViewArtifact into two
// calls duplicates the common call on Mac.
VA(0x005edf60, 0x75f)
DC_ADDRESS(0x18c00c, 0x36c)
MAC_ADDRESS(0x1f98dc, 0x40c)  // anchor-vtable 0x643aac slot 9
DC_LOC(2932, 171)
int TSellArtifactWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    int slot;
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
                if (slot != g_wantedSelection) {
                    g_wantedSelection = slot;
                    updateFlag = 1;
                    if (g_offeredSelection != -1)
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
                if (slot != g_offeredSelection) {
                    g_offeredSelection = slot;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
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
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_selectedUnits == 0)
                    break;
                if (g_dealLeftDenom) {
                    gpCurPlayer->resources[g_wantedSelection] +=
                        g_selectedUnits * g_priceRatio;
                    if (g_offeredSelection < kNumRoEArtifactSlots)
                        g_dealHero->remove_artifact(TArtifactSlot(g_offeredSelection));
                    else
                        g_dealHero->remove_backpack_artifact(
                            (g_tradeBackpackScroll + g_offeredSelection - kNumRoEArtifactSlots)
                            % g_dealHero->get_number_in_backpack(true));
                }
                g_dealCompleted = 1;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                break;

            // Retail bug: Both arrows recompute the price even before
            // an artifact is selected, so the slot can be -1.
            //
            // Chinese SoD 0x713ddd and 0x713df6 reach 0x712430.
            // Complete 0x5ee206 and 0x5ee343 use the unchecked index.
            case MARKET_ARTIFACT_LEFT_ARROW_ID:
                decrement_backpack_start();
                updateFlag = 1;
                SetupNewTrade();
                break;

            case MARKET_ARTIFACT_RIGHT_ARROW_ID:
                increment_backpack_start();
                updateFlag = 1;
                SetupNewTrade();
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                g_dealCompleted = 0;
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
    }

    if (updateFlag)
        Update(true);
    if (exitFlag) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005ee6c0, 0x1cf)
DC_ADDRESS(0x18c378, 0x144)
MAC_ADDRESS(0x1f9ce8, 0x210)
DC_LOC(3109, 78)
void TSellArtifactWindow::SetRolloverText(int codeY)
{
    long slot;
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
    case MARKET_DEAL_ID: strcpy(gText, gSellArtifactWindowHelp[0].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gSellArtifactWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gSellArtifactWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gSellArtifactWindowHelp[3].Rollover); break;
    case MARKET_COMMAND_ID: strcpy(gText, gSellArtifactWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, MARKET_STATUS_TEXT_ID,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

VA(0x005ee890, 0x33f)
DC_ADDRESS(0x18c4bc, 0x2f4)
MAC_ADDRESS(0x1f9ef8, 0x368)  // anchor-vtable 0x643ae8 slot 9
DC_LOC(3189, 129)
int TSellCreatureWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    int slot;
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
                if (slot != g_wantedSelection) {
                    g_wantedSelection = slot;
                    updateFlag = 1;
                    if (g_offeredSelection != -1)
                        SetupNewTrade();
                }
                break;

            case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
            case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
            case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
            case MARKET_CREATURE_SLOT_6_ID:
                slot = msg.codeY - MARKET_CREATURE_SLOT_0_ID;
                if (slot != g_offeredSelection) {
                    g_offeredSelection = slot;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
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
                                 g_dealHero, NULL, 0x77, 0x14, false, true);
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_selectedUnits == 0)
                    break;
                if (g_dealLeftDenom) {
                    gpCurPlayer->resources[g_wantedSelection] +=
                        g_selectedUnits * g_priceRatio;
                    g_dealHero->heroArmy.numTroops[g_offeredSelection] -=
                        g_selectedUnits;
                } else {
                    g_dealHero->heroArmy.numTroops[g_offeredSelection] -=
                        g_selectedUnits * g_priceRatio;
                    gpCurPlayer->resources[g_wantedSelection] +=
                        g_selectedUnits;
                }
                if (g_dealHero->heroArmy.numTroops[g_offeredSelection] == 0)
                    g_dealHero->heroArmy.armies[g_offeredSelection] =
                        eCreatureNone;
                g_dealCompleted = 1;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                break;

            case MARKET_MAX_ID:
                g_selectedUnits = g_maxDealAmount;
                m_creatureSlider->SetState(g_selectedUnits);
                updateFlag = 1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                g_offeredSelection = g_wantedSelection = -1;
                updateFlag = 1;
                g_dealCompleted = 0;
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

VA(0x005eebd0, 0x1a1)
DC_ADDRESS(0x18c7b0, 0x134)
MAC_ADDRESS(0x1fa260, 0x1bc)
DC_LOC(3324, 56)
void TSellCreatureWindow::SetRolloverText(int codeY)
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
        int slot = codeY - MARKET_CREATURE_SLOT_0_ID;
        sprintf(gText, GetArmyName(g_dealHero->heroArmy.armies[slot]));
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
                     reinterpret_cast<int>(gText));
    DrawWindow(false, MARKET_STATUS_BAR_ID, MARKET_STATUS_TEXT_ID);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}
