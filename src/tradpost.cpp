#include "va.h"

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

static void tradeResourceSlider(int state, heroWindow* parentWindow);
static void giveResourceSlider(int state, heroWindow* parentWindow);
static void sellCreatureSlider(int state, heroWindow* parentWindow);

// The shared body all six market entry points tail into once they have
// seeded the static market state. The Dreamcast roster has it `static`;
// retail keeps it out of line because six call sites reach it.
static void doMarket();

// Market state the slider callbacks reach (declared ahead of their
// definitions inside the dialog band below; the rest of the file-static
// market state block follows the dialogs, where its consumers start).
// gRightAmount is the pending right-side quantity the resource-trade
// handlers drive. The window pointers are the constructed dialog objects;
// DoMarket news one per gMarketWindow value, keeps its pointer here for
// the modal loop, and deletes it on close.
DATA(0x006aaab0) static int g_rightAmount;
DATA(0x006aaab4) static TTradeResourceWindow* g_tradeWindow;
DATA(0x006aaa8c) static TGiveResourceWindow* g_giveWindow;
DATA(0x006aaabc) static TSellCreatureWindow* g_sellCreatureWindow;

// --- the five marketplace dialog (constructor, ??_G, destructor) triples ---
// Each dialog is emitted as (constructor, ??_G, destructor) in image order;
// each constructor is identified by the derived vtable it stores, the same
// one-to-one map tradpost.h derives from the PCX each ctor names.

// Every one of the five destructors is the same body: store the derived
// vptr, delete each non-null entry of heroWindow::Widgets, then run the
// CAdvPopup base; they differ only in the vtable and their EH state table.
VA(0x005df5f0, 0x200c)
DC_ADDRESS(0x181a88, 0x1338)
MAC_ADDRESS(0x1e35f0, 0x3378)
TTradeResourceWindow::TTradeResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(144);

    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, 0,
        DATA_COMPGEN(0x0068c53c, tradeResourcesBackground, "TPMrkReS.pcx"),
        0x800));
    m_widgets.push_back(new textWidget(0, 15, m_width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 451, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(515, 451, 64, 32, 20,
        DATA_COMPGEN(0x0068c500, marketButton4Sprite, "TPMrkBu4.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    m_widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        tradeResourceSlider, slider::BROWN, 0, false);
    m_widgets.push_back(m_resourceSlider);

    m_widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    m_widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, 28, 2);
    okButton->setHotkey(1);
    m_widgets.push_back(okButton);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA(0x005e1600, 0x14)
DC_ADDRESS(0x181a34, 0x1a)
MAC_ADDRESS(0x1e3560, 0x30)
static void tradeResourceSlider(int state, heroWindow* parentWindow)
{
    g_rightAmount = state;
    g_tradeWindow->update(true);
}

VA_COMPGEN(0x005e1620, 0x21, SCALAR_DELETING_DTOR, TTradeResourceWindow)

VA(0x005e1650, 0x6B)
DC_ADDRESS(0x182dc0, 0x62)
MAC_ADDRESS(0x1e6968, 0xb0)
TTradeResourceWindow::~TTradeResourceWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005e16c0, 0x1fab)
DC_ADDRESS(0x182e24, 0x10a8)
MAC_ADDRESS(0x1e6a18, 0x3288)
TGiveResourceWindow::TGiveResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(151);

    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, 0,
        DATA_COMPGEN(0x0068c56c, giveResourcesBackground, "TPMrkPtS.pcx"),
        0x800));
    m_widgets.push_back(new textWidget(0, 15, m_width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(33, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(416, 451, 58, 64, 13,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 517, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(317, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 451, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    m_widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new iconWidget(333, 84, 58, 64, 49,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(416, 84, 58, 64, 50,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(499, 84, 58, 64, 51,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(333, 202, 58, 64, 52,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(416, 202, 58, 64, 53,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(499, 202, 58, 64, 54,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(416, 320, 58, 64, 55,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(328, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(328, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 387, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(326, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(409, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(492, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(326, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(409, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(492, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(409, 317, 72, 91,
        GIVE_RECIPIENT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        giveResourceSlider, slider::BROWN, 0, false);
    m_widgets.push_back(m_resourceSlider);

    m_widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    m_widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, 28, 2);
    okButton->setHotkey(1);
    m_widgets.push_back(okButton);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA(0x005e3670, 0x14)
DC_ADDRESS(0x181a50, 0x1a)
MAC_ADDRESS(0x1e3590, 0x30)
static void giveResourceSlider(int state, heroWindow* parentWindow)
{
    g_rightAmount = state;
    g_giveWindow->update(true);
}

VA_COMPGEN(0x005e3690, 0x21, SCALAR_DELETING_DTOR, TGiveResourceWindow)

VA(0x005e36c0, 0x6B)
DC_ADDRESS(0x183ecc, 0x62)
MAC_ADDRESS(0x1e9ca0, 0xb0)
TGiveResourceWindow::~TGiveResourceWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005e3730, 0x1f56)
DC_ADDRESS(0x183f30, 0x1274)
MAC_ADDRESS(0x1e9d50, 0x31a4)
TBuyArtifactWindow::TBuyArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(144);

    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, 0,
        DATA_COMPGEN(0x0068c58c, buyArtifactBackground, "TPMrkAbS.pcx"),
        0x800));
    m_widgets.push_back(new textWidget(0, 15, m_width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(424, 448, 44, 44, 8,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(268, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 451, 64, 32, 19,
        DATA_COMPGEN(0x0068c57c, marketButton3Sprite, "TPMrkBu3.def"),
        0, 1, false, 0, 2));

    m_widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new iconWidget(341, 182, 44, 44, 56,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(424, 182, 44, 44, 57,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(506, 182, 44, 44, 58,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(341, 261, 44, 44, 59,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(424, 261, 44, 44, 60,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(506, 261, 44, 44, 61,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(424, 340, 44, 44, 62,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(325, 180, 74, 70,
        BUY_ARTIFACT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        BUY_ARTIFACT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 180, 74, 70,
        BUY_ARTIFACT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(325, 259, 74, 70,
        BUY_ARTIFACT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        BUY_ARTIFACT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 259, 74, 70,
        BUY_ARTIFACT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 338, 74, 70,
        BUY_ARTIFACT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    m_widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, 28, 2);
    okButton->setHotkey(1);
    m_widgets.push_back(okButton);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA_COMPGEN(0x005e5690, 0x21, SCALAR_DELETING_DTOR, TBuyArtifactWindow)

VA(0x005e56c0, 0x6B)
DC_ADDRESS(0x1851a4, 0x62)
MAC_ADDRESS(0x1ecef4, 0xb0)
TBuyArtifactWindow::~TBuyArtifactWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005e5730, 0x24a7)
DC_ADDRESS(0x185208, 0x1a2c)
MAC_ADDRESS(0x1ecfa4, 0x4748)
TSellArtifactWindow::TSellArtifactWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(144);

    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, 0,
        DATA_COMPGEN(0x0068c5ac, sellArtifactBackground, "TPMrkAsS.pcx"),
        0x800));
    m_widgets.push_back(new textWidget(0, 15, m_width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new iconWidget(429, 480, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(135, 469, 44, 44, 9,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new textWidget(124, 519, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 520, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(28, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(268, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(515, 471, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 471, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));

    m_widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new iconWidget(148, 76, 44, 44, 84,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(207, 288, 44, 44, 85,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(148, 126, 44, 44, 86,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(22, 115, 44, 44, 87,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(201, 230, 44, 44, 88,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(148, 177, 44, 44, 89,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(70, 115, 44, 44, 90,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(249, 230, 44, 44, 91,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(154, 341, 44, 44, 92,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(22, 189, 44, 44, 93,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(38, 239, 44, 44, 94,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(54, 290, 44, 44, 95,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(70, 341, 44, 44, 96,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(203, 76, 44, 44, 97,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(249, 76, 44, 44, 98,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(249, 122, 44, 44, 99,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(249, 168, 44, 44, 100,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(249, 357, 44, 44, 101,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(42, 411, 44, 44, 102,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(88, 411, 44, 44, 103,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(134, 411, 44, 44, 104,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(180, 411, 44, 44, 105,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(226, 411, 44, 44, 106,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new button(18, 410, 22, 46,
        MARKET_ARTIFACT_LEFT_ARROW_ID,
        DATA_COMPGEN(0x00679d48, heroScreenLeftArrowSprite, "hsbtns3.def"),
        0, 1, false, 75, 2));
    m_widgets.push_back(new button(271, 410, 22, 46,
        MARKET_ARTIFACT_RIGHT_ARROW_ID,
        DATA_COMPGEN(0x00679d3c, heroScreenRightArrowSprite, "hsbtns5.def"),
        0, 1, false, 77, 2));

    m_widgets.push_back(new bitmapBorder(146, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_00_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(205, 286, 48, 48,
        MARKET_ARTIFACT_SLOT_01_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(146, 124, 48, 48,
        MARKET_ARTIFACT_SLOT_02_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(20, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_03_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(199, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_04_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(146, 175, 48, 48,
        MARKET_ARTIFACT_SLOT_05_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(68, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_06_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(247, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_07_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(152, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_08_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(20, 187, 48, 48,
        MARKET_ARTIFACT_SLOT_09_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(36, 237, 48, 48,
        MARKET_ARTIFACT_SLOT_10_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(52, 288, 48, 48,
        MARKET_ARTIFACT_SLOT_11_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(68, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_12_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(201, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_13_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(247, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_14_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(247, 120, 48, 48,
        MARKET_ARTIFACT_SLOT_15_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(247, 166, 48, 48,
        MARKET_ARTIFACT_SLOT_16_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(247, 355, 48, 48,
        MARKET_ARTIFACT_SLOT_17_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(40, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_18_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(86, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_19_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(132, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_20_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(178, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_21_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(224, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_22_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));

    m_widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    m_widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, 28, 2);
    okButton->setHotkey(1);
    m_widgets.push_back(okButton);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA_COMPGEN(0x005e7be0, 0x21, SCALAR_DELETING_DTOR, TSellArtifactWindow)

VA(0x005e7c10, 0x6B)
DC_ADDRESS(0x186c34, 0x62)
MAC_ADDRESS(0x1f16ec, 0xb0)
TSellArtifactWindow::~TSellArtifactWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005e7c80, 0x1fd5)
DC_ADDRESS(0x186c98, 0x16f4)
MAC_ADDRESS(0x1f179c, 0x3288)
TSellCreatureWindow::TSellCreatureWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(144);

    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, 0,
        DATA_COMPGEN(0x0068c5cc, sellCreatureBackground, "TPMrkCrS.pcx"),
        0x800));
    m_widgets.push_back(new textWidget(0, 15, m_width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(128, 450, 58, 64, 10,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new textWidget(124, 518, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(28, 93, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    m_widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    m_widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    m_widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    m_widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_widgets.push_back(new iconWidget(45, 123, 58, 64, 132,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(128, 123, 58, 64, 133,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(211, 123, 58, 64, 134,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(45, 221, 58, 64, 135,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(128, 221, 58, 64, 136,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(211, 221, 58, 64, 137,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(128, 319, 58, 64, 138,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new bitmapBorder(38, 120, 72, 90, MARKET_CREATURE_SLOT_0_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(121, 120, 72, 90,
        MARKET_CREATURE_SLOT_1_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(204, 120, 72, 90,
        MARKET_CREATURE_SLOT_2_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(38, 218, 72, 90,
        MARKET_CREATURE_SLOT_3_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(121, 218, 72, 90,
        MARKET_CREATURE_SLOT_4_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(204, 218, 72, 90,
        MARKET_CREATURE_SLOT_5_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    m_widgets.push_back(new bitmapBorder(121, 316, 72, 90,
        MARKET_CREATURE_SLOT_6_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));

    m_creatureSlider = new slider(231, 490, 137, 16, 6, 11,
        sellCreatureSlider, slider::BROWN, 0, false);
    m_widgets.push_back(m_creatureSlider);

    m_widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    m_widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
        0, 1, true, 28, 2);
    okButton->setHotkey(1);
    m_widgets.push_back(okButton);

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

VA(0x005e9c60, 0x14)
DC_ADDRESS(0x181a6c, 0x1a)
MAC_ADDRESS(0x1e35c0, 0x30)
static void sellCreatureSlider(int state, heroWindow* parentWindow)
{
    g_rightAmount = state;
    g_sellCreatureWindow->update(true);
}

VA_COMPGEN(0x005e9c80, 0x21, SCALAR_DELETING_DTOR, TSellCreatureWindow)

VA(0x005e9cb0, 0x6B)
DC_ADDRESS(0x18838c, 0x64)
MAC_ADDRESS(0x1f4a24, 0xb0)
TSellCreatureWindow::~TSellCreatureWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// --- the market entry points ------------------------------------------
// Six thin setters seed one block of file-static market state and tail into
// DoMarket 0x5ea130. Reading them side by side is what identifies them:
//   0x5e9d20  gMarketWindow 2, gMarketSource 0, counts the player's markets
//   0x5e9e60  gMarketWindow 4, gMarketSource 3, one pointer argument
//   0x5e9ea0  gMarketWindow 4, gMarketSource 0, counts the player's markets
//   0x5e9fe0  gMarketWindow 0, gMarketSource 0, counts the player's markets
//   0x5ea0c0  gMarketWindow 0, gMarketSource 1, market count forced to 5
//   0x5ea100  gMarketWindow 2, gMarketSource 2, market count forced to 5
// The window index runs in the order the five dialog classes are declared -
// 0 trade resources, 1 give resources, 2 buy artifacts, 3 sell artifacts,
// 4 sell creatures - so 0x5ea0c0 is DoTradingPost (resource trade with the
// gift pane, fixed efficiency) and 0x5ea100 is DoBlackMarket (buy
// artifacts, fixed efficiency, and the only entry taking a hero AND an
// artifact list, which is exactly DoBlackMarket's Dreamcast signature).
// Both are also the two rows the Dreamcast source order puts immediately
// before DoMarket.

DATA(0x006aaa70) static unsigned char g_backpackStart;

// The marketplace artifact list borrows either game::m_marketArtifacts or a
// TBlackMarket::m_artifacts array. DC DoBlackMarket's TArtifact* parameter and
// Complete's seven dword slots agree with those recovered producer types.
DATA(0x006aaa74) static TArtifact* g_marketArtifacts;
DATA(0x006aaa78) static hero* g_marketHero;
DATA(0x006aaa90) static int g_selectedArtifact;
DATA(0x006aaa98) static int g_marketCount;
DATA(0x006aaaa4) static int g_marketWindow;
DATA(0x006aaac4) static int g_marketSource;

// The remaining two constructed dialog objects (their trade/give/creature
// siblings and gRightAmount are declared ahead of the dialog band above,
// where the slider callbacks reach them).
DATA(0x006aaae4) static TBuyArtifactWindow* g_buyWindow;
DATA(0x006aaac8) static TSellArtifactWindow* g_sellArtWindow;

// The shared trade selection reset before every window opens (DoMarket) and
// driven by the resource-trade handlers. gLeftResource/gRightResource(=
// gSelectedArtifact) index gpCurrentPlayer's resource row; gLeftDenominated is
// the ratio orientation flag. Names provisional (no producer attests the
// spellings yet).
DATA(0x006aaaac) static int g_leftDenominated;
DATA(0x006aaacc) static int g_leftResource;

// Resource-trade computation state the resource handler seeds and the execute
// arm consumes. gRatioInverted picks which side denominates the exchange rate;
// gGiveQuantity is the units-per-trade ratio; gMaxTradeUnits caps the slider.
DATA(0x006aaa80) static int g_ratioInverted;
DATA(0x006aaa94) static int g_maxTradeUnits;
DATA(0x006aaac0) static int g_giveQuantity;

// The window origin DoMarket stamps (0x64, 3) before constructing each dialog
// and passes as the (x2, y2) constructor arguments.
DATA(0x006aaa9c) static int g_marketWindowX;
DATA(0x006aaaa0) static int g_marketWindowY;

// Two single-use tables the sell-creature Update reads: the per-army-row Y
// coordinates it stamps on each populated creature widget (WIDGET_SET_Y) and
// the char* caption it copies into the left-column label. Referenced only by
// TSellCreatureWindow::Update; names provisional, addresses byte-proven.
// Complete's eight initialized positions agree on both architectures
// (Windows 0x68c4c0, Mac 1+0x58400): seven army rows, then 518, the Y of
// this window's bottom text widget (textWidget at y 518 in its constructor).
DATA(0x0068c4c0) static int g_creatureRowY[8] = {
    191, 191, 191, 289, 289, 289, 387, 518
};
// 0x6a54ec aliases g_specialBuildingNames[6][4], not independent storage.

// The resource-column row Y coordinates the Trade/Give/Buy Updates stamp on
// each value widget (WIDGET_SET_Y). Provisional name.
// Both retail tables contain 230,230,230,309,309,309,388,497; the Mac
// resource-column loop loads them from section 1+0x583e0. Both images
// place g_creatureRowY exactly 32 bytes later, and the eighth word, 497, is
// the Y of the constructors' bottom text widgets (textWidget at y 497).
DATA(0x0068c4a0) static int g_resourceValueWidgetY[8] = {
    230, 230, 230, 309, 309, 309, 388, 497
};
// The former subtitle cell at 0x6a542c is g_specialBuildingNames[2][0]:
// 0x6a53d4 + 22*sizeof(char*). Both retail builds use that table entry;
// it is not separately allocated market storage.

// Both retail rows start with the zero sentinel before their seven values.
// Windows folds the +1 index into +2-byte addresses; Mac keeps the +2 load.
DATA(0x0068c480) static unsigned short g_marketValues[8] = {
    0, 250, 500, 250, 500, 500, 500, 1
};
DATA(0x0068c490) static unsigned short g_artifactMarketValues[8] = {
    0, 125, 250, 125, 250, 250, 250, 1
};

// The three consecutive eleven-float market-efficiency rows. The first name
// is retail-public; the latter two preserve the established cross-TU names
// used by philai and the reconstructed artifact/creature sale paths.
DATA(0x00678344) float g_tradingPostEfficency[11] = {
    0.0f, 0.1f, 0.15f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.5f
};
DATA(0x00678370) float g_artifactPurchaseEfficency[11] = {
    0.0f, 0.2f, 0.25f, 0.3f, 0.35f, 0.4f, 0.45f, 0.5f, 0.55f, 0.6f, 0.6f
};
DATA(0x0067839c) float g_creatureSaleEfficency[11] = {
    0.0f, 0.3f, 0.45f, 0.5f, 0.65f, 0.7f, 0.85f, 0.9f, 1.0f, 1.0f, 1.0f
};

// Freelancer-guild captions read quick-view entry 213: Windows
// 0x6a7d40 = 0x6a79ec + 213*sizeof(char*), Mac base +0x354.
// This table cell is not separately allocated market storage.

// E:\gamedcs\tradpost.cpp:618
// Inlined in the retail entry points: count every owned town whose
// Marketplace bit is active, then cap the efficiency index at ten. DC row
// 621 calls GetTown then HasBuilding(14, true).
DC_ADDRESS(0x1883f0, 0x62)
MAC_ADDRESS(0x1f4ad4, 0xcc)
static void countMarkets()
{
    g_marketCount = 0;
    for (int i = 0; i < g_currentPlayer->m_numTowns; ++i) {
        town* currentTown = g_game->getTown(g_currentPlayer->m_townIds[i]);
        if (currentTown->hasBuilding(MARKETPLACE_ID, true))
            ++g_marketCount;
    }
    if (g_marketCount > 10)
        g_marketCount = 10;
}

VA(0x005e9d20, 0x139)
DC_ADDRESS(0x188454, 0xc4)
MAC_ADDRESS(0x1f4ba0, 0x138)
void doArtifactMerchants()
{
    if (g_townManager->m_townToView->m_visitingHeroId == -1) {
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                g_specialBuildingNames[g_townManager->m_townToView->m_type][0]);
        normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    g_marketArtifacts = g_game->m_marketArtifacts;
    countMarkets();
    g_marketHero = g_game->getHero(
        g_townManager->m_townToView->m_visitingHeroId);
    g_marketWindow = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    doMarket();
}

VA(0x005e9e60, 0x38)
MAC_ADDRESS(0x1f4cd8, 0x50)
void doFreelancersGuild(hero* inHero)
{
    g_marketCount = 5;
    g_marketHero = inHero;
    g_marketArtifacts = g_game->m_marketArtifacts;
    g_marketWindow = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_FREELANCER;
    doMarket();
}

// DC DoFreelancersGuild() reads the displayed town globally. Complete
// passes that town explicitly; the hero overload above is the map-object path.
VA(0x005e9ea0, 0x13b)
DC_ADDRESS(0x188518, 0x126)
MAC_ADDRESS(0x1f4d28, 0x120)
void doFreelancersGuild(town* currentTown)
{
    if (currentTown->m_visitingHeroId == -1) {
        sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT),
                g_specialBuildingNames[currentTown->m_type][4]);
        normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    g_marketArtifacts = g_game->m_marketArtifacts;
    countMarkets();
    g_marketHero = g_game->getHero(currentTown->m_visitingHeroId);
    g_marketWindow = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    doMarket();
}

VA(0x005e9fe0, 0xdc)
DC_ADDRESS(0x188640, 0x5c)
MAC_ADDRESS(0x1f4e48, 0xb0)
void doMarketplace()
{
    g_marketArtifacts = g_game->m_marketArtifacts;
    countMarkets();
    g_marketHero = g_game->getHero(
        g_townManager->m_townToView->m_visitingHeroId);
    g_marketWindow = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_MARKETPLACE;
    doMarket();
}

VA(0x005ea0c0, 0x32)
DC_ADDRESS(0x18869c, 0x36)
MAC_ADDRESS(0x1f4ef8, 0x4c)
void doTradingPost()
{
    g_marketCount = 5;
    g_marketArtifacts = g_game->m_marketArtifacts;
    g_marketWindow = MARKET_WINDOW_TRADE;
    g_marketSource = MARKET_SOURCE_TRADING_POST;
    doMarket();
}

VA(0x005ea100, 0x2A)
DC_ADDRESS(0x1886d4, 0x32)
MAC_ADDRESS(0x1f4f44, 0x40)
void doBlackMarket(hero* inHero, TArtifact* blackArtifacts)
{
    g_marketHero = inHero;
    g_marketArtifacts = blackArtifacts;
    g_marketCount = 5;
    g_marketWindow = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_BLACK_MARKET;
    doMarket();
}

// E:\gamedcs\tradpost.cpp:704
// The shared marketplace modal loop every entry point tails into. It builds
// the dialog gMarketWindow selects, seeds the shared trade selection, runs the
// dialog modally, then follows gpWindowManager->dialogReturn from one pane to
// the next until a window requests the exit command.
// Dreamcast rows 738/768/793/818/843 prove the five modal calls and rows
// 739/769/794/819/844 their five direct deletes. Row 845 stores
// gpWindowManager->dialogReturn at case depth right after the last delete,
// and every other case's `break` row sits one line after its delete row:
// each case assigns the next pane itself and the SH compiler cross-jumped
// the copies. Retail VC6 keeps two such tails (Give/SellArt and the other
// three), which the per-case assignments reproduce exactly (94.61 -> 100%);
// a single assignment after the switch merged them into one.
VA(0x005ea130, 0x49c)
DC_ADDRESS(0x188708, 0x4cc)
MAC_ADDRESS(0x1f4f84, 0x5d8)  // anchor-callee (from 6 entry points) + linkorder
static void doMarket()
{
    message msg;

    g_marketWindowX = 0x64;
    g_marketWindowY = 3;
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    g_mouseManager->showPointer(true);

    while (g_marketWindow != MARKET_COMMAND_ID) {
        switch (g_marketWindow) {
        case MARKET_WINDOW_TRADE:
            g_tradeWindow = new TTradeResourceWindow(g_marketWindowX, g_marketWindowY);
            if (g_tradeWindow == NULL)
                memError();
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.m_codeY = 0;
            msg.m_extra = g_game->getLocalPlayerGamePos();
            g_tradeWindow->broadcastMessage(msg);
            g_leftDenominated = 0;
            g_backpackStart = 0;
            g_selectedArtifact = -1;
            g_leftResource = -1;
            g_rightAmount = 0;
            g_tradeWindow->update(false);
            g_tradeWindow->doModal(false);
            delete g_tradeWindow;
            g_marketWindow = g_windowManager->m_dialogReturn;
            break;

        case MARKET_WINDOW_GIVE: {
            g_giveWindow = new TGiveResourceWindow(g_marketWindowX, g_marketWindowY);
            if (g_giveWindow == NULL)
                memError();
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.m_codeY = 0;
            msg.m_extra = g_game->getLocalPlayerGamePos();
            g_giveWindow->broadcastMessage(msg);
            g_leftDenominated = 0;
            g_backpackStart = 0;
            g_selectedArtifact = -1;
            g_leftResource = -1;
            g_rightAmount = 0;
            g_giveWindow->m_recipientCount = 0;
            for (int i = 0; i < NUM_PLAYERS; ++i) {
                if (i != g_netLocalGamePos && g_game->m_playerDisabled[i] == 0) {
                    g_giveWindow->m_slotPlayerColor[g_giveWindow->m_recipientCount] = i;
                    ++g_giveWindow->m_recipientCount;
                }
            }
            g_giveWindow->update(false);
            g_giveWindow->doModal(false);
            delete g_giveWindow;
            g_marketWindow = g_windowManager->m_dialogReturn;
            break;
        }

        case MARKET_WINDOW_BUY:
            g_buyWindow = new TBuyArtifactWindow(g_marketWindowX, g_marketWindowY);
            if (g_buyWindow == NULL)
                memError();
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.m_codeY = 0;
            msg.m_extra = g_game->getLocalPlayerGamePos();
            g_buyWindow->broadcastMessage(msg);
            g_leftDenominated = 0;
            g_backpackStart = 0;
            g_selectedArtifact = -1;
            g_leftResource = -1;
            g_rightAmount = 0;
            g_buyWindow->update(false);
            g_buyWindow->doModal(false);
            delete g_buyWindow;
            g_marketWindow = g_windowManager->m_dialogReturn;
            break;

        case MARKET_WINDOW_SELL_ARTIFACT:
            g_sellArtWindow = new TSellArtifactWindow(g_marketWindowX, g_marketWindowY);
            if (g_sellArtWindow == NULL)
                memError();
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.m_codeY = 0;
            msg.m_extra = g_game->getLocalPlayerGamePos();
            g_sellArtWindow->broadcastMessage(msg);
            g_leftDenominated = 0;
            g_backpackStart = 0;
            g_selectedArtifact = -1;
            g_leftResource = -1;
            g_rightAmount = 0;
            g_sellArtWindow->update(false);
            g_sellArtWindow->doModal(false);
            delete g_sellArtWindow;
            g_marketWindow = g_windowManager->m_dialogReturn;
            break;

        case MARKET_WINDOW_SELL_CREATURE:
            g_sellCreatureWindow = new TSellCreatureWindow(g_marketWindowX, g_marketWindowY);
            if (g_sellCreatureWindow == NULL)
                memError();
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
            msg.m_codeY = 0;
            msg.m_extra = g_game->getLocalPlayerGamePos();
            g_sellCreatureWindow->broadcastMessage(msg);
            g_leftDenominated = 0;
            g_backpackStart = 0;
            g_selectedArtifact = -1;
            g_leftResource = -1;
            g_rightAmount = 0;
            g_sellCreatureWindow->update(false);
            g_sellCreatureWindow->doModal(false);
            delete g_sellCreatureWindow;
            g_marketWindow = g_windowManager->m_dialogReturn;
            break;

        default:
            g_marketWindow = MARKET_COMMAND_ID;
            break;
        }
    }
}

VA(0x005ea5d0, 0x103)
DC_ADDRESS(0x188bd4, 0xf4)
MAC_ADDRESS(0x1f555c, 0x194)
void TSellArtifactWindow::updateSellArtifactWidget(message& msg, long i)
{
    type_artifact art;
    if (i < kNumArtifactSlots) {
        art = g_marketHero->getArtifact(TArtifactSlot(i));
    } else {
        long numInBackpack = g_marketHero->getNumberInBackpack(true);
        if (numInBackpack < 6)
            art = g_marketHero->getBackpack(i - 18);
        else
            art = g_marketHero->getBackpack(
                ((g_backpackStart & 0xff) + i - 18) % numInBackpack);
    }

    if (art.m_artifactId == ARTIFACT_NONE) {
        msg.m_codeY = i + 0x54;
    } else {
        msg.m_codeX = widget::WIDGET_SET_STATUS;
        msg.m_extra = widget::WIDGET_ACTIVE;
        broadcastMessage(msg);
        msg.m_codeX = widget::WIDGET_SET_STATUS;
        msg.m_codeY = i + 0x54;
        msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        broadcastMessage(msg);
        msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.m_extra = art.m_artifactId;
    }
    broadcastMessage(msg);
    if (g_selectedArtifact == i)
        msg.m_codeX = widget::WIDGET_SET_STATUS;
    else
        msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
    msg.m_extra = widget::WIDGET_DRAWN;
    msg.m_codeY = MARKET_ARTIFACT_SLOT_00_ID + i;
}

// DC SetWidgetOff also clears widget::focusable after GetWidget (e.g.
// 0x188d00, lines 913-914). Complete removes that field from widget's
// proved layout; its retained Update bodies only contain the broadcasts.
// These are ordinary TU helpers even where VC6 expands their calls.
// Original: TTradeResourceWindow::SetWidgetOn; tradpost.cpp:905
DC_ADDRESS(0x188cc8, 0x38)
MAC_ADDRESS(0x1f56f0, 0x60)
void TTradeResourceWindow::setWidgetOn(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TTradeResourceWindow::SetWidgetOff; tradpost.cpp:911
DC_ADDRESS(0x188d00, 0x34)
MAC_ADDRESS(0x1f5750, 0x34)
void TTradeResourceWindow::setWidgetOff(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

// Original: TTradeResourceWindow::SetWidgetDisabled; tradpost.cpp:918
DC_ADDRESS(0x188d34, 0x1c)
MAC_ADDRESS(0x1f5784, 0x34)
void TTradeResourceWindow::setWidgetDisabled(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TGiveResourceWindow::SetWidgetOn; tradpost.cpp:923
DC_ADDRESS(0x188d50, 0x38)
MAC_ADDRESS(0x1f57b8, 0x60)
void TGiveResourceWindow::setWidgetOn(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TGiveResourceWindow::SetWidgetOff; tradpost.cpp:929
DC_ADDRESS(0x188d88, 0x34)
MAC_ADDRESS(0x1f5818, 0x34)
void TGiveResourceWindow::setWidgetOff(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

// Original: TGiveResourceWindow::SetWidgetDisabled; tradpost.cpp:936
DC_ADDRESS(0x188dbc, 0x1c)
MAC_ADDRESS(0x1f584c, 0x34)
void TGiveResourceWindow::setWidgetDisabled(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TBuyArtifactWindow::SetWidgetOn; tradpost.cpp:941
DC_ADDRESS(0x188dd8, 0x38)
MAC_ADDRESS(0x1f5880, 0x60)
void TBuyArtifactWindow::setWidgetOn(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TBuyArtifactWindow::SetWidgetOff; tradpost.cpp:947
DC_ADDRESS(0x188e10, 0x68)
MAC_ADDRESS(0x1f58e0, 0x34)
void TBuyArtifactWindow::setWidgetOff(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

// Original: TBuyArtifactWindow::SetWidgetDisabled; tradpost.cpp:954
DC_ADDRESS(0x188e78, 0x1c)
MAC_ADDRESS(0x1f5914, 0x34)
void TBuyArtifactWindow::setWidgetDisabled(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TSellArtifactWindow::SetWidgetOn; tradpost.cpp:959
DC_ADDRESS(0x188e94, 0x38)
MAC_ADDRESS(0x1f5948, 0x60)
void TSellArtifactWindow::setWidgetOn(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TSellArtifactWindow::SetWidgetOff; tradpost.cpp:965
DC_ADDRESS(0x188ecc, 0x34)
MAC_ADDRESS(0x1f59a8, 0x34)
void TSellArtifactWindow::setWidgetOff(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

// Original: TSellArtifactWindow::SetWidgetDisabled; tradpost.cpp:972
DC_ADDRESS(0x188f00, 0x1c)
MAC_ADDRESS(0x1f59dc, 0x34)
void TSellArtifactWindow::setWidgetDisabled(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TSellCreatureWindow::SetWidgetOn; tradpost.cpp:977
DC_ADDRESS(0x188f1c, 0x38)
MAC_ADDRESS(0x1f5a10, 0x60)
void TSellCreatureWindow::setWidgetOn(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// Original: TSellCreatureWindow::SetWidgetOff; tradpost.cpp:983
DC_ADDRESS(0x188f54, 0x34)
MAC_ADDRESS(0x1f5a70, 0x34)
void TSellCreatureWindow::setWidgetOff(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ACTIVE
                         | widget::WIDGET_DRAWN);
}

// Original: TSellCreatureWindow::SetWidgetDisabled; tradpost.cpp:990
DC_ADDRESS(0x188f88, 0x1c)
MAC_ADDRESS(0x1f5aa4, 0x34)
void TSellCreatureWindow::setWidgetDisabled(short id)
{
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS, id,
                     widget::WIDGET_DIMMED_NODRAW);
}

// E:\gamedcs\tradpost.cpp:995
// Refreshes the resource-trade dialog: the exchange-description line (with
// singular/plural agreement on both sides), the market title, the panel
// enable-dim state, the Artifact-Merchant and Freelancer's-Guild tab gates, and
// the two-column loop over the sell and buy resources (icon, stock, exchange
// ratio, highlight). The final repaint is bUpdate-gated.
// Mac 0x1f5b80..0x1f5c04 chooses both quantities before the word lookups;
// 0x1f5c78/0x1f5c9c and 0x1f6100/0x1f6114 retain the two formatting arms.
// Restoring that complete source model and the signed side counter raises
// Windows 90.22 -> 98.73%; its 38 branches and 54 named calls agree.
// Native message phases retain the icon command before the side split,
// the status command in each resource arm, and the text pointer before its
// command fields. Restoring them raises Windows98.73 ->99.10 (2026-09-27).
// Mac 0x1f6148..0x1f6164 and 0x1f6230..0x1f624c assign each resource
// widget ID before its status mask (99.78% Windows). All 54 named calls agree.
// The one differing statement is the sell arm's g_currentPlayer->m_resources[i]:
// both builds walk g_resourceValueWidgetY with one pointer p and keep
// delta = 0x9c - &g_resourceValueWidgetY in a frame slot, but retail adds
// (delta + p) and then indexes by the player pointer, ours adds
// (delta + player) and indexes by p. Byte-flat: post-increment, a long
// counter, and a function-scope counter.
// Earlier word-order controls were flat; volatile scratch aliases remain unsupported.
// DC 1174..1177 and 1223..1226 select each m_codeX with if/else (score-neutral).
// DC line 1208 calls the ordinary private ComputeTradeRatios
// helper (0x18ad48); lines 1210..1213 choose decimal versus inverse text
// using its outputs. Restore those function-scope Temp locals and the
// canonical call. The ratio and denomination are read; only the maximum
// is unused in this caller and disappears when VC6 expands the helper.
// This removes ratioDone at unchanged 88.5391%, including all five TUs
// that include tradpost.h. Branch-local output lifetimes are also neutral.
// Earlier duplicated decimal-format calls scored 86.8941%; a do/while(0)
// formatting scope scores 86.9674%. Keep the proven helper and its full
// three-output contract instead of copied arithmetic in this caller.
VA(0x005ea6e0, 0x862)
DC_ADDRESS(0x188fa4, 0x602)
MAC_ADDRESS(0x1f5ad8, 0x900)  // ordermap clean run + arity ret 4
void TTradeResourceWindow::update(bool update)
{
    int tempMaxUnitsToTrade;
    int tempLeftDenominated;
    int tempTradeRatio;
    message msg;
    msg.m_id = MESSAGE_WIDGET;

    if (g_selectedArtifact != -1 && g_leftResource != -1 &&
        g_selectedArtifact != g_leftResource) {
        int leftQty, rightQty;
        const char* wordLeft;
        const char* wordRight;
        if (g_ratioInverted) {
            leftQty = g_giveQuantity;
            rightQty = 1;
        } else {
            rightQty = g_giveQuantity;
            leftQty = 1;
        }
        wordRight = rightQty > 1 ? (*g_generalText)[GENERAL_TEXT_UNITS]
                                : (*g_generalText)[GENERAL_TEXT_UNIT];
        wordLeft = leftQty > 1 ? (*g_generalText)[GENERAL_TEXT_UNITS]
                              : (*g_generalText)[GENERAL_TEXT_UNIT];
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_RESOURCE_OFFER_FORMAT],
                leftQty, wordLeft, g_resourceNames[g_leftResource],
                rightQty, wordRight, g_resourceNames[g_selectedArtifact]);
    } else {
        if (g_leftDenominated)
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 2;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(g_text, (*g_generalText)[GENERAL_TEXT_MARKETPLACE]);
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(g_text, (*g_generalText)[GENERAL_TEXT_TRADING_POST]);
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(g_text, g_quickViewText[213]);
        break;
    }
    msg.m_codeY = 1;
    broadcastMessage(msg);

    msg.m_codeY = 0xe;
    sprintf(g_text, (*g_generalText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    broadcastMessage(msg);

    strcpy(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 0xf;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    if (g_selectedArtifact != -1 && g_leftResource != -1 &&
        g_selectedArtifact != g_leftResource) {
        setWidgetOn(5);
        setWidgetOn(7);
        setWidgetOn(3);
        setWidgetOn(4);
        setWidgetOn(0xb);
        setWidgetOn(0xc);
        m_resourceSlider->enable(1);
    } else {
        setWidgetDisabled(5);
        setWidgetDisabled(7);
        setWidgetOff(0xb);
        setWidgetOff(4);
        setWidgetOff(3);
        setWidgetOff(0xc);
        m_resourceSlider->setState(0);
        setWidgetDisabled(6);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_marketHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        (g_townManager->m_townToView->m_type != TOWN_TOWER &&
         g_townManager->m_townToView->m_type != TOWN_DUNGEON) ||
        !g_townManager->m_townToView->hasBuilding(17, false)) {
        setWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        setWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_marketHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        g_townManager->m_townToView->m_type != TOWN_STRONGHOLD ||
        !g_townManager->m_townToView->hasBuilding(21, false)) {
        setWidgetOff(MARKET_TAB_SELL_CREATURE_ID);
    } else {
        setWidgetOn(MARKET_TAB_SELL_CREATURE_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_selectedArtifact != -1 && g_leftResource != -1 &&
            g_selectedArtifact != g_leftResource) {
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.m_codeY = 3;
                msg.m_extra = g_selectedArtifact;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 4;
                msg.m_extraText = g_text;
                if (g_ratioInverted)
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount);
                else
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount * g_giveQuantity);
            } else {
                msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.m_codeY = 0xb;
                msg.m_extra = g_leftResource;
                broadcastMessage(msg);
                if (g_ratioInverted)
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount * g_giveQuantity);
                else
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0xc;
                msg.m_extraText = g_text;
            }
            broadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (side == 0) {
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = 0x15 + i;
                msg.m_extra = 6;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_SELL_WOOD_ID + i;
                broadcastMessage(msg);
                msg.m_codeY = 0x23 + i;
                broadcastMessage(msg);
                msg.m_extraText = g_text;
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0x23 + i;
                sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        g_currentPlayer->m_resources[i]);
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_Y;
                msg.m_extra = g_resourceValueWidgetY[i];
                broadcastMessage(msg);
                if (g_selectedArtifact == i)
                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_SELL_WOOD_ID + i;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            } else {
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = 0x2a + i;
                msg.m_extra = 6;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_BUY_WOOD_ID + i;
                broadcastMessage(msg);
                msg.m_codeY = 0x4d + i;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0x4d + i;
                msg.m_extraText = g_text;
                if (g_selectedArtifact != -1) {
                    if (g_selectedArtifact == i) {
                        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_NOT_AVAILABLE]);
                    } else {
                        computeTradeRatios(g_selectedArtifact, i,
                            &tempTradeRatio, &tempLeftDenominated,
                            &tempMaxUnitsToTrade);
                        if (tempLeftDenominated || tempTradeRatio == 1)
                            sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), tempTradeRatio);
                        else
                            sprintf(g_text, DATA_COMPGEN(0x0068c5dc, inverseRatioFormat, "1/%d"), tempTradeRatio);
                    }
                } else {
                    sprintf(g_text, "");
                }
                broadcastMessage(msg);
                if (g_leftResource == i)
                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                else
                    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_BUY_WOOD_ID + i;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            }
        }
    }

    if (update)
        drawWindow(true, 0xffff0001, 0xffff);
}

VA(0x005eaf50, 0x744)
DC_ADDRESS(0x1895a8, 0x504)
MAC_ADDRESS(0x1f63d8, 0x794)
void TGiveResourceWindow::update(bool update)
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;

    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_GIVE_RESOURCE_FORMAT],
                g_resourceNames[g_selectedArtifact],
                g_colors[
                    m_slotPlayerColor[g_leftResource]]);
    } else {
        if (g_leftDenominated)
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_GIVE_MORE_PROMPT]);
        else
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_GIVE_INSTRUCTIONS]);
    }

    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 2;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_MARKETPLACE));
        break;
    case MARKET_SOURCE_TRADING_POST:
        strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_TRADING_POST));
        break;
    case MARKET_SOURCE_FREELANCER:
        strcpy(g_text, g_quickViewText[213]);
        break;
    }
    msg.m_codeY = 1;
    broadcastMessage(msg);

    msg.m_codeY = 14;
    sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_KINGDOM_RESOURCES));
    broadcastMessage(msg);

    strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_PLAYERS));
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 15;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    int widgetOff = 6;
    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        setWidgetOn(MARKET_DEAL_ID);
        setWidgetOn(4);
        setWidgetOn(12);
        setWidgetOn(MARKET_MAX_ID);
        setWidgetOn(3);
        setWidgetOn(13);
        m_resourceSlider->enable(1);
    } else {
        setWidgetDisabled(MARKET_DEAL_ID);
        setWidgetOff(4);
        setWidgetOff(12);
        setWidgetDisabled(MARKET_MAX_ID);
        setWidgetOff(3);
        setWidgetOff(13);
        m_resourceSlider->setState(0);
        setWidgetDisabled(6);
    }

    if (g_marketSource != MARKET_SOURCE_TRADING_POST && g_marketHero
        && g_marketSource != MARKET_SOURCE_FREELANCER
        && (g_townManager->m_townToView->m_type == TOWN_TOWER
            || g_townManager->m_townToView->m_type == TOWN_DUNGEON)
        && g_townManager->m_townToView->hasBuilding(ARTIFACT_MERCHANTS_ID, false)) {
        setWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        setWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_selectedArtifact != -1 && g_leftResource != -1) {
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.m_codeY = 3;
                msg.m_extra = g_selectedArtifact;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 4;
                msg.m_extraText = g_text;
                int quantityPerTrade = g_giveQuantity;
                if (g_ratioInverted)
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount);
                else
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount * quantityPerTrade);
            } else {
                msg.m_extra = m_slotPlayerColor[g_leftResource];
                msg.m_codeY = 13;
                broadcastMessage(msg);
                strcpy(g_text,
                       g_colors[
                           m_slotPlayerColor[g_leftResource]]);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 12;
                msg.m_extraText = g_text;
            }
            broadcastMessage(msg);
        }

        for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (side == 0) {
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = resource + 21;
                msg.m_extra = widgetOff;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_SELL_WOOD_ID + resource;
                broadcastMessage(msg);
                msg.m_codeY = resource + 35;
                broadcastMessage(msg);

                msg.m_extraText = g_text;
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = resource + 35;
                sprintf(g_text,
                        DATA_COMPGEN(0x00660a1c, decimalFormat,
                                     "%d"),
                        g_currentPlayer->m_resources[resource]);
                broadcastMessage(msg);

                msg.m_codeX = widget::WIDGET_SET_Y;
                msg.m_extra = g_resourceValueWidgetY[resource];
                broadcastMessage(msg);

                msg.m_codeX =
                    g_selectedArtifact == resource ? widget::WIDGET_SET_STATUS
                                                   : widgetOff;
                msg.m_codeY = MARKET_SELL_WOOD_ID + resource;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            } else {
                if (resource < m_recipientCount) {
                    strcpy(g_text,
                           g_colors[m_slotPlayerColor[resource]]);
                    msg.m_codeX = widget::WIDGET_SET_TEXT;
                    msg.m_codeY = resource + 77;
                    msg.m_extraText = g_text;
                    broadcastMessage(msg);

                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                    msg.m_extra = widgetOff;
                    broadcastMessage(msg);

                    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.m_codeY = resource + 49;
                    msg.m_extra = m_slotPlayerColor[resource];
                    broadcastMessage(msg);

                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                    msg.m_extra = widgetOff;
                    broadcastMessage(msg);
                } else {
                    msg.m_codeX = widgetOff;
                    msg.m_codeY = resource + 77;
                    msg.m_extra = widgetOff;
                    broadcastMessage(msg);
                    msg.m_codeY = resource + 49;
                    broadcastMessage(msg);
                }

                msg.m_extra = widget::WIDGET_ACTIVE;
                msg.m_codeY = GIVE_RECIPIENT_SLOT_0_ID + resource;
                broadcastMessage(msg);

                msg.m_codeX =
                    g_leftResource == resource ? widget::WIDGET_SET_STATUS
                                               : widgetOff;
                msg.m_codeY = GIVE_RECIPIENT_SLOT_0_ID + resource;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            }
        }
    }

    if (update)
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// E:\gamedcs\tradpost.cpp:1466
// Refreshes the buy-artifact dialog: the exchange-rate/idle title, the market
// subtitle, the panel enable-dim state, and a two-column loop over the paying
// resources and the artifact-for-sale slots (icon, per-artifact price via the
// inlined ratio math, selection highlight). The final repaint is bUpdate-gated.
// qty is chosen first, then one of two singular/plural lookups; the two idle
// titles are separate sprintf calls; the resource message fields come
// before formatting its count; the common icon command precedes the column
// split, and its second-column assignment is repeated.
VA(0x005eb6a0, 0x7d9)
DC_ADDRESS(0x189aac, 0x580)
MAC_ADDRESS(0x1f6b6c, 0x774)  // ordermap clean run + arity ret 4
void TBuyArtifactWindow::update(bool update)
{
    int tempMaxUnitsToTrade;
    int tempLeftDenominated;
    int tempTradeRatio;
    message msg;
    msg.m_id = MESSAGE_WIDGET;

    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        int qty = g_ratioInverted ? 1 : g_giveQuantity;
        const char* word;
        if (qty > 1)
            word = (*g_generalText)[GENERAL_TEXT_UNITS];
        else
            word = (*g_generalText)[GENERAL_TEXT_UNIT];
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_ARTIFACT_FOR_RESOURCE_FORMAT],
                akArtifactTraits[g_marketArtifacts[g_leftResource]].m_name,
                qty, word, g_resourceNames[g_selectedArtifact]);
    } else {
        if (g_leftDenominated)
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 2;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    switch (g_marketSource) {
    case MARKET_SOURCE_MARKETPLACE:
        strcpy(g_text, g_specialBuildingNames[2][0]);
        break;
    case MARKET_SOURCE_BLACK_MARKET:
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_BLACK_MARKET]);
        break;
    }

    msg.m_codeY = 1;
    broadcastMessage(msg);

    msg.m_codeY = 0xe;
    sprintf(g_text, (*g_generalText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    broadcastMessage(msg);

    strcpy(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 0xf;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    if (g_selectedArtifact == -1 || g_leftResource == -1) {
        setWidgetDisabled(MARKET_DEAL_ID);
        setWidgetOff(4);
        setWidgetOff(8);
        setWidgetOff(0xc);
        setWidgetOff(3);
    } else {
        if (g_rightAmount != 0) {
            setWidgetOn(MARKET_DEAL_ID);
        } else {
            setWidgetDisabled(MARKET_DEAL_ID);
        }
        setWidgetOn(4);
        setWidgetOn(3);
        setWidgetOn(8);
        setWidgetOn(0xc);
    }

    if (g_marketSource == MARKET_SOURCE_BLACK_MARKET ||
        g_marketSource == MARKET_SOURCE_FREELANCER) {
        setWidgetOff(MARKET_TAB_TRADE_ID);
        setWidgetOff(MARKET_TAB_GIVE_ID);
        setWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    } else {
        setWidgetOn(MARKET_TAB_TRADE_ID);
        setWidgetOn(MARKET_TAB_GIVE_ID);
        setWidgetOn(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (int col = 0; col < 2; ++col) {
        if (g_selectedArtifact != -1 && g_leftResource != -1) {
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            if (col == 0) {
                msg.m_extra = g_selectedArtifact;
                msg.m_codeY = 3;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 4;
                msg.m_extraText = g_text;
                if (g_ratioInverted)
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount);
                else
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount * g_giveQuantity);
            } else {
                msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.m_codeY = 8;
                msg.m_extra = g_marketArtifacts[g_leftResource];
                broadcastMessage(msg);
                sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        g_rightAmount);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0xc;
                msg.m_extraText = g_text;
            }
            // Both columns share the quantity-text broadcast.
            broadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (col == 0) {
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = 0x15 + i;
                msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_SELL_WOOD_ID + i;
                broadcastMessage(msg);
                msg.m_codeY = 0x23 + i;
                broadcastMessage(msg);
                msg.m_extraText = g_text;
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0x23 + i;
                sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        g_currentPlayer->m_resources[i]);
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_Y;
                msg.m_extra = g_resourceValueWidgetY[i];
                broadcastMessage(msg);
                msg.m_codeX = (g_selectedArtifact == i) ? widget::WIDGET_SET_STATUS
                                                     : widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_SELL_WOOD_ID + i;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            } else {
                msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                if (g_marketArtifacts[i] != ARTIFACT_NONE) {
                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                    msg.m_codeY = 0x38 + i;
                    broadcastMessage(msg);
                    msg.m_codeY = 0x4d + i;
                    broadcastMessage(msg);
                    msg.m_extra = widget::WIDGET_ACTIVE;
                    msg.m_codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    broadcastMessage(msg);
                    if (g_selectedArtifact != -1) {
                        computeTradeRatios(g_selectedArtifact, i,
                            &tempTradeRatio, &tempLeftDenominated,
                            &tempMaxUnitsToTrade);
                        sprintf(g_text, DATA_COMPGEN(0x0068c5dc, inverseRatioFormat, "1/%d"), tempTradeRatio);
                    } else {
                        sprintf(g_text, "");
                    }
                    msg.m_codeX = widget::WIDGET_SET_TEXT;
                    msg.m_codeY = 0x4d + i;
                    msg.m_extraText = g_text;
                    broadcastMessage(msg);
                    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.m_codeY = 0x38 + i;
                    msg.m_extra = g_marketArtifacts[i];
                    broadcastMessage(msg);
                } else {
                    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.m_codeY = 0x38 + i;
                    broadcastMessage(msg);
                    msg.m_codeY = 0x4d + i;
                    broadcastMessage(msg);
                    msg.m_extra = widget::WIDGET_ACTIVE;
                    msg.m_codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                    broadcastMessage(msg);
                }
                msg.m_codeX = (g_leftResource == i) ? widget::WIDGET_SET_STATUS
                                                 : widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = BUY_ARTIFACT_SLOT_0_ID + i;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            }
        }
    }

    if (update)
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

VA(0x005ebe80, 0x6cb)
DC_ADDRESS(0x18a02c, 0x522)
MAC_ADDRESS(0x1f72e0, 0x684)
void TSellArtifactWindow::update(bool update)
{
    int tempMaxUnitsToTrade;
    int tempLeftDenominated;
    int tempTradeRatio;
    message msg;
    int art;
    int rightQty;
    msg.m_id = MESSAGE_WIDGET;

    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        if (g_ratioInverted)
            rightQty = g_giveQuantity;
        else
            rightQty = 1;
        if (g_selectedArtifact < kNumArtifactSlots) {
            art = g_marketHero->getArtifact(TArtifactSlot(g_selectedArtifact)).m_artifactId;
        } else {
            art = g_marketHero->getBackpack(
                (g_backpackStart + g_selectedArtifact - kNumArtifactSlots)
                % g_marketHero->getNumberInBackpack(true)).m_artifactId;
        }
        sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_TRADE_RESOURCE_FOR_ARTIFACT_FORMAT),
                rightQty,
                (rightQty > 1) ? g_generalText->GetText(GENERAL_TEXT_UNITS)
                                : g_generalText->GetText(GENERAL_TEXT_UNIT),
                g_resourceNames[g_leftResource], akArtifactTraits[art].m_name);
    } else if (g_leftDenominated) {
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
    } else {
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 2;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    strcpy(g_text, g_specialBuildingNames[2][0]);
    msg.m_codeY = 1;
    broadcastMessage(msg);

    msg.m_codeY = 0xe;
    sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_HERO_ARTIFACTS_FORMAT), g_marketHero->m_name);
    broadcastMessage(msg);

    strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_TRADE_AVAILABLE));
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 0xf;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        setWidgetOn(MARKET_DEAL_ID);
        setWidgetOn(4);
        setWidgetOn(0xb);
        setWidgetOn(0xc);
        setWidgetOn(9);
    } else {
        setWidgetDisabled(MARKET_DEAL_ID);
        setWidgetOff(4);
        setWidgetOff(0xb);
        setWidgetOff(0xc);
        setWidgetOff(9);
    }

    if (g_marketHero->getNumberInBackpack(true) < 6) {
        setWidgetDisabled(MARKET_ARTIFACT_LEFT_ARROW_ID);
        setWidgetDisabled(MARKET_ARTIFACT_RIGHT_ARROW_ID);
    }

    for (int i2 = 0; i2 < 2; ++i2) {
        if (g_selectedArtifact != -1 && g_leftResource != -1) {
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            if (i2 == 0) {
                msg.m_codeY = 9;
                if (g_selectedArtifact < kNumArtifactSlots) {
                    msg.m_extra = g_marketHero->getArtifact(TArtifactSlot(
                        g_selectedArtifact)).m_artifactId;
                } else {
                    msg.m_extra = g_marketHero->getBackpack(
                        (g_backpackStart + g_selectedArtifact - kNumArtifactSlots)
                        % g_marketHero->getNumberInBackpack(true)).m_artifactId;
                }
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 4;
                msg.m_extraText = g_text;
                if (g_ratioInverted)
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_rightAmount);
                else
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount * g_giveQuantity);
            } else {
                msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.m_extra = g_leftResource;
                msg.m_codeY = 0xb;
                broadcastMessage(msg);
                if (g_ratioInverted)
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_rightAmount * g_giveQuantity);
                else
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_rightAmount);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 0xc;
                msg.m_extraText = g_text;
            }
            broadcastMessage(msg);
        }

        for (int i = 0; i < NUM_RESOURCES; ++i) {
            if (i2 == 1) {
                msg.m_codeY = i + 0x2a;
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_BUY_WOOD_ID + i;
                broadcastMessage(msg);
                msg.m_codeY = i + 0x4d;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = i + 0x4d;
                msg.m_extraText = g_text;
                if (g_selectedArtifact != -1) {
                    computeTradeRatios(g_selectedArtifact, i,
                                       &tempTradeRatio,
                                       &tempLeftDenominated,
                                       &tempMaxUnitsToTrade);
                    sprintf(g_text, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            tempTradeRatio);
                } else {
                    sprintf(g_text, "");
                }
                broadcastMessage(msg);
                msg.m_codeX = (g_leftResource == i) ? widget::WIDGET_SET_STATUS
                                                 : widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_BUY_WOOD_ID + i;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            }
        }
        if (i2 == 0) {
            for (int slot = 0; slot < 0x17; ++slot) {
                msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_ARTIFACT_SLOT_00_ID + slot;
                msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                broadcastMessage(msg);
                updateSellArtifactWidget(msg, slot);
                broadcastMessage(msg);
            }
        }
    }

    if (update)
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// E:\gamedcs\tradpost.cpp:1920
// Refreshes every widget of the sell-creature dialog from the current trade
// selection: the header line, the fixed labels, the enable/dim state of the
// panels and slider, and, in a two-pane loop, each army slot (creature icon +
// count) and each buy-resource button (icon, exchange ratio, highlight). The
// final repaint is gated by bUpdate.
// The icon message is set before the column split and repeated in the
// resource column.
VA(0x005ec550, 0x7ba)
DC_ADDRESS(0x18a550, 0x63a)
MAC_ADDRESS(0x1f7964, 0x7e0)  // ordermap clean run + arity ret 4
void TSellCreatureWindow::update(bool update)
{
    int tempMaxUnitsToTrade;
    int tempLeftDenominated;
    int tempTradeRatio;
    message msg;
    int rightQty;
    int leftQty;
    msg.m_id = MESSAGE_WIDGET;

    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        if (g_ratioInverted) {
            leftQty = g_giveQuantity;
            rightQty = 1;
        } else {
            leftQty = 1;
            rightQty = g_giveQuantity;
        }
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_CREATURE_FOR_RESOURCE_FORMAT], leftQty,
                leftQty > 1 ? (*g_generalText)[GENERAL_TEXT_UNITS]
                             : (*g_generalText)[GENERAL_TEXT_UNIT],
                g_resourceNames[g_leftResource], rightQty,
                rightQty > 1
                    ? akCreatureTypeTraits[
                          g_marketHero->m_army.m_armies[g_selectedArtifact]]
                          .m_plural_name
                    : akCreatureTypeTraits[
                          g_marketHero->m_army.m_armies[g_selectedArtifact]]
                          .m_name);
    } else {
        if (g_leftDenominated)
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_ACCEPTED_MESSAGE]);
        else
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_INSTRUCTIONS]);
    }

    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 2;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    strcpy(g_text, g_specialBuildingNames[6][4]);
    msg.m_codeY = 1;
    broadcastMessage(msg);

    msg.m_codeY = 14;
    sprintf(g_text, (*g_generalText)[GENERAL_TEXT_HERO_CREATURES_FORMAT], g_marketHero->m_name);
    broadcastMessage(msg);

    strcpy(g_text, (*g_generalText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.m_codeX = widget::WIDGET_SET_TEXT;
    msg.m_codeY = 15;
    msg.m_extraText = g_text;
    broadcastMessage(msg);

    int widgetOff = 6;
    if (g_selectedArtifact != -1 && g_leftResource != -1) {
        setWidgetOn(MARKET_DEAL_ID);
        setWidgetOn(MARKET_MAX_ID);
        setWidgetOn(4);
        setWidgetOn(11);
        setWidgetOn(12);
        setWidgetOn(10);
        m_creatureSlider->enable(1);
    } else {
        setWidgetDisabled(MARKET_DEAL_ID);
        setWidgetDisabled(MARKET_MAX_ID);
        setWidgetOff(4);
        setWidgetOff(11);
        setWidgetOff(12);
        setWidgetOff(10);
        m_creatureSlider->setState(0);
        setWidgetDisabled(6);
    }

    if (g_marketSource == MARKET_SOURCE_FREELANCER) {
        // These four tabs are cleared with SetWidgetOff (0x1006).
        setWidgetOff(MARKET_TAB_TRADE_ID);
        setWidgetOff(MARKET_TAB_GIVE_ID);
        setWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
        setWidgetOff(MARKET_TAB_SELL_ARTIFACT_ID);
    }

    for (int side = 0; side < 2; ++side) {
        if (g_selectedArtifact != -1 && g_leftResource != -1) {
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.m_codeY = 10;
                msg.m_extra = g_marketHero->m_army.m_armies[g_selectedArtifact] + 2;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 4;
                msg.m_extraText = g_text;
                if (g_ratioInverted)
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount);
                else
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount * g_giveQuantity);
            } else {
                msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.m_codeY = 11;
                msg.m_extra = g_leftResource;
                broadcastMessage(msg);
                if (g_ratioInverted)
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount * g_giveQuantity);
                else
                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_rightAmount);
                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = 12;
                msg.m_extraText = g_text;
            }
            broadcastMessage(msg);
        }

        for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
            if (side == 0) {
                msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
                msg.m_codeY = MARKET_CREATURE_SLOT_0_ID + resource;
                msg.m_extra = widgetOff;
                broadcastMessage(msg);

                if (g_marketHero->m_army.m_numTroops[resource] == 0) {
                    msg.m_codeY = resource + 132;
                    broadcastMessage(msg);
                    msg.m_codeY = resource + 35;
                } else {
                    msg.m_codeX = widget::WIDGET_SET_STATUS;
                    msg.m_extra = widget::WIDGET_ACTIVE;
                    broadcastMessage(msg);

                    msg.m_codeY = resource + 132;
                    msg.m_extra = widgetOff;
                    broadcastMessage(msg);

                    msg.m_codeY = resource + 35;
                    broadcastMessage(msg);

                    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.m_codeY = resource + 132;
                    msg.m_extra = g_marketHero->m_army.m_armies[resource] + 2;
                    broadcastMessage(msg);

                    sprintf(g_text,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_marketHero->m_army.m_numTroops[resource]);
                    msg.m_codeX = widget::WIDGET_SET_TEXT;
                    msg.m_codeY = resource + 35;
                    msg.m_extraText = g_text;
                    broadcastMessage(msg);

                    msg.m_codeX = widget::WIDGET_SET_Y;
                    msg.m_extra = g_creatureRowY[resource];
                }
                broadcastMessage(msg);

                msg.m_codeX = g_selectedArtifact == resource
                    ? widget::WIDGET_SET_STATUS : widgetOff;
                msg.m_codeY = MARKET_CREATURE_SLOT_0_ID + resource;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            } else {
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = resource + 42;
                msg.m_extra = widgetOff;
                broadcastMessage(msg);
                msg.m_codeY = MARKET_BUY_WOOD_ID + resource;
                broadcastMessage(msg);
                msg.m_codeY = resource + 77;
                broadcastMessage(msg);

                msg.m_codeX = widget::WIDGET_SET_TEXT;
                msg.m_codeY = resource + 77;
                msg.m_extraText = g_text;
                if (g_selectedArtifact != -1) {
                    computeTradeRatios(g_selectedArtifact, resource,
                                       &tempTradeRatio,
                                       &tempLeftDenominated,
                                       &tempMaxUnitsToTrade);
                    if (!tempLeftDenominated && tempTradeRatio != 1)
                        sprintf(g_text,
                                DATA_COMPGEN(0x0068c5dc,
                                             creatureInverseFormat,
                                             "1/%d"),
                                tempTradeRatio);
                    else
                        sprintf(g_text,
                                DATA_COMPGEN(0x00660a1c,
                                             decimalFormat,
                                             "%d"),
                                tempTradeRatio);
                } else {
                    sprintf(g_text, "");
                }
                broadcastMessage(msg);

                msg.m_codeX =
                    g_leftResource == resource ? widget::WIDGET_SET_STATUS
                                               : widgetOff;
                msg.m_codeY = MARKET_BUY_WOOD_ID + resource;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
            }
        }
    }

    if (update)
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// Every DC tradpost.obj caller indexes the ushort table itself; the trade
// ratio bodies below read g_marketValues directly, as that source did.
VA(0x005ecd10, 0x0B)
DC_ADDRESS(0x18ab8c, 0xe)
MAC_ADDRESS(0x1f8144, 0x14)
long getMarketValue(EGameResource resource)
{
    return g_marketValues[resource + 1];
}

VA(0x005ecd20, 0x94)
DC_ADDRESS(0x18ab9c, 0x1ac)
MAC_ADDRESS(0x1f8158, 0xe4)
double getTradeRatio(EGameResource source, EGameResource dest, double efficiency)
{
    double ratio = static_cast<double>(g_marketValues[dest + 1])
                 / (static_cast<double>(g_marketValues[source + 1]) * efficiency);
    if (ratio >= 1.0)
        ratio = static_cast<double>(static_cast<long>(ratio + 0.999));
    else
        ratio = 1.0 / static_cast<double>(static_cast<long>(1.0 / ratio));
    return ratio;
}

// E:\gamedcs\tradpost.cpp:2181
// bInLeftDenominated, iInMaxUnitsToTrade. DC 2184..2197 proves both
// rounded ratios and the resource-limited maximum. Complete expands this
// ordinary helper in Update; the discarded maximum then disappears.
DC_ADDRESS(0x18ad48, 0x140)
MAC_ADDRESS(0x1f823c, 0xc0)
void TTradeResourceWindow::computeTradeRatios(int inLeftResource,
    int inRightResource, int* inTradeRatio, int* inLeftDenominated,
    int* inMaxUnitsToTrade)
{
    float leftValue = static_cast<float>(g_marketValues[inLeftResource + 1])
        * g_tradingPostEfficency[g_marketCount];
    float ratio = static_cast<float>(g_marketValues[inRightResource + 1]) / leftValue;
    if (ratio >= 1.0f) {
        *inLeftDenominated = 0;
        *inTradeRatio = static_cast<long>(ratio + 0.5);
        *inMaxUnitsToTrade =
            g_currentPlayer->m_resources[inLeftResource] / *inTradeRatio;
    } else {
        *inLeftDenominated = 1;
        *inTradeRatio = static_cast<long>(1.0f / ratio + 0.5);
        *inMaxUnitsToTrade = g_currentPlayer->m_resources[inLeftResource];
    }
}

// Original: TGiveResourceWindow::ComputeTradeRatios; tradpost.cpp:2202
DC_ADDRESS(0x18ae88, 0x6c)
MAC_ADDRESS(0x1f833c, 0x2c)
void TGiveResourceWindow::computeTradeRatios(int inLeftResource,
    int inRightResource, int* inTradeRatio, int* inLeftDenominated,
    int* inMaxUnitsToTrade)
{
    *inLeftDenominated = 0;
    *inTradeRatio = 1;
    *inMaxUnitsToTrade = g_currentPlayer->m_resources[inLeftResource];
}

// Original: TBuyArtifactWindow::ComputeTradeRatios; tradpost.cpp:2209
// Both DC and Complete use 0.5.
DC_ADDRESS(0x18aef4, 0xe0)
MAC_ADDRESS(0x1f8368, 0xf4)
void TBuyArtifactWindow::computeTradeRatios(int inLeftResource,
    int inRightResource, int* inTradeRatio, int* inLeftDenominated,
    int* inMaxUnitsToTrade)
{
    *inLeftDenominated = 0;
    float leftValue = static_cast<float>(g_artifactMarketValues[inLeftResource + 1])
        * g_artifactPurchaseEfficency[g_marketCount];
    float artifactValue = static_cast<float>(
        akArtifactTraits[g_marketArtifacts[inRightResource]].m_cost);
    if (leftValue == 0.0f || artifactValue == 0.0f) {
        *inTradeRatio = 0;
        *inMaxUnitsToTrade = 0;
    } else {
        float ratio = artifactValue / leftValue;
        *inTradeRatio = static_cast<long>(ratio + 0.5);
        *inMaxUnitsToTrade = g_currentPlayer->m_resources[inLeftResource]
            / *inTradeRatio;
    }
}

// DC gives the market value its own row (2240, with the __utos conversion)
// before the division row 2241. The artifact reads and the clamp have one
// scope per body (a braced body has two), so they stay unbraced.
VA(0x005ecdc0, 0xbb)
DC_ADDRESS(0x18afd4, 0x140)
MAC_ADDRESS(0x1f845c, 0x118)
void TSellArtifactWindow::computeTradeRatios(int inLeftResource, int inRightResource, int* inTradeRatio, int* inLeftDenominated, int* inMaxUnitsToTrade)
{
    type_artifact artifact;
    if (inLeftResource < kNumArtifactSlots)
        artifact = g_marketHero->getArtifact(TArtifactSlot(inLeftResource));
    else
        // Original bug: the backpack index ignores g_backpackStart, which
        // update, windowHandler's sale and updateSellArtifactWidget apply,
        // so a scrolled backpack is priced from the unscrolled row.
        artifact = g_marketHero->getBackpack(inLeftResource - kNumArtifactSlots);

    float leftValue =
        static_cast<float>(akArtifactTraits[artifact.m_artifactId].m_cost)
        * g_artifactPurchaseEfficency[g_marketCount];
    float marketValue =
        static_cast<float>(g_marketValues[inRightResource + 1]);
    float result = leftValue / marketValue;
    if (result < 1.0f)
        result = 1.0f;

    *inLeftDenominated = 1;
    *inTradeRatio = static_cast<long>(result + 0.5);
    *inMaxUnitsToTrade = 1;
}

// E:\gamedcs\tradpost.cpp:2250
// The left column is the hero's army; the exchange is the resource's market
// value over the creature's gold cost scaled by efficiency. When each creature
// buys at least one unit of the resource the ratio is left-denominated; below
// that it inverts to units-per-resource. The tradeable count is the stack size
// (less one when it is the hero's only army) divided by the ratio.
VA(0x005ece80, 0x157)
DC_ADDRESS(0x18b114, 0x1d4)
MAC_ADDRESS(0x1f8574, 0x1e4)  // anchor-callee (TSellCreatureWindow::Update+WindowHandler) + GetNumArmies
void TSellCreatureWindow::computeTradeRatios(int inLeftResource, int inRightResource, int* inTradeRatio, int* inLeftDenominated, int* inMaxUnitsToTrade)
{
    float denominator = static_cast<float>(akCreatureTypeTraits[
                            g_marketHero->m_army.m_armies[inLeftResource]].cost[GOLD])
                      * g_creatureSaleEfficency[g_marketCount];
    float ratio = static_cast<float>(g_marketValues[inRightResource + 1]) / denominator;
    if (ratio >= 1.0f) {
        *inLeftDenominated = 0;
        *inTradeRatio = static_cast<long>(ratio + 0.5);
        if (g_marketHero->m_army.getNumArmies() == 1)
            *inMaxUnitsToTrade =
                (g_marketHero->m_army.m_numTroops[inLeftResource] - 1) / *inTradeRatio;
        else
            *inMaxUnitsToTrade =
                g_marketHero->m_army.m_numTroops[inLeftResource] / *inTradeRatio;
    } else {
        if (ratio == 0.0f) {
            *inLeftDenominated = 1;
            *inTradeRatio = 0;
            *inMaxUnitsToTrade = 0;
        } else {
            *inLeftDenominated = 1;
            *inTradeRatio = static_cast<long>(1.0f / ratio + 0.5);
            if (g_marketHero->m_army.getNumArmies() == 1)
                *inMaxUnitsToTrade =
                    g_marketHero->m_army.m_numTroops[inLeftResource] - 1;
            else
                *inMaxUnitsToTrade =
                    g_marketHero->m_army.m_numTroops[inLeftResource];
        }
    }
    // DC 2268 and 2274 store bInLeftDenominated in the zero and nonzero
    // inverted-ratio arms separately.
}

// The four private helpers below survive only as inlined bodies in the retail
// x86 WindowHandler. Dreamcast names and xrefs prove their source boundaries;
// their placement here restores the original source order after both surviving
// ComputeTradeRatios definitions.

// Original: TTradeResourceWindow::SetupNewTrade; tradpost.cpp:2286
DC_ADDRESS(0x18b2e8, 0x40)
MAC_ADDRESS(0x1f8758, 0x64)
void TTradeResourceWindow::setupNewTrade()
{
    computeTradeRatios(g_selectedArtifact, g_leftResource,
        &g_giveQuantity, &g_ratioInverted, &g_maxTradeUnits);
    m_resourceSlider->setResolution(g_maxTradeUnits + 1);
    g_rightAmount = 0;
}

// Original: TGiveResourceWindow::SetupNewTrade; tradpost.cpp:2294
DC_ADDRESS(0x18b328, 0x40)
MAC_ADDRESS(0x1f87bc, 0x64)
void TGiveResourceWindow::setupNewTrade()
{
    computeTradeRatios(g_selectedArtifact, g_leftResource,
        &g_giveQuantity, &g_ratioInverted, &g_maxTradeUnits);
    m_resourceSlider->setResolution(g_maxTradeUnits + 1);
    g_rightAmount = 0;
}

// Original: TBuyArtifactWindow::SetupNewTrade; tradpost.cpp:2302
DC_ADDRESS(0x18b368, 0x40)
MAC_ADDRESS(0x1f8820, 0x6c)
void TBuyArtifactWindow::setupNewTrade()
{
    computeTradeRatios(g_selectedArtifact, g_leftResource,
        &g_giveQuantity, &g_ratioInverted, &g_maxTradeUnits);
    g_rightAmount = g_currentPlayer->m_resources[g_selectedArtifact]
        >= g_giveQuantity;
}

// E:\gamedcs\tradpost.cpp:2312
DC_ADDRESS(0x18b3a8, 0x2a)
MAC_ADDRESS(0x1f888c, 0x3c)
void TSellArtifactWindow::setupNewTrade()
{
    computeTradeRatios(g_selectedArtifact, g_leftResource,
        &g_giveQuantity, &g_ratioInverted, &g_maxTradeUnits);
    g_rightAmount = 1;
}

// Original: TSellCreatureWindow::SetupNewTrade; tradpost.cpp:2319
DC_ADDRESS(0x18b3d4, 0x40)
MAC_ADDRESS(0x1f88c8, 0x64)
void TSellCreatureWindow::setupNewTrade()
{
    computeTradeRatios(g_selectedArtifact, g_leftResource,
        &g_giveQuantity, &g_ratioInverted, &g_maxTradeUnits);
    m_creatureSlider->setResolution(g_maxTradeUnits + 1);
    g_rightAmount = 0;
}

// E:\gamedcs\tradpost.cpp:2327
// The shared message constructor owns the zero fields.
// DC names the local `msg`, tests the loop at 2334 and increments on its own
// body line 2339: a while loop over a counter that is zero before the
// backpack count is read (DC 0x18b424, retail 0x5ee17a ahead of the call).
DC_ADDRESS(0x18b414, 0x76)
MAC_ADDRESS(0x1f892c, 0xf4)
void TSellArtifactWindow::updateMarketBackpack()
{
    int k = 0;
    long numInBackpack = g_marketHero->getNumberInBackpack(true);
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
    while (k < 5 && k < numInBackpack) {
        msg.m_codeY = k + 0x66;
        msg.m_extra = g_marketHero->getBackpack(
            ((g_backpackStart & 0xff) + k) % numInBackpack).m_artifactId;
        broadcastMessage(msg);
        k++;
    }
}

// E:\gamedcs\tradpost.cpp:2344
DC_ADDRESS(0x18b48c, 0x3a)
MAC_ADDRESS(0x1f8a20, 0x60)
void TSellArtifactWindow::incrementBackpackStart()
{
    long numInBackpack = g_marketHero->getNumberInBackpack(true);
    if (numInBackpack > 5) {
        g_backpackStart = static_cast<unsigned char>(
            ((g_backpackStart & 0xff) + 1) % numInBackpack);
        updateMarketBackpack();
    }
}

// E:\gamedcs\tradpost.cpp:2356
DC_ADDRESS(0x18b4c8, 0x78)
MAC_ADDRESS(0x1f8a80, 0x64)
void TSellArtifactWindow::decrementBackpackStart()
{
    long numInBackpack = g_marketHero->getNumberInBackpack(true);
    if (numInBackpack > 5) {
        g_backpackStart = static_cast<unsigned char>(
            ((g_backpackStart & 0xff) + numInBackpack - 1) % numInBackpack);
        updateMarketBackpack();
    }
}

// E:\gamedcs\tradpost.cpp:2368
// The resource-trade dialog handler. Widget subtype 0xd carries the two trade
// panels (execute the pending trade, jump the slider to max) and the tab
// buttons that hand the next pane back to DoMarket; subtype 0xc carries the
// sell/buy resource buttons, each re-selecting a side and recomputing the
// exchange ratio through the inlined ComputeTradeRatios. Hover events copy the
// rollover string.
VA(0x005ecfe0, 0x3ba)
DC_ADDRESS(0x18b540, 0x284)
MAC_ADDRESS(0x1f8ae4, 0x2c8)  // anchor-vtable 0x6439f8 slot 9
int TTradeResourceWindow::windowHandler(message& msg)
{
    int r = CAdvPopup::windowHandler(msg);
    if (r != 0)
        return r;

    int exit = 0;

    if (msg.m_id != MESSAGE_MOUSE_MOVE) {
        if (msg.m_id != MESSAGE_WIDGET)
            return 1;

    switch (msg.m_codeX) {
    case widget::WIDGET_DESELECT:
        switch (msg.m_codeY) {
        case MARKET_DEAL_ID:
            if (g_rightAmount == 0)
                return 1;
            if (g_ratioInverted) {
                g_currentPlayer->m_resources[g_leftResource] +=
                    g_giveQuantity * g_rightAmount;
                g_currentPlayer->m_resources[g_selectedArtifact] -= g_rightAmount;
            } else {
                g_currentPlayer->m_resources[g_selectedArtifact] -=
                    g_giveQuantity * g_rightAmount;
                g_currentPlayer->m_resources[g_leftResource] += g_rightAmount;
            }
            g_leftDenominated = 1;
            g_leftResource = -1;
            g_selectedArtifact = -1;
            break;
        case MARKET_MAX_ID:
            g_rightAmount = g_maxTradeUnits;
            m_resourceSlider->setState(g_maxTradeUnits);
            break;
        case MARKET_TAB_GIVE_ID:
        case MARKET_TAB_BUY_ARTIFACT_ID:
        case MARKET_TAB_SELL_CREATURE_ID:
            g_windowManager->m_dialogReturn = msg.m_codeY - MARKET_TAB_TRADE_ID;
            exit = 1;
            g_leftResource = -1;
            g_selectedArtifact = -1;
            g_leftDenominated = 0;
            break;
        default:
            return 1;
        }
        break;
    case widget::WIDGET_SELECT:
        switch (msg.m_codeY) {
        case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
        case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
        case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
        case MARKET_SELL_GOLD_ID: {
            int sellRes = msg.m_codeY - MARKET_SELL_WOOD_ID;
            if (sellRes == g_selectedArtifact)
                return 1;
            int buyRes = g_leftResource;
            g_selectedArtifact = sellRes;
            if (buyRes != -1) {
                setupNewTrade();
            }
            break;
        }
        case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
        case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
        case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
        case MARKET_BUY_GOLD_ID: {
            int buyRes = msg.m_codeY - MARKET_BUY_WOOD_ID;
            if (buyRes == g_leftResource)
                return 1;
            int sellRes = g_selectedArtifact;
            g_leftResource = buyRes;
            if (sellRes != -1) {
                setupNewTrade();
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

    update(true);
    if (exit) {
        msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 1;
    }

    g_windowManager->convertToHover(msg);
    if (msg.m_codeY != m_lastHoverId) {
        m_lastHoverId = msg.m_codeY;
        setRolloverText(msg.m_codeY);
    }
    return 1;
}

VA(0x005ed3a0, 0x1a2)
DC_ADDRESS(0x18b7c4, 0x110)
MAC_ADDRESS(0x1f8dac, 0x1a4)
void TTradeResourceWindow::setRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(g_text, g_resourceWindowHelp[0].m_text); break;
    case MARKET_MAX_ID: strcpy(g_text, g_resourceWindowHelp[1].m_text); break;
    case MARKET_TAB_GIVE_ID: strcpy(g_text, g_resourceWindowHelp[2].m_text); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(g_text, g_resourceWindowHelp[3].m_text); break;
    case MARKET_TAB_SELL_CREATURE_ID: strcpy(g_text, g_resourceWindowHelp[4].m_text); break;
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_BUY_WOOD_ID]);
        break;
    case MARKET_COMMAND_ID: strcpy(g_text, g_resourceWindowHelp[5].m_text); break;
    default: strcpy(g_text, ""); break;
    }
    message update;
    update.m_extraText = g_text;
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.m_extra);
    drawWindow(false, 0x92, 0x93);
    g_windowManager->updateScreen(m_x + 8, m_y + 0x238, 0x249, 0x12);
}

// E:\gamedcs\tradpost.cpp:2566
// The give-resource dialog handler. Subtype 0xc selects the resource to give
// (0x1c..0x22) or the recipient player slot (0x46..0x4c), arming a 1:1 transfer;
// subtype 0xd runs the give/max panels and the tab-command buttons. Executing
// the gift moves the resource into the recipient's row and, when the recipient
// is a networked human, transmits the gift message. Hover copies the rollover.
// The exit/update flags are initialized first, and update is set only in
// the five successful arms before the common phase.
VA(0x005ed550, 0x2f1)
DC_ADDRESS(0x18b8d4, 0x26c)
MAC_ADDRESS(0x1f8f50, 0x314)  // anchor-vtable 0x643a34 slot 9
int TGiveResourceWindow::windowHandler(message& msg)
{
    int r = CAdvPopup::windowHandler(msg);
    if (r != 0)
        return r;

    int exit = 0;
    int updateFlag = 0;

    switch (msg.m_id) {
    case MESSAGE_WIDGET:
        switch (msg.m_codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.m_codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID: {
                int res = msg.m_codeY - MARKET_SELL_WOOD_ID;
                if (res == g_selectedArtifact)
                    break;
                updateFlag = 1;
                g_selectedArtifact = res;
                if (g_leftResource != -1) {
                    setupNewTrade();
                }
                break;
            }
            case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
            case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
            case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
            case GIVE_RECIPIENT_SLOT_6_ID: {
                int recip = msg.m_codeY - GIVE_RECIPIENT_SLOT_0_ID;
                if (recip == g_leftResource)
                    break;
                updateFlag = 1;
                g_leftResource = recip;
                if (g_selectedArtifact != -1) {
                    setupNewTrade();
                }
                break;
            }
            default:
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case MARKET_DEAL_ID: {
                if (g_rightAmount == 0)
                    break;
                g_currentPlayer->m_resources[g_selectedArtifact] -= g_rightAmount;
                int color = m_slotPlayerColor[g_leftResource];
                g_game->m_players[color].m_resources[g_selectedArtifact] += g_rightAmount;
                if (g_remoteOn && g_game->m_players[color].isHuman()) {
                    CGiftMsg m(g_game->getLocalPlayerGamePos(),
                               g_selectedArtifact, g_rightAmount);
                    transmitRemoteData(&m, color, false, true);
                }
                updateFlag = 1;
                g_leftDenominated = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                break;
            }
            case MARKET_MAX_ID:
                updateFlag = 1;
                g_rightAmount = g_maxTradeUnits;
                m_resourceSlider->setState(g_maxTradeUnits);
                break;
            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                updateFlag = 1;
                exit = 1;
                g_windowManager->m_dialogReturn = msg.m_codeY - MARKET_TAB_TRADE_ID;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                g_leftDenominated = 0;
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
        g_windowManager->convertToHover(msg);
        if (msg.m_codeY != m_lastHoverId) {
            m_lastHoverId = msg.m_codeY;
            setRolloverText(msg.m_codeY);
        }
        return 1;

    default:
        break;
    }

    if (updateFlag)
        update(true);
    if (exit) {
        msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 1;
}

VA(0x005ed850, 0x190)
DC_ADDRESS(0x18bb40, 0x124)
MAC_ADDRESS(0x1f9264, 0x1b8)
void TGiveResourceWindow::setRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(g_text, g_giveResourceWindowHelp[0].m_text); break;
    case MARKET_MAX_ID: strcpy(g_text, g_giveResourceWindowHelp[1].m_text); break;
    case MARKET_TAB_TRADE_ID: strcpy(g_text, g_giveResourceWindowHelp[2].m_text); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(g_text, g_giveResourceWindowHelp[3].m_text); break;
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case GIVE_RECIPIENT_SLOT_0_ID: case GIVE_RECIPIENT_SLOT_1_ID:
    case GIVE_RECIPIENT_SLOT_2_ID: case GIVE_RECIPIENT_SLOT_3_ID:
    case GIVE_RECIPIENT_SLOT_4_ID: case GIVE_RECIPIENT_SLOT_5_ID:
    case GIVE_RECIPIENT_SLOT_6_ID:
        sprintf(g_text, (*g_generalText)[GENERAL_TEXT_PLAYER_FORMAT],
                g_colors[m_slotPlayerColor[codeY - GIVE_RECIPIENT_SLOT_0_ID]]);
        break;
    case MARKET_COMMAND_ID: strcpy(g_text, g_giveResourceWindowHelp[4].m_text); break;
    default: strcpy(g_text, ""); break;
    }
    message update;
    update.m_extraText = g_text;
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.m_extra);
    drawWindow(false, 0x92, 0x93);
    g_windowManager->updateScreen(m_x + 8, m_y + 0x238, 0x249, 0x12);
}

// E:\gamedcs\tradpost.cpp:2743
// The buy-artifact dialog handler. Subtype 0xc picks the paying resource or an
// artifact-for-sale slot (each re-selection re-runs the inlined artifact-price
// ComputeTradeRatios); subtype 0xd commits the purchase (spend resources, give
// the artifact, empty the slot) or the two tab-command panels; subtype 0xe
// right-clicks an artifact slot into its info popup. Hover copies the rollover.
VA(0x005ed9e0, 0x3e2)
DC_ADDRESS(0x18bc64, 0x284)
MAC_ADDRESS(0x1f941c, 0x30c)  // anchor-vtable 0x643a70 slot 9
int TBuyArtifactWindow::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    switch (msg.m_id) {
    case MESSAGE_WIDGET:
        switch (msg.m_codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case MARKET_DEAL_ID:
                if (g_rightAmount == 0)
                    return MESSAGE_DISPATCH_CONSUME;
                if (g_ratioInverted) {
                    g_currentPlayer->m_resources[g_leftResource] +=
                        g_giveQuantity * g_rightAmount;
                } else {
                    g_currentPlayer->m_resources[g_selectedArtifact] -=
                        g_giveQuantity * g_rightAmount;
                    type_artifact artifact(
                        g_marketArtifacts[g_leftResource]);
                    g_marketHero->giveArtifact(artifact, 1, 1);
                    g_marketArtifacts[g_leftResource] =
                        ARTIFACT_NONE;
                }
                g_leftDenominated = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_SELL_ARTIFACT_ID:
                g_windowManager->m_dialogReturn =
                    msg.m_codeY - MARKET_TAB_TRADE_ID;
                exitFlag = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                g_leftDenominated = 0;
                break;

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_SELECT:
            switch (msg.m_codeY) {
            case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
            case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
            case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
            case MARKET_SELL_GOLD_ID: {
                int source = msg.m_codeY - MARKET_SELL_WOOD_ID;
                if (source == g_selectedArtifact)
                    return MESSAGE_DISPATCH_CONSUME;
                g_selectedArtifact = source;
                if (g_leftResource != -1) {
                    setupNewTrade();
                }
                break;
            }

            case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
            case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
            case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
            case BUY_ARTIFACT_SLOT_6_ID: {
                int destination = msg.m_codeY - BUY_ARTIFACT_SLOT_0_ID;
                if (destination == g_leftResource)
                    return MESSAGE_DISPATCH_CONSUME;
                g_leftResource = destination;
                if (g_selectedArtifact != -1) {
                    setupNewTrade();
                }
                break;
            }

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT: {
            if (msg.m_codeY < BUY_ARTIFACT_SLOT_0_ID
                || msg.m_codeY > BUY_ARTIFACT_SLOT_6_ID)
                return MESSAGE_DISPATCH_CONSUME;
            type_artifact artifact(
                g_marketArtifacts[
                    msg.m_codeY - BUY_ARTIFACT_SLOT_0_ID]);
            g_marketHero->viewArtifact(artifact, 1);
            return MESSAGE_DISPATCH_CONSUME;
        }

        default:
            return MESSAGE_DISPATCH_CONSUME;
        }

        update(true);
        if (exitFlag) {
            msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        g_windowManager->convertToHover(msg);
        if (msg.m_codeY != m_lastHoverId) {
            m_lastHoverId = msg.m_codeY;
            setRolloverText(msg.m_codeY);
        }
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005eddd0, 0x188)
DC_ADDRESS(0x18bee8, 0x124)
MAC_ADDRESS(0x1f9728, 0x1b4)
void TBuyArtifactWindow::setRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(g_text, g_buyArtifactWindowHelp[0].m_text); break;
    case MARKET_TAB_TRADE_ID: strcpy(g_text, g_buyArtifactWindowHelp[1].m_text); break;
    case MARKET_TAB_GIVE_ID: strcpy(g_text, g_buyArtifactWindowHelp[2].m_text); break;
    case MARKET_TAB_SELL_ARTIFACT_ID: strcpy(g_text, g_buyArtifactWindowHelp[3].m_text); break;
    case MARKET_SELL_WOOD_ID: case MARKET_SELL_MERCURY_ID:
    case MARKET_SELL_ORE_ID: case MARKET_SELL_SULFUR_ID:
    case MARKET_SELL_CRYSTAL_ID: case MARKET_SELL_GEMS_ID:
    case MARKET_SELL_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_SELL_WOOD_ID]);
        break;
    case BUY_ARTIFACT_SLOT_0_ID: case BUY_ARTIFACT_SLOT_1_ID:
    case BUY_ARTIFACT_SLOT_2_ID: case BUY_ARTIFACT_SLOT_3_ID:
    case BUY_ARTIFACT_SLOT_4_ID: case BUY_ARTIFACT_SLOT_5_ID:
    case BUY_ARTIFACT_SLOT_6_ID: {
        TArtifact art =
            g_marketArtifacts[codeY - BUY_ARTIFACT_SLOT_0_ID];
        if (art == ARTIFACT_NONE)
            strcpy(g_text, "");
        else
            strcpy(g_text, akArtifactTraits[art].m_name);
        break;
    }
    case MARKET_COMMAND_ID: strcpy(g_text, g_buyArtifactWindowHelp[4].m_text); break;
    default: strcpy(g_text, ""); break;
    }
    message update;
    update.m_extraText = g_text;
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.m_extra);
    drawWindow(false, 0x92, 0x93);
    g_windowManager->updateScreen(m_x + 8, m_y + 0x238, 0x249, 0x12);
}

// E:\gamedcs\tradpost.cpp:2932
// The sell-artifact dialog handler. Subtype 0xc selects the paid-in resource
// (0x1c..0x22), a sellable artifact slot (equipped/backpack, with the inlined
// artifact-ratio compute), or refuses the war-machine/spellbook slots; subtype
// 0xd executes the sale (credit resources, strip the artifact), pages the
// backpack scroll arrows (re-blitting the visible icons), or posts a tab
// command; subtype 0xe right-clicks a slot into its info popup. Hover copies
// the rollover string.

// Mac 0x1f99a4/0x1f99d8 and widget defaults reach the common flag phase;
// mouse movement returns separately at 0x1f9c98. Arrow arms set update before
// setupNewTrade. Two separate viewArtifact source calls remain separate on Mac;
// keep its shared call. Widget-local flags lower both compiler comparisons.
// As in DC 3029..3036, the quick view works inside its slot case (its default
// reaches the flag phase) and each backpack slot is one expression around
// getNumberInBackpack (DC 3034 has no slot/count locals). That caller cb (826)
// leaves the first setupNewTrade's nested budget below computeTradeRatios'
// cb 162, so retail's resource arm calls it while the artifact arm expands it.
// DC 2957..2961 and 2985..2990 nest both select arms under the changed test.
VA(0x005edf60, 0x75f)
DC_ADDRESS(0x18c00c, 0x36c)
MAC_ADDRESS(0x1f98dc, 0x40c)  // anchor-vtable 0x643aac slot 9
int TSellArtifactWindow::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    int exitFlag = 0;
    int updateFlag = 0;
    switch (msg.m_id) {
    case MESSAGE_WIDGET:
        switch (msg.m_codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.m_codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID: {
                int destination = msg.m_codeY - MARKET_BUY_WOOD_ID;
                if (destination != g_leftResource) {
                    g_leftResource = destination;
                    updateFlag = 1;
                    if (g_selectedArtifact != -1)
                        setupNewTrade();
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
                int artifactSlot = msg.m_codeY - MARKET_ARTIFACT_SLOT_00_ID;
                if (artifactSlot != g_selectedArtifact) {
                    g_selectedArtifact = artifactSlot;
                    updateFlag = 1;
                    if (g_leftResource != -1)
                        setupNewTrade();
                }
                break;
            }

            case MARKET_ARTIFACT_SLOT_13_ID: case MARKET_ARTIFACT_SLOT_14_ID:
            case MARKET_ARTIFACT_SLOT_15_ID: case MARKET_ARTIFACT_SLOT_16_ID:
            case MARKET_ARTIFACT_SLOT_17_ID:
                normalDialog(
                    (*g_generalText)[GENERAL_TEXT_ITEM_CANNOT_BE_TRADED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;

            default:
                break;
            }
            break;

        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.m_codeY) {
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
                int artifactSlot = msg.m_codeY - MARKET_ARTIFACT_SLOT_00_ID;
                type_artifact artifact;
                if (artifactSlot < kNumArtifactSlots)
                    artifact = g_marketHero->getArtifact(TArtifactSlot(artifactSlot));
                else
                    artifact = g_marketHero->getBackpack(
                        ((g_backpackStart & 0xff) + artifactSlot - kNumArtifactSlots)
                        % g_marketHero->getNumberInBackpack(true));
                g_marketHero->viewArtifact(artifact, 1);
                break;
            }
            }
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case MARKET_DEAL_ID:
                if (g_rightAmount == 0)
                    break;
                if (g_ratioInverted) {
                    g_currentPlayer->m_resources[g_leftResource] +=
                        g_giveQuantity * g_rightAmount;
                    if (g_selectedArtifact < kNumArtifactSlots)
                        g_marketHero->removeArtifact(g_selectedArtifact);
                    else
                        g_marketHero->removeBackpackArtifact(
                            ((g_backpackStart & 0xff) + g_selectedArtifact - kNumArtifactSlots)
                            % g_marketHero->getNumberInBackpack(true));
                }
                g_leftDenominated = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                updateFlag = 1;
                break;

            case MARKET_ARTIFACT_LEFT_ARROW_ID:
                decrementBackpackStart();
                updateFlag = 1;
                setupNewTrade();
                break;

            case MARKET_ARTIFACT_RIGHT_ARROW_ID:
                incrementBackpackStart();
                updateFlag = 1;
                setupNewTrade();
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
            case MARKET_TAB_BUY_ARTIFACT_ID:
                g_windowManager->m_dialogReturn =
                    msg.m_codeY - MARKET_TAB_TRADE_ID;
                exitFlag = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                g_leftDenominated = 0;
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
        g_windowManager->convertToHover(msg);
        if (msg.m_codeY != m_lastHoverId) {
            m_lastHoverId = msg.m_codeY;
            setRolloverText(msg.m_codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (updateFlag)
        update(true);
    if (exitFlag) {
        msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005ee6c0, 0x1cf)
DC_ADDRESS(0x18c378, 0x144)
MAC_ADDRESS(0x1f9ce8, 0x210)
void TSellArtifactWindow::setRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID: strcpy(g_text, g_sellArtifactWindowHelp[0].m_text); break;
    case MARKET_TAB_TRADE_ID: strcpy(g_text, g_sellArtifactWindowHelp[1].m_text); break;
    case MARKET_TAB_GIVE_ID: strcpy(g_text, g_sellArtifactWindowHelp[2].m_text); break;
    case MARKET_TAB_BUY_ARTIFACT_ID: strcpy(g_text, g_sellArtifactWindowHelp[3].m_text); break;
    case MARKET_COMMAND_ID: strcpy(g_text, g_sellArtifactWindowHelp[4].m_text); break;
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_BUY_WOOD_ID]);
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
            artifact = g_marketHero->getArtifact(TArtifactSlot(slot));
        } else {
            long backpackIndex = ((g_backpackStart & 0xff) + slot - kNumArtifactSlots)
                                 % g_marketHero->getNumberInBackpack(true);
            artifact = g_marketHero->getBackpack(backpackIndex);
        }
        strcpy(g_text, akArtifactTraits[artifact.m_artifactId].m_name);
        break;
    }
    default: strcpy(g_text, ""); break;
    }
    message update;
    update.m_extraText = g_text;
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.m_extra);
    drawWindow(false, 0x92, 0x93);
    g_windowManager->updateScreen(m_x + 8, m_y + 0x238, 0x249, 0x12);
}

// E:\gamedcs\tradpost.cpp:3189
// The sell-creature dialog handler. Subtype 0xc picks the buy-side resource or
// an army slot (each re-selection re-runs ComputeTradeRatios); subtype 0xd runs
// the sell/max panels and the two tab-command buttons; subtype 0xe right-clicks
// an army slot into ViewArmy. Hover copies the rollover string.
VA(0x005ee890, 0x33f)
DC_ADDRESS(0x18c4bc, 0x2f4)
MAC_ADDRESS(0x1f9ef8, 0x368)  // anchor-vtable 0x643ae8 slot 9
int TSellCreatureWindow::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    int switchWindow = 0;
    switch (msg.m_id) {
    case MESSAGE_WIDGET:
        switch (msg.m_codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.m_codeY >= MARKET_CREATURE_SLOT_0_ID
                && msg.m_codeY <= MARKET_CREATURE_SLOT_6_ID) {
                g_game->viewArmy(
                    g_marketHero->m_army,
                    msg.m_codeY - MARKET_CREATURE_SLOT_0_ID,
                    g_marketHero, NULL, 0x77, 0x14, false, true);
                return MESSAGE_DISPATCH_CONSUME;
            }
            return MESSAGE_DISPATCH_CONSUME;

        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case MARKET_DEAL_ID:
                if (g_rightAmount == 0)
                    return MESSAGE_DISPATCH_CONSUME;
                if (g_ratioInverted) {
                    g_currentPlayer->m_resources[g_leftResource] +=
                        g_giveQuantity * g_rightAmount;
                    g_marketHero->m_army.m_numTroops[g_selectedArtifact] -=
                        g_rightAmount;
                } else {
                    g_marketHero->m_army.m_numTroops[g_selectedArtifact] -=
                        g_giveQuantity * g_rightAmount;
                    g_currentPlayer->m_resources[g_leftResource] +=
                        g_rightAmount;
                }
                if (g_marketHero->m_army.m_numTroops[g_selectedArtifact] == 0)
                    g_marketHero->m_army.m_armies[g_selectedArtifact] =
                        CREATURE_NONE;
                g_leftDenominated = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                break;

            case MARKET_MAX_ID:
                g_rightAmount = g_maxTradeUnits;
                m_creatureSlider->setState(g_rightAmount);
                break;

            case MARKET_TAB_TRADE_ID:
            case MARKET_TAB_GIVE_ID:
                g_windowManager->m_dialogReturn =
                    msg.m_codeY - MARKET_TAB_TRADE_ID;
                switchWindow = 1;
                g_leftResource = -1;
                g_selectedArtifact = -1;
                g_leftDenominated = 0;
                break;

            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case widget::WIDGET_SELECT:
            switch (msg.m_codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID: {
                int destination = msg.m_codeY - MARKET_BUY_WOOD_ID;
                if (destination == g_leftResource)
                    return MESSAGE_DISPATCH_CONSUME;
                g_leftResource = destination;
                if (g_selectedArtifact != -1) {
                    setupNewTrade();
                }
                break;
            }

            case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
            case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
            case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
            case MARKET_CREATURE_SLOT_6_ID: {
                int creatureSlot =
                    msg.m_codeY - MARKET_CREATURE_SLOT_0_ID;
                if (creatureSlot == g_selectedArtifact)
                    return MESSAGE_DISPATCH_CONSUME;
                g_selectedArtifact = creatureSlot;
                if (g_leftResource != -1) {
                    setupNewTrade();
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

        update(true);
        if (switchWindow) {
            msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        g_windowManager->convertToHover(msg);
        if (msg.m_codeY != m_lastHoverId) {
            m_lastHoverId = msg.m_codeY;
            setRolloverText(msg.m_codeY);
        }
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005eebd0, 0x1a1)
DC_ADDRESS(0x18c7b0, 0x134)
MAC_ADDRESS(0x1fa260, 0x1bc)
void TSellCreatureWindow::setRolloverText(int codeY)
{
    switch (codeY) {
    case MARKET_DEAL_ID:
        strcpy(g_text, g_sellCreatureWindowHelp[0].m_text);
        break;
    case MARKET_MAX_ID:
        strcpy(g_text, g_sellCreatureWindowHelp[1].m_text);
        break;
    case MARKET_TAB_TRADE_ID:
        strcpy(g_text, g_sellCreatureWindowHelp[2].m_text);
        break;
    case MARKET_TAB_GIVE_ID:
        strcpy(g_text, g_sellCreatureWindowHelp[3].m_text);
        break;
    case MARKET_COMMAND_ID:
        strcpy(g_text, g_sellCreatureWindowHelp[4].m_text);
        break;
    case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
    case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
    case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
    case MARKET_BUY_GOLD_ID:
        strcpy(g_text, g_resourceNames[codeY - MARKET_BUY_WOOD_ID]);
        break;
    case MARKET_CREATURE_SLOT_0_ID: case MARKET_CREATURE_SLOT_1_ID:
    case MARKET_CREATURE_SLOT_2_ID: case MARKET_CREATURE_SLOT_3_ID:
    case MARKET_CREATURE_SLOT_4_ID: case MARKET_CREATURE_SLOT_5_ID:
    case MARKET_CREATURE_SLOT_6_ID: {
        int creatureType =
            g_marketHero->m_army.m_armies[codeY - MARKET_CREATURE_SLOT_0_ID];
        sprintf(g_text, getArmyName(creatureType, 2));
        break;
    }
    default:
        strcpy(g_text, "");
        break;
    }
    message update;
    update.m_extraText = g_text;
    broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     update.m_extra);
    drawWindow(false, 0x92, 0x93);
    g_windowManager->updateScreen(m_x + 8, m_y + 0x238, 0x249, 0x12);
}
