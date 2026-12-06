#include <stdio.h>
#include <string.h>

#include "tradpost.h"

#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "customcampaign.h"
#include "game.h"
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

// The shared body all six market entry points tail into once they have
// seeded the static market state.
static void DoMarket();

// Each slider callback stores its selected number of trades before
// refreshing the corresponding dialog. DoMarket owns the dialog pointers.
static int g_tradeUnits;
static TTradeResourceWindow* g_tradeWindow;
static TGiveResourceWindow* g_giveWindow;
static TSellCreatureWindow* g_sellCreatureWindow;

// The three slider callbacks precede the dialogs.
static void TradeResourceSlider(int state, heroWindow* parent_window)
{
    g_tradeUnits = state;
    g_tradeWindow->Update(true);
}

static void GiveResourceSlider(int state, heroWindow* parent_window)
{
    g_tradeUnits = state;
    g_giveWindow->Update(true);
}

static void SellCreatureSlider(int state, heroWindow* parent_window)
{
    g_tradeUnits = state;
    g_sellCreatureWindow->Update(true);
}

// --- the five marketplace dialog (constructor, ??_G, destructor) triples ---
// Each dialog is emitted as (constructor, ??_G, destructor) in image order.

// Every one of the five destructors is the same body.
TTradeResourceWindow::TTradeResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        "TPMrkReS.pcx",
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        "TPMrkB.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        "TPMrkBu1.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 18,
        "TPMrkBu2.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 20,
        "TPMrkBu4.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        "TPMrkBu6.def",
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        TradeResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        "iOk6432.def",
        0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TTradeResourceWindow::~TTradeResourceWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

TGiveResourceWindow::TGiveResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(151);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        "TPMrkPtS.pcx",
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(33, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 451, 58, 64, 13,
        "crest58.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 517, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 48, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        "TPMrkB.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        "TPMrkBu5.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 18,
        "TPMrkBu2.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        "TPMrkBu6.def",
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new iconWidget(333, 84, 58, 64, 49,
        "crest58.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 84, 58, 64, 50,
        "crest58.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(499, 84, 58, 64, 51,
        "crest58.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(333, 202, 58, 64, 52,
        "crest58.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 202, 58, 64, 53,
        "crest58.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(499, 202, 58, 64, 54,
        "crest58.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 320, 58, 64, 55,
        "crest58.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 151, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 269, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 387, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(326, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_0_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(409, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_1_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(492, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_2_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(326, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_3_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(409, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_4_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(492, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_5_ID,
        "TPMrkSe2.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(409, 317, 72, 91,
        GIVE_RECIPIENT_SLOT_6_ID,
        "TPMrkSe2.pcx", 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        GiveResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        "iOk6432.def",
        0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TGiveResourceWindow::~TGiveResourceWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

TBuyArtifactWindow::TBuyArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        "TPMrkAbS.pcx",
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 448, 44, 44, 8,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(268, 520, 64, 32, 5,
        "TPMrkB.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        "TPMrkBu5.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        "TPMrkBu1.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 19,
        "TPMrkBu3.def",
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new iconWidget(341, 182, 44, 44, 56,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 182, 44, 44, 57,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(506, 182, 44, 44, 58,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(341, 261, 44, 44, 59,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 261, 44, 44, 60,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(506, 261, 44, 44, 61,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 340, 44, 44, 62,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70,
        BUY_ARTIFACT_SLOT_0_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        BUY_ARTIFACT_SLOT_1_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70,
        BUY_ARTIFACT_SLOT_2_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70,
        BUY_ARTIFACT_SLOT_3_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        BUY_ARTIFACT_SLOT_4_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70,
        BUY_ARTIFACT_SLOT_5_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70,
        BUY_ARTIFACT_SLOT_6_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        "iOk6432.def",
        0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TBuyArtifactWindow::~TBuyArtifactWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

TSellArtifactWindow::TSellArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        "TPMrkAsS.pcx",
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(429, 480, 32, 32, 11,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(135, 469, 44, 44, 9,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 519, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 520, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 48, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(268, 520, 64, 32, 5,
        "TPMrkB.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 471, 64, 32, 16,
        "TPMrkBu5.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        "TPMrkBu1.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 471, 64, 32, 18,
        "TPMrkBu2.def",
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new iconWidget(148, 76, 44, 44, 84,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(207, 288, 44, 44, 85,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(148, 126, 44, 44, 86,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(22, 115, 44, 44, 87,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(201, 230, 44, 44, 88,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(148, 177, 44, 44, 89,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(70, 115, 44, 44, 90,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 230, 44, 44, 91,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 341, 44, 44, 92,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(22, 189, 44, 44, 93,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(38, 239, 44, 44, 94,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(54, 290, 44, 44, 95,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(70, 341, 44, 44, 96,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(203, 76, 44, 44, 97,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 76, 44, 44, 98,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 122, 44, 44, 99,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 168, 44, 44, 100,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 357, 44, 44, 101,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(42, 411, 44, 44, 102,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(88, 411, 44, 44, 103,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(134, 411, 44, 44, 104,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(180, 411, 44, 44, 105,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(226, 411, 44, 44, 106,
        "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new button(18, 410, 22, 46,
        MARKET_ARTIFACT_LEFT_ARROW_ID,
        "hsbtns3.def",
        0, 1, false, 75, 2));
    Widgets.push_back(new button(271, 410, 22, 46,
        MARKET_ARTIFACT_RIGHT_ARROW_ID,
        "hsbtns5.def",
        0, 1, false, 77, 2));

    Widgets.push_back(new bitmapBorder(146, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_00_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(205, 286, 48, 48,
        MARKET_ARTIFACT_SLOT_01_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(146, 124, 48, 48,
        MARKET_ARTIFACT_SLOT_02_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(20, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_03_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(199, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_04_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(146, 175, 48, 48,
        MARKET_ARTIFACT_SLOT_05_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(68, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_06_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(247, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_07_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(152, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_08_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(20, 187, 48, 48,
        MARKET_ARTIFACT_SLOT_09_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(36, 237, 48, 48,
        MARKET_ARTIFACT_SLOT_10_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(52, 288, 48, 48,
        MARKET_ARTIFACT_SLOT_11_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(68, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_12_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(201, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_13_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(247, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_14_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(247, 120, 48, 48,
        MARKET_ARTIFACT_SLOT_15_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(247, 166, 48, 48,
        MARKET_ARTIFACT_SLOT_16_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(247, 355, 48, 48,
        MARKET_ARTIFACT_SLOT_17_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(40, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_18_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(86, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_19_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(132, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_20_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(178, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_21_ID,
        "TPMrkSe3.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(224, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_22_ID,
        "TPMrkSe3.pcx", 0x800));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        "iOk6432.def",
        0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TSellArtifactWindow::~TSellArtifactWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

TSellCreatureWindow::TSellCreatureWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        "TPMrkCrS.pcx",
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        "bigfont.fnt",
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        "smalfont.fnt",
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 450, 58, 64, 10,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 518, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 93, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        "TPMrkB.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        "TPMrkBu5.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        "TPMrkBu1.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        "TPMrkBu6.def",
        0, 1, false, 0, 2));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        "resource.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        "resource.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        "resource.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        "resource.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        "resource.def",
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        "resource.def",
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        "resource.def",
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        "smalfont.fnt",
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        "TPMrkSe1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        "TPMrkSe1.pcx", 0x800));

    Widgets.push_back(new iconWidget(45, 123, 58, 64, 132,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 123, 58, 64, 133,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(211, 123, 58, 64, 134,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(45, 221, 58, 64, 135,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 221, 58, 64, 136,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(211, 221, 58, 64, 137,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 319, 58, 64, 138,
        "twcrport.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(38, 120, 72, 90, MARKET_CREATURE_SLOT_0_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(121, 120, 72, 90,
        MARKET_CREATURE_SLOT_1_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(204, 120, 72, 90,
        MARKET_CREATURE_SLOT_2_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(38, 218, 72, 90,
        MARKET_CREATURE_SLOT_3_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(121, 218, 72, 90,
        MARKET_CREATURE_SLOT_4_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(204, 218, 72, 90,
        MARKET_CREATURE_SLOT_5_ID,
        "TPMrkSe4.pcx",
        0x800));
    Widgets.push_back(new bitmapBorder(121, 316, 72, 90,
        MARKET_CREATURE_SLOT_6_ID,
        "TPMrkSe4.pcx",
        0x800));

    m_creatureSlider = new slider(231, 490, 137, 16, 6, 11,
        SellCreatureSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_creatureSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        "iOk6432.def",
        0, 1, true, 28, 2);
    okButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TSellCreatureWindow::~TSellCreatureWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// Reading them side by side is what identifies them:

static unsigned char g_backpackStart;

// The marketplace artifact list borrows either game::marketArtifacts or a
// TBlackMarket::artifacts array.
static TArtifact* g_marketArtifacts;
static hero* g_marketHero;
static int g_leftSelection;
static int g_marketCount;
static int g_marketWindowId;
static int g_marketSource;

// The remaining two constructed dialog objects (their trade/give/creature
// siblings and g_tradeUnits are declared ahead of the dialog band above,
// where the slider callbacks reach them).
static TBuyArtifactWindow* g_buyWindow;
static TSellArtifactWindow* g_sellArtWindow;

// The left selection gives up a resource, equipped artifact, backpack item
// or army slot. The right selection chooses the resource, recipient or
// artifact received. Each successful deal sets the accepted-message flag.
static int g_tradeAccepted;
static int g_rightSelection;

// ComputeTradeRatios writes the trade ratio, its denomination and the
// slider limit through iInTradeRatio, bInLeftDenominated and iInMaxUnitsToTrade.
static int g_leftDenominated;
static int g_maxTradeUnits;
static int g_tradeRatio;

// The window origin DoMarket stamps (0x64, 3) before constructing each dialog
// and passes as the (x2, y2) constructor arguments.
static int g_marketWindowX;
static int g_marketWindowY;

static unsigned short g_marketValues[8] = {
    0, 250, 500, 250, 500, 500, 500, 1
};
static unsigned short g_artifactMarketValues[8] = {
    0, 125, 250, 125, 250, 250, 250, 1
};
// The resource-column row Y coordinates the Trade/Give/Buy Updates stamp on
// each value widget (WIDGET_SET_Y).
static int g_resourceValueWidgetY[8] = {
    230, 230, 230, 309, 309, 309, 388, 497
};
// Two single-use tables the sell-creature Update reads: the per-army-row Y
// coordinates it stamps on each populated creature widget (WIDGET_SET_Y) and
// the char* caption it copies into the left-column label. Referenced only by
// TSellCreatureWindow::Update. Complete's eight initialized positions agree
// on both architectures: seven army rows, then 518, the Y of this window's
// bottom text widget (textWidget at y 518 in its constructor).
static int g_creatureRowY[8] = {
    191, 191, 191, 289, 289, 289, 387, 518
};

// The former subtitle cell is gSpecialBuildingNames[2][0].

// Freelancer-guild captions read quick-view entry 213. This table cell
// is not separately allocated market storage.

static void CountMarkets()
{
    g_marketCount = 0;
    for (int i = 0; i < gpCurPlayer->numTowns; ++i) {
        town* currentTown = gpGame->GetTown(gpCurPlayer->towns[i]);
        if (currentTown->HasBuilding(MARKETPLACE_ID, true))
            ++g_marketCount;
    }
    if (g_marketCount > 10)
        g_marketCount = 10;
}

void DoArtifactMerchants()
{
    if (gpTownManager->currTown->occupyingHero == -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[gpTownManager->currTown->townType][0]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    g_marketArtifacts = gpGame->marketArtifacts;
    CountMarkets();
    g_marketHero = gpGame->GetHero(
        gpTownManager->currTown->occupyingHero);
    g_marketWindowId = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

void doFreelancersGuild(hero* inHero)
{
    g_marketCount = 5;
    g_marketHero = inHero;
    g_marketArtifacts = gpGame->marketArtifacts;
    g_marketWindowId = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_FREELANCER;
    DoMarket();
}

void DoFreelancersGuild(town* currentTown)
{
    if (currentTown->occupyingHero == -1) {
        sprintf(gText, GameText->GetText(GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT),
                gSpecialBuildingNames[currentTown->townType][4]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    g_marketArtifacts = gpGame->marketArtifacts;
    CountMarkets();
    g_marketHero = gpGame->GetHero(currentTown->occupyingHero);
    g_marketWindowId = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

void DoMarketplace()
{
    g_marketArtifacts = gpGame->marketArtifacts;
    CountMarkets();
    g_marketHero = gpGame->GetHero(
        gpTownManager->currTown->occupyingHero);
    g_marketWindowId = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    DoMarket();
}

void DoTradingPost()
{
    g_marketCount = 5;
    g_marketArtifacts = gpGame->marketArtifacts;
    g_marketWindowId = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_TRADING_POST;
    DoMarket();
}

void DoBlackMarket(hero* inHero, TArtifact* blackArtifacts)
{
    g_marketHero = inHero;
    g_marketArtifacts = blackArtifacts;
    g_marketCount = 5;
    g_marketWindowId = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_BLACK_MARKET;
    DoMarket();
}

// The shared marketplace modal loop every entry point tails into. It builds the
// dialog g_marketWindowId selects, seeds the shared trade selection, runs the
// dialog modally, then follows gpWindowManager->dialogReturn from one pane to the
// next until a window requests the exit command. Row 845 stores
// gpWindowManager->dialogReturn at case depth right after the last delete, and
// every other case's `break` row sits one line after its delete row.
static void DoMarket()
{
    message msg;

    g_marketWindowX = 0x64;
    g_marketWindowY = 3;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);

    while (g_marketWindowId != MARKET_COMMAND_ID) {
        switch (g_marketWindowId) {
        case MARKET_WINDOW_TRADE:
            g_tradeWindow = new TTradeResourceWindow(g_marketWindowX, g_marketWindowY);
            if (g_tradeWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = 0;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_tradeWindow->BroadcastMessage(msg);
            g_tradeAccepted = 0;
            g_backpackStart = 0;
            g_leftSelection = -1;
            g_rightSelection = -1;
            g_tradeUnits = 0;
            g_tradeWindow->Update(false);
            g_tradeWindow->DoModal(false);
            delete g_tradeWindow;
            g_marketWindowId = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_GIVE: {
            g_giveWindow = new TGiveResourceWindow(g_marketWindowX, g_marketWindowY);
            if (g_giveWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = 0;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_giveWindow->BroadcastMessage(msg);
            g_tradeAccepted = 0;
            g_backpackStart = 0;
            g_leftSelection = -1;
            g_rightSelection = -1;
            g_tradeUnits = 0;
            g_giveWindow->m_recipientCount = 0;
            for (int i = 0; i < kNumPlayers; ++i) {
                if (i != giCurPlayer && gpGame->playerDead[i] == 0) {
                    g_giveWindow->m_slotPlayerColor[g_giveWindow->m_recipientCount] = i;
                    ++g_giveWindow->m_recipientCount;
                }
            }
            g_giveWindow->Update(false);
            g_giveWindow->DoModal(false);
            delete g_giveWindow;
            g_marketWindowId = gpWindowManager->dialogReturn;
            break;
        }

        case MARKET_WINDOW_BUY:
            g_buyWindow = new TBuyArtifactWindow(g_marketWindowX, g_marketWindowY);
            if (g_buyWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = 0;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_buyWindow->BroadcastMessage(msg);
            g_tradeAccepted = 0;
            g_backpackStart = 0;
            g_leftSelection = -1;
            g_rightSelection = -1;
            g_tradeUnits = 0;
            g_buyWindow->Update(false);
            g_buyWindow->DoModal(false);
            delete g_buyWindow;
            g_marketWindowId = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_ARTIFACT:
            g_sellArtWindow = new TSellArtifactWindow(g_marketWindowX, g_marketWindowY);
            if (g_sellArtWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = 0;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_sellArtWindow->BroadcastMessage(msg);
            g_tradeAccepted = 0;
            g_backpackStart = 0;
            g_leftSelection = -1;
            g_rightSelection = -1;
            g_tradeUnits = 0;
            g_sellArtWindow->Update(false);
            g_sellArtWindow->DoModal(false);
            delete g_sellArtWindow;
            g_marketWindowId = gpWindowManager->dialogReturn;
            break;

        case MARKET_WINDOW_SELL_CREATURE:
            g_sellCreatureWindow = new TSellCreatureWindow(g_marketWindowX, g_marketWindowY);
            if (g_sellCreatureWindow == NULL)
                MemError();
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.codeY = 0;
            msg.extra = gpGame->GetLocalPlayerGamePos();
            g_sellCreatureWindow->BroadcastMessage(msg);
            g_tradeAccepted = 0;
            g_backpackStart = 0;
            g_leftSelection = -1;
            g_rightSelection = -1;
            g_tradeUnits = 0;
            g_sellCreatureWindow->Update(false);
            g_sellCreatureWindow->DoModal(false);
            delete g_sellCreatureWindow;
            g_marketWindowId = gpWindowManager->dialogReturn;
            break;

        default:
            g_marketWindowId = MARKET_COMMAND_ID;
            break;
        }
    }
}

void TSellArtifactWindow::update_sell_artifact_widget(message& msg, long i)
{
    type_artifact artifact;
    if (i < kNumArtifactSlots) {
        artifact = g_marketHero->get_artifact(TArtifactSlot(i));
    } else {
        long numInBackpack = g_marketHero->get_number_in_backpack(true);
        if (numInBackpack < 6)
            artifact = g_marketHero->get_backpack(i - 18);
        else
            artifact = g_marketHero->get_backpack(
                ((g_backpackStart & 0xff) + i - 18) % numInBackpack);
    }

    if (artifact.type == eArtifactNone) {
        msg.codeY = i + 0x54;
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.codeY = i + 0x54;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = artifact.type;
    }
    BroadcastMessage(msg);
    if (g_leftSelection == i)
        msg.codeX = widget::WIDGET_SET_STATUS;
    else
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    msg.codeY = MARKET_ARTIFACT_SLOT_00_ID + i;
}

void TTradeResourceWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TTradeResourceWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TTradeResourceWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TGiveResourceWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TGiveResourceWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TGiveResourceWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TBuyArtifactWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TBuyArtifactWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TBuyArtifactWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellArtifactWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellArtifactWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TSellArtifactWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellCreatureWindow::SetWidgetOn(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

void TSellCreatureWindow::SetWidgetOff(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

void TSellCreatureWindow::SetWidgetDisabled(short id)
{
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Refreshes the resource-trade dialog: the exchange-description line (with
// singular/plural agreement on both sides), the market title, the panel enable-dim
// state, the Artifact-Merchant and Freelancer's-Guild tab gates, and the two-column
// loop over the sell and buy resources (icon, stock, exchange ratio, highlight). The
// final repaint is bUpdate-gated.
void TTradeResourceWindow::Update(bool bUpdate)
{
    int iTempMaxUnitsToTrade;
    int bTempLeftDenominated;
    int iTempTradeRatio;
    message msg;
    msg.id = MESSAGE_WIDGET;

    if (g_leftSelection != -1 && g_rightSelection != -1 &&
        g_leftSelection != g_rightSelection) {
        int iLeftQty, rightQty;
        const char* wordLeft;
        const char* wordRight;
        if (g_leftDenominated) {
            iLeftQty = g_tradeRatio;
            rightQty = 1;
        } else {
            rightQty = g_tradeRatio;
            iLeftQty = 1;
        }
        wordRight = rightQty > 1 ? (*GameText)[GENERAL_TEXT_UNITS]
                                : (*GameText)[GENERAL_TEXT_UNIT];
        wordLeft = iLeftQty > 1 ? (*GameText)[GENERAL_TEXT_UNITS]
                              : (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_RESOURCE_OFFER_FORMAT],
                iLeftQty, wordLeft, gResourceNames[g_rightSelection],
                rightQty, wordRight, gResourceNames[g_leftSelection]);
    } else {
        if (g_tradeAccepted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 2;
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
    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 0xe;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0xf;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_leftSelection != -1 && g_rightSelection != -1 &&
        g_leftSelection != g_rightSelection) {
        SetWidgetOn(5);
        SetWidgetOn(7);
        SetWidgetOn(3);
        SetWidgetOn(4);
        SetWidgetOn(0xb);
        SetWidgetOn(0xc);
        m_resourceSlider->enable(true);
    } else {
        SetWidgetDisabled(5);
        SetWidgetDisabled(7);
        SetWidgetOff(0xb);
        SetWidgetOff(4);
        SetWidgetOff(3);
        SetWidgetOff(0xc);
        m_resourceSlider->SetState(0);
        SetWidgetDisabled(6);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_marketHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != TOWN_TOWER &&
         gpTownManager->currTown->townType != TOWN_DUNGEON) ||
        !gpTownManager->currTown->HasBuilding(17, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_marketHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        gpTownManager->currTown->townType != TOWN_STRONGHOLD ||
        !gpTownManager->currTown->HasBuilding(21, false)) {
        SetWidgetOff(MARKET_TAB_SELL_CREATURE_ID);
    } else {
        SetWidgetOn(MARKET_TAB_SELL_CREATURE_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_leftSelection != -1 && g_rightSelection != -1 &&
            g_leftSelection != g_rightSelection) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = 3;
                msg.extra = g_leftSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftDenominated)
                    sprintf(gText, "%d",
                            g_tradeUnits);
                else
                    sprintf(gText, "%d",
                            g_tradeUnits * g_tradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 0xb;
                msg.extra = g_rightSelection;
                BroadcastMessage(msg);
                if (g_leftDenominated)
                    sprintf(gText, "%d",
                            g_tradeUnits * g_tradeRatio);
                else
                    sprintf(gText, "%d",
                            g_tradeUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = 0x15 + i;
                msg.extra = 6;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = 0x23 + i;
                BroadcastMessage(msg);
                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0x23 + i;
                sprintf(gText, "%d",
                        gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                if (g_leftSelection == i)
                    msg.codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = 0x2a + i;
                msg.extra = 6;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = 0x4d + i;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0x4d + i;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftSelection != -1) {
                    if (g_leftSelection == i) {
                        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_NOT_AVAILABLE]);
                    } else {
                        ComputeTradeRatios(g_leftSelection, i,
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
                if (g_rightSelection == i)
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
        DrawWindow(true, 0xffff0001, 0xffff);
}

void TGiveResourceWindow::Update(bool bUpdate)
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    if (g_leftSelection != -1 && g_rightSelection != -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_RESOURCE_FORMAT],
                gResourceNames[g_leftSelection],
                gColors[
                    m_slotPlayerColor[g_rightSelection]]);
    } else {
        if (g_tradeAccepted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_MORE_PROMPT]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_GIVE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 2;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, GameText->GetText(GENERAL_TEXT_MARKETPLACE));
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(gText, GameText->GetText(GENERAL_TEXT_TRADING_POST));
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(gText, gQuickViewText[213]);
        break;
    }
    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 14;
    sprintf(gText, GameText->GetText(GENERAL_TEXT_KINGDOM_RESOURCES));
    BroadcastMessage(msg);

    strcpy(gText, GameText->GetText(GENERAL_TEXT_PLAYERS));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 15;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    int widgetOff = 6;
    if (g_leftSelection != -1 && g_rightSelection != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(4);
        SetWidgetOn(12);
        SetWidgetOn(MARKET_MAX_ID);
        SetWidgetOn(3);
        SetWidgetOn(13);
        m_resourceSlider->enable(true);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(4);
        SetWidgetOff(12);
        SetWidgetDisabled(MARKET_MAX_ID);
        SetWidgetOff(3);
        SetWidgetOff(13);
        m_resourceSlider->SetState(0);
        SetWidgetDisabled(6);
    }

    if (g_marketSource != MARKET_SOURCE_TRADING_POST && g_marketHero
        && g_marketSource != MARKET_SOURCE_FREELANCER
        && (gpTownManager->currTown->townType == TOWN_TOWER
            || gpTownManager->currTown->townType == TOWN_DUNGEON)
        && gpTownManager->currTown->HasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_leftSelection != -1 && g_rightSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = 3;
                msg.extra = g_leftSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                int quantityPerTrade = g_tradeRatio;
                if (g_leftDenominated)
                    sprintf(gText,
                            "%d",
                            g_tradeUnits);
                else
                    sprintf(gText,
                            "%d",
                            g_tradeUnits * quantityPerTrade);
            } else {
                msg.extra = m_slotPlayerColor[g_rightSelection];
                msg.codeY = 13;
                BroadcastMessage(msg);
                strcpy(gText,
                       gColors[
                           m_slotPlayerColor[g_rightSelection]]);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 12;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = resource + 21;
                msg.extra = widgetOff;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + resource;
                BroadcastMessage(msg);
                msg.codeY = resource + 35;
                BroadcastMessage(msg);

                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = resource + 35;
                sprintf(gText,
                        "%d",
                        gpCurPlayer->resources[resource]);
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[resource];
                BroadcastMessage(msg);

                msg.codeX =
                    g_leftSelection == resource ? widget::WIDGET_SET_STATUS
                                                   : widgetOff;
                msg.codeY = MARKET_SELL_WOOD_ID + resource;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                if (resource < m_recipientCount) {
                    strcpy(gText,
                           gColors[m_slotPlayerColor[resource]]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = resource + 77;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widgetOff;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = resource + 49;
                    msg.extra = m_slotPlayerColor[resource];
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widgetOff;
                    BroadcastMessage(msg);
                } else {
                    msg.codeX = widgetOff;
                    msg.codeY = resource + 77;
                    msg.extra = widgetOff;
                    BroadcastMessage(msg);
                    msg.codeY = resource + 49;
                    BroadcastMessage(msg);
                }

                msg.extra = widget::WIDGET_ACTIVE;
                msg.codeY = GIVE_RECIPIENT_SLOT_0_ID + resource;
                BroadcastMessage(msg);

                msg.codeX =
                    g_rightSelection == resource ? widget::WIDGET_SET_STATUS
                                               : widgetOff;
                msg.codeY = GIVE_RECIPIENT_SLOT_0_ID + resource;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// Refreshes the buy-artifact dialog: the exchange-rate/idle title, the market
// subtitle, the panel enable-dim state, and a two-column loop over the paying
// resources and the artifact-for-sale slots. The final repaint is
// bUpdate-gated. qty is chosen first, then one of two singular/plural lookups;
// the two idle titles are separate sprintf calls; the resource message fields
// come before formatting its count; the common icon command precedes the column
// split, and its second-column assignment is repeated.
void TBuyArtifactWindow::Update(bool bUpdate)
{
    int iTempMaxUnitsToTrade;
    int bTempLeftDenominated;
    int iTempTradeRatio;
    message msg;
    msg.id = MESSAGE_WIDGET;

    if (g_leftSelection != -1 && g_rightSelection != -1) {
        int qty = g_leftDenominated ? 1 : g_tradeRatio;
        const char* word;
        if (qty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ARTIFACT_FOR_RESOURCE_FORMAT],
                akArtifactTraits[g_marketArtifacts[g_rightSelection]].m_name,
                qty, word, gResourceNames[g_leftSelection]);
    } else {
        if (g_tradeAccepted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 2;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(gText, gSpecialBuildingNames[2][0]);
        break;
    case MARKET_SOURCE_BLACK_MARKET:
        sprintf(gText, (*GameText)[GENERAL_TEXT_BLACK_MARKET]);
        break;
    }

    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 0xe;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0xf;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_leftSelection == -1 || g_rightSelection == -1) {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(4);
        SetWidgetOff(8);
        SetWidgetOff(0xc);
        SetWidgetOff(3);
    } else {
        if (g_tradeUnits != 0) {
            SetWidgetOn(MARKET_DEAL_ID);
        } else {
            SetWidgetDisabled(MARKET_DEAL_ID);
        }
        SetWidgetOn(4);
        SetWidgetOn(3);
        SetWidgetOn(8);
        SetWidgetOn(0xc);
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

    for (int col = 0; col < 2; ++col) {
        if (g_leftSelection != -1 && g_rightSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (col == 0) {
                msg.extra = g_leftSelection;
                msg.codeY = 3;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftDenominated)
                    sprintf(gText, "%d",
                            g_tradeUnits);
                else
                    sprintf(gText, "%d",
                            g_tradeUnits * g_tradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 8;
                msg.extra = g_marketArtifacts[g_rightSelection];
                BroadcastMessage(msg);
                sprintf(gText, "%d",
                        g_tradeUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            // Both columns share the quantity-text broadcast.
            BroadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (col == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = 0x15 + i;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = 0x23 + i;
                BroadcastMessage(msg);
                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0x23 + i;
                sprintf(gText, "%d",
                        gpCurPlayer->resources[i]);
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = g_resourceValueWidgetY[i];
                BroadcastMessage(msg);
                msg.codeX = (g_leftSelection == i) ? widget::WIDGET_SET_STATUS
                                                     : widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_SELL_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                if (g_marketArtifacts[i] != eArtifactNone) {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.codeY = 0x38 + i;
                    BroadcastMessage(msg);
                    msg.codeY = 0x4d + i;
                    BroadcastMessage(msg);
                    msg.extra = widget::WIDGET_ACTIVE;
                    msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    BroadcastMessage(msg);
                    if (g_leftSelection != -1) {
                        ComputeTradeRatios(g_leftSelection, i,
                            &iTempTradeRatio, &bTempLeftDenominated,
                            &iTempMaxUnitsToTrade);
                        sprintf(gText, "1/%d", iTempTradeRatio);
                    } else {
                        sprintf(gText, "");
                    }
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = 0x4d + i;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);
                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = 0x38 + i;
                    msg.extra = g_marketArtifacts[i];
                    BroadcastMessage(msg);
                } else {
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = 0x38 + i;
                    BroadcastMessage(msg);
                    msg.codeY = 0x4d + i;
                    BroadcastMessage(msg);
                    msg.extra = widget::WIDGET_ACTIVE;
                    msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    BroadcastMessage(msg);
                }
                msg.codeX = (g_rightSelection == i) ? widget::WIDGET_SET_STATUS
                                                 : widget::WIDGET_CLEAR_STATUS;
                msg.codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TSellArtifactWindow::Update(bool bUpdate)
{
    int iTempMaxUnitsToTrade;
    int bTempLeftDenominated;
    int iTempTradeRatio;
    message msg;
    int art;
    int iRightQty;
    msg.id = MESSAGE_WIDGET;

    if (g_leftSelection != -1 && g_rightSelection != -1) {
        if (g_leftDenominated)
            iRightQty = g_tradeRatio;
        else
            iRightQty = 1;
        if (g_leftSelection < kNumArtifactSlots) {
            art = g_marketHero->get_artifact(TArtifactSlot(g_leftSelection)).type;
        } else {
            art = g_marketHero->get_backpack(
                (g_backpackStart + g_leftSelection - kNumArtifactSlots)
                % g_marketHero->get_number_in_backpack(true)).type;
        }
        sprintf(gText, GameText->GetText(GENERAL_TEXT_TRADE_RESOURCE_FOR_ARTIFACT_FORMAT),
                iRightQty,
                (iRightQty > 1) ? GameText->GetText(GENERAL_TEXT_UNITS)
                                : GameText->GetText(GENERAL_TEXT_UNIT),
                gResourceNames[g_rightSelection], akArtifactTraits[art].m_name);
    } else if (g_tradeAccepted) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
    } else {
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 2;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[2][0]);
    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 0xe;
    sprintf(gText, GameText->GetText(GENERAL_TEXT_HERO_ARTIFACTS_FORMAT), g_marketHero->name);
    BroadcastMessage(msg);

    strcpy(gText, GameText->GetText(GENERAL_TEXT_TRADE_AVAILABLE));
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0xf;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_leftSelection != -1 && g_rightSelection != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(4);
        SetWidgetOn(0xb);
        SetWidgetOn(0xc);
        SetWidgetOn(9);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(4);
        SetWidgetOff(0xb);
        SetWidgetOff(0xc);
        SetWidgetOff(9);
    }

    if (g_marketHero->get_number_in_backpack(true) < 6) {
        SetWidgetDisabled(MARKET_ARTIFACT_LEFT_ARROW_ID);
        SetWidgetDisabled(MARKET_ARTIFACT_RIGHT_ARROW_ID);
    }

    for (int i2 = 0; i2 < 2; ++i2) {
        if (g_leftSelection != -1 && g_rightSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (i2 == 0) {
                msg.codeY = 9;
                if (g_leftSelection < kNumArtifactSlots) {
                    msg.extra = g_marketHero->get_artifact(TArtifactSlot(
                        g_leftSelection)).type;
                } else {
                    msg.extra = g_marketHero->get_backpack(
                        (g_backpackStart + g_leftSelection - kNumArtifactSlots)
                        % g_marketHero->get_number_in_backpack(true)).type;
                }
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftDenominated)
                    sprintf(gText, "%d", g_tradeUnits);
                else
                    sprintf(gText, "%d",
                            g_tradeUnits * g_tradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.extra = g_rightSelection;
                msg.codeY = 0xb;
                BroadcastMessage(msg);
                if (g_leftDenominated)
                    sprintf(gText, "%d",
                            g_tradeUnits * g_tradeRatio);
                else
                    sprintf(gText, "%d", g_tradeUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (i2 == 1) {
                msg.codeY = i + 0x2a;
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = i + 0x4d;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = i + 0x4d;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftSelection != -1) {
                    ComputeTradeRatios(g_leftSelection, i,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    sprintf(gText, "%d",
                            iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);
                msg.codeX = (g_rightSelection == i) ? widget::WIDGET_SET_STATUS
                                                 : widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
        if (i2 == 0) {
            for (int slot = 0; slot < 0x17; ++slot) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_ARTIFACT_SLOT_00_ID + slot;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                update_sell_artifact_widget(msg, slot);
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// Refreshes every widget of the sell-creature dialog from the current trade
// selection: the header line, the fixed labels, the enable/dim state of the
// panels and slider, and, in a two-pane loop, each army slot (creature icon +
// count) and each buy-resource button (icon, exchange ratio, highlight). The
// final repaint is gated by bUpdate.
// The icon message is set before the column split and repeated in the
// resource column.
void TSellCreatureWindow::Update(bool bUpdate)
{
    int iTempMaxUnitsToTrade;
    int bTempLeftDenominated;
    int iTempTradeRatio;
    message msg;
    int iRightQty;
    int iLeftQty;
    msg.id = MESSAGE_WIDGET;

    if (g_leftSelection != -1 && g_rightSelection != -1) {
        if (g_leftDenominated) {
            iLeftQty = g_tradeRatio;
            iRightQty = 1;
        } else {
            iLeftQty = 1;
            iRightQty = g_tradeRatio;
        }
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_CREATURE_FOR_RESOURCE_FORMAT], iLeftQty,
                iLeftQty > 1 ? (*GameText)[GENERAL_TEXT_UNITS]
                             : (*GameText)[GENERAL_TEXT_UNIT],
                gResourceNames[g_rightSelection], iRightQty,
                iRightQty > 1
                    ? akCreatureTypeTraits[
                          g_marketHero->heroArmy.armies[g_leftSelection]]
                          .m_plural_name
                    : akCreatureTypeTraits[
                          g_marketHero->heroArmy.armies[g_leftSelection]]
                          .m_name);
    } else {
        if (g_tradeAccepted)
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 2;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[6][4]);
    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 14;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT], g_marketHero->name);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 15;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    int widgetOff = 6;
    if (g_leftSelection != -1 && g_rightSelection != -1) {
        SetWidgetOn(MARKET_DEAL_ID);
        SetWidgetOn(MARKET_MAX_ID);
        SetWidgetOn(4);
        SetWidgetOn(11);
        SetWidgetOn(12);
        SetWidgetOn(10);
        m_creatureSlider->enable(true);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetDisabled(MARKET_MAX_ID);
        SetWidgetOff(4);
        SetWidgetOff(11);
        SetWidgetOff(12);
        SetWidgetOff(10);
        m_creatureSlider->SetState(0);
        SetWidgetDisabled(6);
    }

    if (g_marketSource == MARKET_SOURCE_FREELANCER) {
        // These four tabs are cleared with SetWidgetOff (0x1006).
        SetWidgetOff(MARKET_TAB_TRADE_ID);
        SetWidgetOff(MARKET_TAB_GIVE_ID);
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
        SetWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_leftSelection != -1 && g_rightSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = 10;
                msg.extra = g_marketHero->heroArmy.armies[g_leftSelection] + 2;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftDenominated)
                    sprintf(gText,
                            "%d",
                            g_tradeUnits);
                else
                    sprintf(gText,
                            "%d",
                            g_tradeUnits * g_tradeRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 11;
                msg.extra = g_rightSelection;
                BroadcastMessage(msg);
                if (g_leftDenominated)
                    sprintf(gText,
                            "%d",
                            g_tradeUnits * g_tradeRatio);
                else
                    sprintf(gText,
                            "%d",
                            g_tradeUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 12;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        // Seven rows per pane: the hero's army slots on the creature side
        // (side 0) and the resources on the other; the bound is the resource
        // count, equal to armyGroup::ARMY_GROUP_SLOT_COUNT.
        for (int row = 0; row < NUM_RESOURCES; ++row) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_CREATURE_SLOT_0_ID + row;
                msg.extra = widgetOff;
                BroadcastMessage(msg);

                if (g_marketHero->heroArmy.numTroops[row] == 0) {
                    msg.codeY = row + 132;
                    BroadcastMessage(msg);
                    msg.codeY = row + 35;
                } else {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widget::WIDGET_ACTIVE;
                    BroadcastMessage(msg);

                    msg.codeY = row + 132;
                    msg.extra = widgetOff;
                    BroadcastMessage(msg);

                    msg.codeY = row + 35;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = row + 132;
                    msg.extra = g_marketHero->heroArmy.armies[row] + 2;
                    BroadcastMessage(msg);

                    sprintf(gText,
                            "%d",
                            g_marketHero->heroArmy.numTroops[row]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = row + 35;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_Y;
                    msg.extra = g_creatureRowY[row];
                }
                BroadcastMessage(msg);

                msg.codeX = g_leftSelection == row
                    ? widget::WIDGET_SET_STATUS : widgetOff;
                msg.codeY = MARKET_CREATURE_SLOT_0_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = row + 42;
                msg.extra = widgetOff;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + row;
                BroadcastMessage(msg);
                msg.codeY = row + 77;
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + 77;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_leftSelection != -1) {
                    ComputeTradeRatios(g_leftSelection, row,
                                       &iTempTradeRatio,
                                       &bTempLeftDenominated,
                                       &iTempMaxUnitsToTrade);
                    if (!bTempLeftDenominated && iTempTradeRatio != 1)
                        sprintf(gText,
                                "1/%d",
                                iTempTradeRatio);
                    else
                        sprintf(gText,
                                "%d",
                                iTempTradeRatio);
                } else {
                    sprintf(gText, "");
                }
                BroadcastMessage(msg);

                msg.codeX =
                    g_rightSelection == row ? widget::WIDGET_SET_STATUS
                                               : widgetOff;
                msg.codeY = MARKET_BUY_WOOD_ID + row;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            }
        }
    }

    if (bUpdate)
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

long get_market_value(EGameResource resource)
{
    return g_marketValues[resource + 1];
}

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

// bInLeftDenominated, iInMaxUnitsToTrade.
void TTradeResourceWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    float leftValue = static_cast<float>(g_marketValues[inLeftResource + 1])
        * fTradingPostEfficency[g_marketCount];
    float ratio = static_cast<float>(g_marketValues[inRightResource + 1]) / leftValue;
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

void TGiveResourceWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    *iInTradeRatio = 1;
    *iInMaxUnitsToTrade = gpCurPlayer->resources[inLeftResource];
}

void TBuyArtifactWindow::ComputeTradeRatios(int inLeftResource,
    int inRightResource, int* iInTradeRatio, int* bInLeftDenominated,
    int* iInMaxUnitsToTrade)
{
    *bInLeftDenominated = 0;
    float leftValue = static_cast<float>(g_artifactMarketValues[inLeftResource + 1])
        * fArtifactEfficency[g_marketCount];
    float artifactValue = static_cast<float>(
        akArtifactTraits[g_marketArtifacts[inRightResource]].m_cost);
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

void TSellArtifactWindow::ComputeTradeRatios(int inLeftResource, int inRightResource, int* iInTradeRatio, int* bInLeftDenominated, int* iInMaxUnitsToTrade)
{
    type_artifact artifact;
    if (inLeftResource < kNumArtifactSlots)
        artifact = g_marketHero->get_artifact(TArtifactSlot(inLeftResource));
    else
        // Retail bug: the backpack index ignores g_backpackStart, which
        // update, windowHandler's sale and update_sell_artifact_widget apply,
        // so a scrolled backpack is priced from the unscrolled row.
        artifact = g_marketHero->get_backpack(inLeftResource - kNumArtifactSlots);

    float leftValue =
        static_cast<float>(akArtifactTraits[artifact.type].m_cost)
        * fArtifactEfficency[g_marketCount];
    float marketValue =
        static_cast<float>(g_marketValues[inRightResource + 1]);
    float result = leftValue / marketValue;
    if (result < 1.0f)
        result = 1.0f;

    *bInLeftDenominated = 1;
    *iInTradeRatio = static_cast<long>(result + 0.5);
    *iInMaxUnitsToTrade = 1;
}

// The left column is the hero's army; the exchange is the resource's market
// value over the creature's gold cost scaled by efficiency. When each creature
// buys at least one unit of the resource the ratio is left-denominated; below
// that it inverts to units-per-resource. The tradeable count is the stack size
// (less one when it is the hero's only army) divided by the ratio.
void TSellCreatureWindow::ComputeTradeRatios(int inLeftResource, int inRightResource, int* iInTradeRatio, int* bInLeftDenominated, int* iInMaxUnitsToTrade)
{
    float denominator = static_cast<float>(akCreatureTypeTraits[
                            g_marketHero->heroArmy.armies[inLeftResource]].cost[GOLD])
                      * fCreatureEfficency[g_marketCount];
    float ratio = static_cast<float>(g_marketValues[inRightResource + 1]) / denominator;
    if (ratio >= 1.0f) {
        *bInLeftDenominated = 0;
        *iInTradeRatio = static_cast<long>(ratio + 0.5);
        if (g_marketHero->heroArmy.GetNumArmies() == 1)
            *iInMaxUnitsToTrade =
                (g_marketHero->heroArmy.numTroops[inLeftResource] - 1) / *iInTradeRatio;
        else
            *iInMaxUnitsToTrade =
                g_marketHero->heroArmy.numTroops[inLeftResource] / *iInTradeRatio;
    } else {
        if (ratio == 0.0f) {
            *bInLeftDenominated = 1;
            *iInTradeRatio = 0;
            *iInMaxUnitsToTrade = 0;
        } else {
            *bInLeftDenominated = 1;
            *iInTradeRatio = static_cast<long>(1.0f / ratio + 0.5);
            if (g_marketHero->heroArmy.GetNumArmies() == 1)
                *iInMaxUnitsToTrade =
                    g_marketHero->heroArmy.numTroops[inLeftResource] - 1;
            else
                *iInMaxUnitsToTrade =
                    g_marketHero->heroArmy.numTroops[inLeftResource];
        }
    }
}

void TTradeResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_leftSelection, g_rightSelection,
        &g_tradeRatio, &g_leftDenominated, &g_maxTradeUnits);
    m_resourceSlider->SetResolution(g_maxTradeUnits + 1);
    g_tradeUnits = 0;
}

void TGiveResourceWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_leftSelection, g_rightSelection,
        &g_tradeRatio, &g_leftDenominated, &g_maxTradeUnits);
    m_resourceSlider->SetResolution(g_maxTradeUnits + 1);
    g_tradeUnits = 0;
}

void TBuyArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_leftSelection, g_rightSelection,
        &g_tradeRatio, &g_leftDenominated, &g_maxTradeUnits);
    g_tradeUnits = gpCurPlayer->resources[g_leftSelection]
        >= g_tradeRatio;
}

void TSellArtifactWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_leftSelection, g_rightSelection,
        &g_tradeRatio, &g_leftDenominated, &g_maxTradeUnits);
    g_tradeUnits = 1;
}

void TSellCreatureWindow::SetupNewTrade()
{
    ComputeTradeRatios(g_leftSelection, g_rightSelection,
        &g_tradeRatio, &g_leftDenominated, &g_maxTradeUnits);
    m_creatureSlider->SetResolution(g_maxTradeUnits + 1);
    g_tradeUnits = 0;
}

// The shared message constructor owns the zero fields.
void TSellArtifactWindow::UpdateMarketBackpack()
{
    int k = 0;
    long numInBackpack = g_marketHero->get_number_in_backpack(true);
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    while (k < 5 && k < numInBackpack) {
        msg.codeY = k + 0x66;
        msg.extra = g_marketHero->get_backpack(
            ((g_backpackStart & 0xff) + k) % numInBackpack).type;
        BroadcastMessage(msg);
        k++;
    }
}

void TSellArtifactWindow::increment_backpack_start()
{
    long numInBackpack = g_marketHero->get_number_in_backpack(true);
    if (numInBackpack > 5) {
        g_backpackStart = static_cast<unsigned char>(
            ((g_backpackStart & 0xff) + 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

void TSellArtifactWindow::decrement_backpack_start()
{
    long numInBackpack = g_marketHero->get_number_in_backpack(true);
    if (numInBackpack > 5) {
        g_backpackStart = static_cast<unsigned char>(
            ((g_backpackStart & 0xff) + numInBackpack - 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

// The resource-trade dialog handler. Widget subtype 0xd carries the two trade
// panels (execute the pending trade, jump the slider to max) and the tab
// buttons that hand the next pane back to DoMarket. Hover events copy the
// rollover string.
int TTradeResourceWindow::WindowHandler(message& msg)
{
    int r = CAdvPopup::WindowHandler(msg);
    if (r != 0)
        return r;

    int exit = 0;

    if (msg.id != MESSAGE_MOUSE_MOVE) {
        if (msg.id != MESSAGE_WIDGET)
            return 1;

    switch (msg.codeX) {
    case widget::WIDGET_DESELECT:
        switch (msg.codeY) {
        case MARKET_DEAL_ID:
            if (g_tradeUnits == 0)
                return 1;
            if (g_leftDenominated) {
                gpCurPlayer->resources[g_rightSelection] +=
                    g_tradeRatio * g_tradeUnits;
                gpCurPlayer->resources[g_leftSelection] -= g_tradeUnits;
            } else {
                gpCurPlayer->resources[g_leftSelection] -=
                    g_tradeRatio * g_tradeUnits;
                gpCurPlayer->resources[g_rightSelection] += g_tradeUnits;
            }
            g_tradeAccepted = 1;
            g_rightSelection = -1;
            g_leftSelection = -1;
            break;
        case MARKET_MAX_ID:
            g_tradeUnits = g_maxTradeUnits;
            m_resourceSlider->SetState(g_maxTradeUnits);
            break;
        case MARKET_TAB_GIVE_ID:
        case MARKET_TAB_BUY_ARTIFACT_ID:
        case MARKET_TAB_SELL_CREATURE_ID:
            gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
            exit = 1;
            g_rightSelection = -1;
            g_leftSelection = -1;
            g_tradeAccepted = 0;
            break;
        default:
            return 1;
        }
        break;
    case widget::WIDGET_SELECT:
        switch (msg.codeY) {
        case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
        case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
        case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
        case MARKET_SELL_GOLD_ID: {
            int sellRes = msg.codeY - MARKET_SELL_WOOD_ID;
            if (sellRes == g_leftSelection)
                return 1;
            int buyRes = g_rightSelection;
            g_leftSelection = sellRes;
            if (buyRes != -1) {
                SetupNewTrade();
            }
            break;
        }
        case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
        case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
        case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
        case MARKET_BUY_GOLD_ID: {
            int buyRes = msg.codeY - MARKET_BUY_WOOD_ID;
            if (buyRes == g_rightSelection)
                return 1;
            int sellRes = g_leftSelection;
            g_rightSelection = buyRes;
            if (sellRes != -1) {
                SetupNewTrade();
            }
            break;
        }
        default:
            return 1;
        }
        break;
    default:
        return 1;
    }

    Update(true);
    if (exit) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 1;
    }

    gpWindowManager->ConvertToHover(msg);
    if (msg.codeY != m_lastHoverId) {
        m_lastHoverId = msg.codeY;
        SetRolloverText(msg.codeY);
    }
    return 1;
}

void TTradeResourceWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(gText, gResourceWindowHelp[0].Rollover); break;
    case MARKET_MAX_ID: strcpy(gText, gResourceWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gResourceWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gResourceWindowHelp[3].Rollover); break;
    case MARKET_TAB_SELL_CREATURE_ID: strcpy(gText, gResourceWindowHelp[4].Rollover); break;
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
    case MARKET_COMMAND_ID: strcpy(gText, gResourceWindowHelp[5].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    message update;
    update.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.extra);
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The give-resource dialog handler. Subtype 0xc selects the resource to give
// (0x1c..0x22) or the recipient player slot (0x46..0x4c), arming a 1:1 transfer;
// subtype 0xd runs the give/max panels and the tab-command buttons. Executing
// the gift moves the resource into the recipient's row and, when the recipient
// is a networked human, transmits the gift message. Hover copies the rollover.
// The exit/update flags are initialized first, and update is set only in
// the five successful arms before the common phase.
int TGiveResourceWindow::WindowHandler(message& msg)
{
    int r = CAdvPopup::WindowHandler(msg);
    if (r != 0)
        return r;

    int exitFlag = 0;
    int updateFlag = 0;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID: {
                int res = msg.codeY - MARKET_SELL_WOOD_ID;
                if (res == g_leftSelection)
                    break;
                updateFlag = 1;
                g_leftSelection = res;
                if (g_rightSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }
            case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
            case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
            case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
            case GIVE_RECIPIENT_SLOT_6_ID: {
                int recip = msg.codeY - GIVE_RECIPIENT_SLOT_0_ID;
                if (recip == g_rightSelection)
                    break;
                updateFlag = 1;
                g_rightSelection = recip;
                if (g_leftSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }
            default:
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID: {
                if (g_tradeUnits == 0)
                    break;
                gpCurPlayer->resources[g_leftSelection] -= g_tradeUnits;
                int color = m_slotPlayerColor[g_rightSelection];
                gpGame->player[color].resources[g_leftSelection] += g_tradeUnits;
                if (gbRemoteOn && gpGame->player[color].IsHuman()) {
                    CGiftMsg msg(gpGame->GetLocalPlayerGamePos(),
                               g_leftSelection, g_tradeUnits);
                    TransmitRemoteData(&msg, color, false, true);
                }
                updateFlag = 1;
                g_tradeAccepted = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                break;
            }
            case MARKET_MAX_ID:
                updateFlag = 1;
                g_tradeUnits = g_maxTradeUnits;
                m_resourceSlider->SetState(g_maxTradeUnits);
                break;
            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                updateFlag = 1;
                exitFlag = 1;
                gpWindowManager->dialogReturn = msg.codeY - MARKET_TAB_TRADE_ID;
                g_rightSelection = -1;
                g_leftSelection = -1;
                g_tradeAccepted = 0;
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

void TGiveResourceWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(gText, gGiveResourceWindowHelp[0].Rollover); break;
    case MARKET_MAX_ID: strcpy(gText, gGiveResourceWindowHelp[1].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gGiveResourceWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gGiveResourceWindowHelp[3].Rollover); break;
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
    case MARKET_COMMAND_ID: strcpy(gText, gGiveResourceWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    message update;
    update.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.extra);
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The buy-artifact dialog handler. Subtype 0xc picks the paying resource or an
// artifact-for-sale slot; subtype 0xd commits the purchase (spend resources,
// give the artifact, empty the slot) or the two tab-command panels; subtype 0xe
// right-clicks an artifact slot into its info popup. Hover copies the rollover.
int TBuyArtifactWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_tradeUnits == 0)
                    return MESSAGE_DISPATCH_CONSUME;
                if (g_leftDenominated) {
                    gpCurPlayer->resources[g_rightSelection] +=
                        g_tradeRatio * g_tradeUnits;
                } else {
                    gpCurPlayer->resources[g_leftSelection] -=
                        g_tradeRatio * g_tradeUnits;
                    type_artifact artifact(
                        g_marketArtifacts[g_rightSelection]);
                    g_marketHero->GiveArtifact(artifact, 1, true);
                    g_marketArtifacts[g_rightSelection] =
                        eArtifactNone;
                }
                g_tradeAccepted = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_SELL_ARTIFACT_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                exitFlag = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                g_tradeAccepted = 0;
                break;

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID: {
                int source = msg.codeY - MARKET_SELL_WOOD_ID;
                if (source == g_leftSelection)
                    return MESSAGE_DISPATCH_CONSUME;
                g_leftSelection = source;
                if (g_rightSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }

            case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
            case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
            case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
            case BUY_ARTIFACT_SLOT_6_ID: {
                int destination = msg.codeY - BUY_ARTIFACT_SLOT_0_ID;
                if (destination == g_rightSelection)
                    return MESSAGE_DISPATCH_CONSUME;
                g_rightSelection = destination;
                if (g_leftSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT: {
            if (msg.codeY < BUY_ARTIFACT_SLOT_0_ID
                || msg.codeY > BUY_ARTIFACT_SLOT_6_ID)
                return MESSAGE_DISPATCH_CONSUME;
            type_artifact artifact(
                g_marketArtifacts[
                    msg.codeY - BUY_ARTIFACT_SLOT_0_ID]);
            g_marketHero->ViewArtifact(artifact, 1);
            return MESSAGE_DISPATCH_CONSUME;
        }

        default:
            return MESSAGE_DISPATCH_CONSUME;
        }

        Update(true);
        if (exitFlag) {
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TBuyArtifactWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(gText, gBuyArtifactWindowHelp[0].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gBuyArtifactWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gBuyArtifactWindowHelp[2].Rollover); break;
    case MARKET_TAB_SELL_ARTIFACT_ID: strcpy(gText, gBuyArtifactWindowHelp[3].Rollover); break;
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
            g_marketArtifacts[codeY - BUY_ARTIFACT_SLOT_0_ID];
        if (art == eArtifactNone)
            strcpy(gText, "");
        else
            strcpy(gText, akArtifactTraits[art].m_name);
        break;
    }
    case MARKET_COMMAND_ID: strcpy(gText, gBuyArtifactWindowHelp[4].Rollover); break;
    default: strcpy(gText, ""); break;
    }
    message update;
    update.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.extra);
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The sell-artifact dialog handler. Subtype 0xc selects the paid-in resource
// (0x1c..0x22), a sellable artifact slot, or refuses the war-machine/spellbook
// slots; subtype 0xd executes the sale (credit resources, strip the artifact),
// pages the backpack scroll arrows (re-blitting the visible icons), or posts a
// tab command; subtype 0xe right-clicks a slot into its info popup. Hover
// copies the rollover string.

int TSellArtifactWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID: {
                int destination = msg.codeY - MARKET_BUY_WOOD_ID;
                if (destination != g_rightSelection) {
                    g_rightSelection = destination;
                    updateFlag = 1;
                    if (g_leftSelection != -1)
                        SetupNewTrade();
                }
                break;
            }

            case MARKET_ARTIFACT_SLOT_00_ID: case MARKET_ARTIFACT_SLOT_01_ID:
            case MARKET_ARTIFACT_SLOT_02_ID: case MARKET_ARTIFACT_SLOT_03_ID:
            case MARKET_ARTIFACT_SLOT_04_ID: case MARKET_ARTIFACT_SLOT_05_ID:
            case MARKET_ARTIFACT_SLOT_06_ID: case MARKET_ARTIFACT_SLOT_07_ID:
            case MARKET_ARTIFACT_SLOT_08_ID: case MARKET_ARTIFACT_SLOT_09_ID:
            case MARKET_ARTIFACT_SLOT_10_ID: case MARKET_ARTIFACT_SLOT_11_ID:
            case MARKET_ARTIFACT_SLOT_12_ID: case MARKET_ARTIFACT_SLOT_18_ID:
            case MARKET_ARTIFACT_SLOT_19_ID: case MARKET_ARTIFACT_SLOT_20_ID:
            case MARKET_ARTIFACT_SLOT_21_ID: case MARKET_ARTIFACT_SLOT_22_ID: {
                int artifactSlot = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                if (artifactSlot != g_leftSelection) {
                    g_leftSelection = artifactSlot;
                    updateFlag = 1;
                    if (g_rightSelection != -1)
                        SetupNewTrade();
                }
                break;
            }

            case MARKET_ARTIFACT_SLOT_13_ID: case MARKET_ARTIFACT_SLOT_14_ID:
            case MARKET_ARTIFACT_SLOT_15_ID: case MARKET_ARTIFACT_SLOT_16_ID:
            case MARKET_ARTIFACT_SLOT_17_ID:
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                int artifactSlot = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                type_artifact artifact;
                if (artifactSlot < kNumArtifactSlots)
                    artifact = g_marketHero->get_artifact(TArtifactSlot(artifactSlot));
                else
                    artifact = g_marketHero->get_backpack(
                        ((g_backpackStart & 0xff) + artifactSlot - kNumArtifactSlots)
                        % g_marketHero->get_number_in_backpack(true));
                g_marketHero->ViewArtifact(artifact, 1);
                break;
            }
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_tradeUnits == 0)
                    break;
                if (g_leftDenominated) {
                    gpCurPlayer->resources[g_rightSelection] +=
                        g_tradeRatio * g_tradeUnits;
                    if (g_leftSelection < kNumArtifactSlots)
                        g_marketHero->remove_artifact(g_leftSelection);
                    else
                        g_marketHero->remove_backpack_artifact(
                            ((g_backpackStart & 0xff) + g_leftSelection - kNumArtifactSlots)
                            % g_marketHero->get_number_in_backpack(true));
                }
                g_tradeAccepted = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                updateFlag = 1;
                break;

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
                exitFlag = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                g_tradeAccepted = 0;
                updateFlag = 1;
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

void TSellArtifactWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(gText, gSellArtifactWindowHelp[0].Rollover); break;
    case MARKET_TAB_TRADE_ID: strcpy(gText, gSellArtifactWindowHelp[1].Rollover); break;
    case MARKET_TAB_GIVE_ID: strcpy(gText, gSellArtifactWindowHelp[2].Rollover); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(gText, gSellArtifactWindowHelp[3].Rollover); break;
    case MARKET_COMMAND_ID: strcpy(gText, gSellArtifactWindowHelp[4].Rollover); break;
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
    case MARKET_ARTIFACT_SLOT_22_ID: {
        long slot = codeY - MARKET_ARTIFACT_SLOT_00_ID;
        type_artifact artifact;
        if (slot < kNumArtifactSlots) {
            artifact = g_marketHero->get_artifact(TArtifactSlot(slot));
        } else {
            long backpackIndex = ((g_backpackStart & 0xff) + slot - kNumArtifactSlots)
                                 % g_marketHero->get_number_in_backpack(true);
            artifact = g_marketHero->get_backpack(backpackIndex);
        }
        strcpy(gText, akArtifactTraits[artifact.type].m_name);
        break;
    }
    default: strcpy(gText, ""); break;
    }
    message update;
    update.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.extra);
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The sell-creature dialog handler. Subtype 0xc picks the buy-side resource or
// an army slot (each re-selection re-runs ComputeTradeRatios); subtype 0xd runs
// the sell/max panels and the two tab-command buttons; subtype 0xe right-clicks
// an army slot into ViewArmy. Hover copies the rollover string.
int TSellCreatureWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int switchWindow = 0;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY >= MARKET_CREATURE_SLOT_0_ID
                && msg.codeY <= MARKET_CREATURE_SLOT_6_ID) {
                gpGame->ViewArmy(
                    g_marketHero->heroArmy,
                    msg.codeY - MARKET_CREATURE_SLOT_0_ID,
                    g_marketHero, NULL, 0x77, 0x14, false, true);
                return MESSAGE_DISPATCH_CONSUME;
            }
            return MESSAGE_DISPATCH_CONSUME;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case MARKET_DEAL_ID:
                if (g_tradeUnits == 0)
                    return MESSAGE_DISPATCH_CONSUME;
                if (g_leftDenominated) {
                    gpCurPlayer->resources[g_rightSelection] +=
                        g_tradeRatio * g_tradeUnits;
                    g_marketHero->heroArmy.numTroops[g_leftSelection] -=
                        g_tradeUnits;
                } else {
                    g_marketHero->heroArmy.numTroops[g_leftSelection] -=
                        g_tradeRatio * g_tradeUnits;
                    gpCurPlayer->resources[g_rightSelection] +=
                        g_tradeUnits;
                }
                if (g_marketHero->heroArmy.numTroops[g_leftSelection] == 0)
                    g_marketHero->heroArmy.armies[g_leftSelection] =
                        eCreatureNone;
                g_tradeAccepted = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                break;

            case MARKET_MAX_ID:
                g_tradeUnits = g_maxTradeUnits;
                m_creatureSlider->SetState(g_tradeUnits);
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
                gpWindowManager->dialogReturn =
                    msg.codeY - MARKET_TAB_TRADE_ID;
                switchWindow = 1;
                g_rightSelection = -1;
                g_leftSelection = -1;
                g_tradeAccepted = 0;
                break;

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID: {
                int destination = msg.codeY - MARKET_BUY_WOOD_ID;
                if (destination == g_rightSelection)
                    return MESSAGE_DISPATCH_CONSUME;
                g_rightSelection = destination;
                if (g_leftSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }

            case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
            case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
            case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
            case MARKET_CREATURE_SLOT_6_ID: {
                int creatureSlot =
                    msg.codeY - MARKET_CREATURE_SLOT_0_ID;
                if (creatureSlot == g_leftSelection)
                    return MESSAGE_DISPATCH_CONSUME;
                g_leftSelection = creatureSlot;
                if (g_rightSelection != -1) {
                    SetupNewTrade();
                }
                break;
            }

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        default:
            return MESSAGE_DISPATCH_CONSUME;
        }

        Update(true);
        if (switchWindow) {
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != m_lastHoverId) {
            m_lastHoverId = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TSellCreatureWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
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
        int creatureType =
            g_marketHero->heroArmy.armies[codeY - MARKET_CREATURE_SLOT_0_ID];
        sprintf(gText, GetArmyName(creatureType, 2));
        break;
    }
    default:
        strcpy(gText, "");
        break;
    }
    message update;
    update.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.extra);
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}
