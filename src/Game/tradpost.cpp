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

// The shared body all six market entry points tail into once they have
// seeded the static market state. The Dreamcast roster has it `static`;
// retail keeps it out of line because six call sites reach it.
static void DoMarket();

// Each slider callback stores its selected number of trades before
// refreshing the corresponding dialog. DoMarket owns the dialog pointers.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaab0) static int g_selectedUnits;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaab4) static TTradeResourceWindow* g_resourceMarketDialog;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa8c) static TGiveResourceWindow* g_giveResourcesDialog;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaabc) static TSellCreatureWindow* g_freelancersDialog;

// The three slider callbacks precede the dialogs, as in Dreamcast
// (0x181a34, 0x181a50, 0x181a6c before the first constructor at 0x181a88)
// and Mac. VC6 defers each file-static body until its constructor takes
// its address, so retail links each one between that constructor and
// the dialog's ??_G (0x5e1600, 0x5e3670, 0x5e9c60).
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
OD_ADDRESS(0x7004c0, 0x1f66)
DC_LOC(93, 91)
TTradeResourceWindow::TTradeResourceWindow(int x2, int y2)
    : CAdvPopup(x2, y2, 601, 593,
                SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(144);

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        DATA_COMPGEN(0x0068c53c, tradeResourcesBackground, "TPMrkReS.pcx"),
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 20,
        DATA_COMPGEN(0x0068c500, marketButton4Sprite, "TPMrkBu4.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        TradeResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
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

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        DATA_COMPGEN(0x0068c56c, giveResourcesBackground, "TPMrkPtS.pcx"),
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(33, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 451, 58, 64, 13,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 517, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new iconWidget(333, 84, 58, 64, 49,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 84, 58, 64, 50,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(499, 84, 58, 64, 51,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(333, 202, 58, 64, 52,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 202, 58, 64, 53,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(499, 202, 58, 64, 54,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(416, 320, 58, 64, 55,
        DATA_COMPGEN(0x006601fc, playerCrestSprite, "crest58.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 151, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 269, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 387, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(326, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(409, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(492, 81, 72, 91,
        GIVE_RECIPIENT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(326, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(409, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(492, 199, 72, 91,
        GIVE_RECIPIENT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(409, 317, 72, 91,
        GIVE_RECIPIENT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c54c, giveCellSprite, "TPMrkSe2.pcx"), 0x800));

    m_resourceSlider = new slider(231, 490, 137, 16, 6, 11,
        GiveResourceSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_resourceSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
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

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        DATA_COMPGEN(0x0068c58c, buyArtifactBackground, "TPMrkAbS.pcx"),
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(141, 457, 32, 32, 3,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 448, 44, 44, 8,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 140, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(268, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 451, 64, 32, 19,
        DATA_COMPGEN(0x0068c57c, marketButton3Sprite, "TPMrkBu3.def"),
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(58, 190, 32, 32, 21,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 190, 32, 32, 22,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 190, 32, 32, 23,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(58, 269, 32, 32, 24,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 269, 32, 32, 25,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(223, 269, 32, 32, 26,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(141, 348, 32, 32, 27,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(37, 180, 74, 70, MARKET_SELL_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 180, 74, 70,
        MARKET_SELL_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 180, 74, 70, MARKET_SELL_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(37, 259, 74, 70, MARKET_SELL_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 259, 74, 70,
        MARKET_SELL_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(203, 259, 74, 70, MARKET_SELL_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(120, 338, 74, 70, MARKET_SELL_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new iconWidget(341, 182, 44, 44, 56,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 182, 44, 44, 57,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(506, 182, 44, 44, 58,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(341, 261, 44, 44, 59,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 261, 44, 44, 60,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(506, 261, 44, 44, 61,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(424, 340, 44, 44, 62,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70,
        BUY_ARTIFACT_SLOT_0_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        BUY_ARTIFACT_SLOT_1_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70,
        BUY_ARTIFACT_SLOT_2_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70,
        BUY_ARTIFACT_SLOT_3_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        BUY_ARTIFACT_SLOT_4_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70,
        BUY_ARTIFACT_SLOT_5_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70,
        BUY_ARTIFACT_SLOT_6_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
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

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        DATA_COMPGEN(0x0068c5ac, sellArtifactBackground, "TPMrkAsS.pcx"),
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 50, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(429, 480, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(135, 469, 44, 44, 9,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 519, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 520, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 48, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(268, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 471, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 471, 64, 32, 18,
        DATA_COMPGEN(0x0068c510, marketButton2Sprite, "TPMrkBu2.def"),
        0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new iconWidget(148, 76, 44, 44, 84,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(207, 288, 44, 44, 85,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(148, 126, 44, 44, 86,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(22, 115, 44, 44, 87,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(201, 230, 44, 44, 88,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(148, 177, 44, 44, 89,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(70, 115, 44, 44, 90,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 230, 44, 44, 91,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(154, 341, 44, 44, 92,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(22, 189, 44, 44, 93,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(38, 239, 44, 44, 94,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(54, 290, 44, 44, 95,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(70, 341, 44, 44, 96,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(203, 76, 44, 44, 97,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 76, 44, 44, 98,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 122, 44, 44, 99,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 168, 44, 44, 100,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(249, 357, 44, 44, 101,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(42, 411, 44, 44, 102,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(88, 411, 44, 44, 103,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(134, 411, 44, 44, 104,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(180, 411, 44, 44, 105,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(226, 411, 44, 44, 106,
        DATA_COMPGEN(0x00660214, artifactIconSprite, "artifact.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new button(18, 410, 22, 46,
        MARKET_ARTIFACT_LEFT_ARROW_ID,
        DATA_COMPGEN(0x00679d48, heroScreenLeftArrowSprite, "hsbtns3.def"),
        0, 1, false, 75, 2));
    Widgets.push_back(new button(271, 410, 22, 46,
        MARKET_ARTIFACT_RIGHT_ARROW_ID,
        DATA_COMPGEN(0x00679d3c, heroScreenRightArrowSprite, "hsbtns5.def"),
        0, 1, false, 77, 2));

    Widgets.push_back(new bitmapBorder(146, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_00_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(205, 286, 48, 48,
        MARKET_ARTIFACT_SLOT_01_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(146, 124, 48, 48,
        MARKET_ARTIFACT_SLOT_02_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(20, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_03_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(199, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_04_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(146, 175, 48, 48,
        MARKET_ARTIFACT_SLOT_05_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(68, 113, 48, 48,
        MARKET_ARTIFACT_SLOT_06_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(247, 228, 48, 48,
        MARKET_ARTIFACT_SLOT_07_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(152, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_08_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(20, 187, 48, 48,
        MARKET_ARTIFACT_SLOT_09_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(36, 237, 48, 48,
        MARKET_ARTIFACT_SLOT_10_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(52, 288, 48, 48,
        MARKET_ARTIFACT_SLOT_11_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(68, 339, 48, 48,
        MARKET_ARTIFACT_SLOT_12_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(201, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_13_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(247, 74, 48, 48,
        MARKET_ARTIFACT_SLOT_14_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(247, 120, 48, 48,
        MARKET_ARTIFACT_SLOT_15_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(247, 166, 48, 48,
        MARKET_ARTIFACT_SLOT_16_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(247, 355, 48, 48,
        MARKET_ARTIFACT_SLOT_17_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(40, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_18_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(86, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_19_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(132, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_20_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(178, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_21_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(224, 409, 48, 48,
        MARKET_ARTIFACT_SLOT_22_ID,
        DATA_COMPGEN(0x0068c59c, artifactCellSprite, "TPMrkSe3.pcx"), 0x800));

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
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

    Widgets.push_back(new bitmapBorder(0, 0, width, height, 0,
        DATA_COMPGEN(0x0068c5cc, sellCreatureBackground, "TPMrkCrS.pcx"),
        0x800));
    Widgets.push_back(new textWidget(0, 15, width, 30, NULL,
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, 1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(319, 47, 250, 77, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 2,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(429, 457, 32, 32, 11,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 450, 58, 64, 10,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(124, 518, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 4, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 497, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 12, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(28, 93, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 14, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(317, 139, 257, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 15, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(306, 520, 64, 32, 5,
        DATA_COMPGEN(0x0068c530, marketDealButtonSprite, "TPMrkB.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(515, 451, 64, 32, 16,
        DATA_COMPGEN(0x0068c55c, marketButton5Sprite, "TPMrkBu5.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(18, 521, 64, 32, 17,
        DATA_COMPGEN(0x0068c520, marketButton1Sprite, "TPMrkBu1.def"),
        0, 1, false, 0, 2));
    Widgets.push_back(new button(228, 520, 64, 32, 7,
        DATA_COMPGEN(0x0068c4f0, marketButton6Sprite, "TPMrkBu6.def"),
        0, 1, false, 0, 2));

    Widgets.push_back(new textWidget(41, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 35, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 36, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 37, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(41, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 38, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 39, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(207, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 40, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(124, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 41, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(346, 190, 32, 32, 42,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 190, 32, 32, 43,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 190, 32, 32, 44,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(346, 269, 32, 32, 45,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 269, 32, 32, 46,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        4, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(512, 269, 32, 32, 47,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(429, 348, 32, 32, 48,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(328, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 77, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 78, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 230, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 79, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(328, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 80, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 81, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(494, 309, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 82, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(411, 388, 66, 20, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 83, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(325, 180, 74, 70, MARKET_BUY_WOOD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 180, 74, 70,
        MARKET_BUY_MERCURY_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 180, 74, 70, MARKET_BUY_ORE_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(325, 259, 74, 70, MARKET_BUY_SULFUR_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 259, 74, 70,
        MARKET_BUY_CRYSTAL_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(491, 259, 74, 70, MARKET_BUY_GEMS_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));
    Widgets.push_back(new bitmapBorder(408, 338, 74, 70, MARKET_BUY_GOLD_ID,
        DATA_COMPGEN(0x0068c4e0, marketCellSprite, "TPMrkSe1.pcx"), 0x800));

    Widgets.push_back(new iconWidget(45, 123, 58, 64, 132,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 123, 58, 64, 133,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(211, 123, 58, 64, 134,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(45, 221, 58, 64, 135,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 221, 58, 64, 136,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(211, 221, 58, 64, 137,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(128, 319, 58, 64, 138,
        DATA_COMPGEN(0x006601e0, townCreaturePortraitSprite,
                     "twcrport.def"),
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new bitmapBorder(38, 120, 72, 90, MARKET_CREATURE_SLOT_0_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(121, 120, 72, 90,
        MARKET_CREATURE_SLOT_1_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(204, 120, 72, 90,
        MARKET_CREATURE_SLOT_2_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(38, 218, 72, 90,
        MARKET_CREATURE_SLOT_3_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(121, 218, 72, 90,
        MARKET_CREATURE_SLOT_4_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(204, 218, 72, 90,
        MARKET_CREATURE_SLOT_5_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));
    Widgets.push_back(new bitmapBorder(121, 316, 72, 90,
        MARKET_CREATURE_SLOT_6_ID,
        DATA_COMPGEN(0x0068c5bc, creatureCellSprite, "TPMrkSe4.pcx"),
        0x800));

    m_creatureSlider = new slider(231, 490, 137, 16, 6, 11,
        SellCreatureSlider, slider::BROWN, 0, false);
    Widgets.push_back(m_creatureSlider);

    Widgets.push_back(new bitmapBorder(8, 568, 585, 18, 146,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"), 0x800));
    Widgets.push_back(new textWidget(8, 568, 585, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, 147, font::CENTER_JUSTIFIED, 0, 8));

    button* okButton = new button(515, 520, 64, 32, MARKET_COMMAND_ID,
        DATA_COMPGEN(0x0065f470, okWideButtonSprite, "iOk6432.def"),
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

// --- the market entry points ------------------------------------------
// Six thin setters seed one block of file-static market state and tail into
// DoMarket 0x5ea130. Reading them side by side is what identifies them:
//   0x5e9d20  g_tradePane 2, g_marketSource 0, counts the player's markets
//   0x5e9e60  g_tradePane 4, g_marketSource 3, one pointer argument
//   0x5e9ea0  g_tradePane 4, g_marketSource 0, counts the player's markets
//   0x5e9fe0  g_tradePane 0, g_marketSource 0, counts the player's markets
//   0x5ea0c0  g_tradePane 0, g_marketSource 1, market count forced to 5
//   0x5ea100  g_tradePane 2, g_marketSource 2, market count forced to 5
// The window index runs in the order the five dialog classes are declared -
// 0 trade resources, 1 give resources, 2 buy artifacts, 3 sell artifacts,
// 4 sell creatures - so 0x5ea0c0 is DoTradingPost (resource trade with the
// gift pane, fixed efficiency) and 0x5ea100 is DoBlackMarket (buy
// artifacts, fixed efficiency, and the only entry taking a hero AND an
// artifact list, which is exactly DoBlackMarket's Dreamcast signature).
// Both are also the two rows the Dreamcast source order puts immediately
// before DoMarket.

// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa70) static unsigned char g_tradeBackpackScroll;

// The marketplace artifact list borrows either game::marketArtifacts or a
// TBlackMarket::artifacts array. DC DoBlackMarket's TArtifact* parameter and
// Complete's seven dword slots agree with those recovered producer types.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa74) static TArtifact* g_availableGoods;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa78) static hero* g_dealHero;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa90) static int g_offeredSelection;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa98) static int g_numMarketplaces;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaaa4) static int g_tradePane;
DATA(0x006aaac4) static int g_marketSource;

// The remaining two constructed dialog objects (their trade/give/creature
// siblings and g_selectedUnits are declared ahead of the dialog band above,
// where the slider callbacks reach them).
// Defined with a zero: retail lays it out behind tradpost's walk-ordered
// .bss (docs/vc6/data-layout.md).
DATA(0x006aaae4) static TBuyArtifactWindow* g_buyWindow = NULL;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaac8) static TSellArtifactWindow* g_artMerchantDialog;

// The left selection gives up a resource, equipped artifact, backpack item
// or army slot. The right selection chooses the resource, recipient or
// artifact received. Each successful deal sets the accepted-message flag.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaaac) static int g_dealCompleted;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaacc) static int g_wantedSelection;

// ComputeTradeRatios writes the trade ratio, its denomination and the
// slider limit through iInTradeRatio, bInLeftDenominated and iInMaxUnitsToTrade.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa80) static int g_dealLeftDenom;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa94) static int g_maxDealAmount;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaac0) static int g_priceRatio;

// The window origin DoMarket stamps (0x64, 3) before constructing each dialog
// and passes as the (x2, y2) constructor arguments.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaa9c) static int g_tradeWindowOriginX;
// Name fits retail's .bss order; no native spelling.
DATA(0x006aaaa0) static int g_tradeWindowOriginY;

// Nothing reads this cell: retail keeps one unreferenced dword between the
// Water and Grass masks of tradpost's .bss. Name chosen for its .bss
// bucket; no native spelling.
DATA(0x006aaad8) static int g_marketUnreadFlag;

// Both retail rows start with the zero sentinel before their seven values.
// Windows folds the +1 index into +2-byte addresses; Mac keeps the +2 load.
DATA(0x0068c480) static unsigned short g_marketValues[8] = {
    0, 250, 500, 250, 500, 500, 500, 1
};
DATA(0x0068c490) static unsigned short g_artifactMarketValues[8] = {
    0, 125, 250, 125, 250, 250, 250, 1
};
// The resource-column row Y coordinates the Trade/Give/Buy Updates stamp on
// each value widget (WIDGET_SET_Y). Provisional name.
// Both retail tables contain 230,230,230,309,309,309,388,497; the Mac
// resource-column loop loads them from section 1+0x583e0. Both images
// place g_creatureRowY exactly 32 bytes later, and the eighth word, 497, is
// the Y of the constructors' bottom text widgets (textWidget at y 497).
DATA(0x0068c4a0) static int g_resourceValueWidgetY[8] = {
    230, 230, 230, 309, 309, 309, 388, 497
};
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
// 0x6a54ec aliases gSpecialBuildingNames[6][4], not independent storage.

// The former subtitle cell at 0x6a542c is gSpecialBuildingNames[2][0]:
// 0x6a53d4 + 22*sizeof(char*). Both retail builds use that table entry;
// it is not separately allocated market storage.

// Freelancer-guild captions read quick-view entry 213: Windows
// 0x6a7d40 = 0x6a79ec + 213*sizeof(char*), Mac base +0x354.
// This table cell is not separately allocated market storage.

// Inlined in the retail entry points: count every owned town whose
// Marketplace bit is active, then cap the efficiency index at ten. DC row
// 621 calls GetTown then HasBuilding(14, true).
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
    if (g_numMarketplaces > 10)
        g_numMarketplaces = 10;
}

VA(0x005e9d20, 0x139)
DC_ADDRESS(0x188454, 0xc4)
MAC_ADDRESS(0x1f4ba0, 0x138)
OD_ADDRESS(0x70dcc0, 0xc2)
DC_LOC(629, 17)
void DoArtifactMerchants()
{
    if (gpTownManager->currTown->occupyingHero == -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[gpTownManager->currTown->townType][0]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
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

// The map-object overload. Evidence: its SoD 3.1 incremental jump (slot
// 5131) lies in buckets 3552..3553 and this spelling hashes to 3553.
VA(0x005e9e60, 0x38)
MAC_ADDRESS(0x1f4cd8, 0x50)
OD_ADDRESS(0x70de70, 0x4b)
void DoFreelancersGuild(hero* inHero)
{
    g_availableGoods = gpGame->marketArtifacts;
    g_numMarketplaces = 5;
    g_dealHero = inHero;
    g_tradePane = MARKET_WINDOW_SELL_CREATURE;
    g_marketSource = MARKET_SOURCE_FREELANCER;
    DoMarket();
}

// DC DoFreelancersGuild() reads the displayed town globally. Complete
// passes that town explicitly; the hero overload above is the map-object path.
//
// Evidence: the const town fits the SoD 3.1 jump table.
VA(0x005e9ea0, 0x13b)
DC_ADDRESS(0x188518, 0x126)
MAC_ADDRESS(0x1f4d28, 0x120)
OD_ADDRESS(0x70ded0, 0xb4)
DC_LOC(648, 17)
void DoFreelancersGuild(const town* currentTown)
{
    if (currentTown->occupyingHero == -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_VISITING_HERO_ONLY_FORMAT],
                gSpecialBuildingNames[currentTown->townType][4]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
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
    if (gpTownManager->currTown->occupyingHero == -1)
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
    g_numMarketplaces = 5;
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
    g_numMarketplaces = 5;
    g_tradePane = MARKET_WINDOW_BUY;
    g_marketSource = MARKET_SOURCE_BLACK_MARKET;
    DoMarket();
}

// The shared marketplace modal loop every entry point tails into. It builds
// the dialog g_tradePane selects, seeds the shared trade selection, runs the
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
            msg.codeY = 0;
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
            msg.codeY = 0;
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
            msg.codeY = 0;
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
            msg.codeY = 0;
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
            msg.codeY = 0;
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
    if (i < kNumArtifactSlots) {
        artifact = g_dealHero->get_artifact(TArtifactSlot(i));
    } else {
        long numInBackpack = g_dealHero->get_number_in_backpack(true);
        if (numInBackpack < 6)
            artifact = g_dealHero->get_backpack(i - 18);
        else
            artifact = g_dealHero->get_backpack(
                (i + g_tradeBackpackScroll - 18) % numInBackpack);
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
    if (g_offeredSelection == i)
        msg.codeX = widget::WIDGET_SET_STATUS;
    else
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.codeY = i + MARKET_ARTIFACT_SLOT_00_ID;
    msg.extra = widget::WIDGET_DRAWN;
}

// DC SetWidgetOff also clears widget::focusable after GetWidget (e.g.
// 0x188d00, lines 913-914). Complete removes that field from widget's
// proved layout; its retained Update bodies only contain the broadcasts.
// These are ordinary TU helpers even where VC6 expands their calls.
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
// DC 1174..1177 and 1223..1226 select each codeX with if/else (score-neutral).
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
// The sell arm's gpCurPlayer->resources[i] address sum (99.78%: retail adds
// the row pointer to the hoisted offset and indexes by the player, the other
// association indexed by the row pointer) is settled by the expanded
// ComputeTradeRatios below, not by this body: its /Od SoD 3.1 body keeps the
// right resource's market value in a local of its own, and with that local
// this body is exact. Byte-flat before that: a named amount, const
// reference, player or funds pointer, *(resources + i), an EGameResource
// index, inline getters, post-increment and counter types. External linkage
// for g_priceRatio also gave retail's bytes here (one back-end temporary
// fewer) but cost TSellCreatureWindow::Update; the ratio is a file static.
VA(0x005ea6e0, 0x862)
DC_ADDRESS(0x188fa4, 0x602)
MAC_ADDRESS(0x1f5ad8, 0x900)  // ordermap clean run + arity ret 4
OD_ADDRESS(0x70f020, 0x803)
DC_LOC(995, 243)
void TTradeResourceWindow::Update(bool bUpdate)
{
    // Declarations in the /Od SoD 3.1 body's order (0x70f020): msg, the two
    // loop counters, an int zeroed here and never read (name inferred), the
    // three GetTradeRatio results; in the offer arm rightQty, iLeftQty,
    // wordRight, wordLeft, the two words chosen by if / else.
    message msg;
    int side;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x70f020, unconfirmed in
    // Complete): iTradeQty.
    int iTradeQty = 0;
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

    if (g_offeredSelection != -1 && g_wantedSelection != -1 &&
        g_offeredSelection != g_wantedSelection) {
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

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        (gpTownManager->currTown->townType != eTownTower &&
         gpTownManager->currTown->townType != eTownDungeon) ||
        !gpTownManager->currTown->HasBuilding(SPECIAL_BUILDING_ID, false)) {
        SetWidgetOff(MARKET_TAB_BUY_ARTIFACT_ID);
    } else {
        SetWidgetOn(MARKET_TAB_BUY_ARTIFACT_ID);
    }

    if (g_marketSource == MARKET_SOURCE_TRADING_POST || g_dealHero == NULL ||
        g_marketSource == MARKET_SOURCE_FREELANCER ||
        gpTownManager->currTown->townType != eTownStronghold ||
        !gpTownManager->currTown->HasBuilding(EXTRA_0_ID, false)) {
        SetWidgetOff(MARKET_TAB_SELL_CREATURE_ID);
    } else {
        SetWidgetOn(MARKET_TAB_SELL_CREATURE_ID);
    }

    for (side = 0; side < 2; ++side) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1 &&
            g_offeredSelection != g_wantedSelection) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = 3;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 0xb;
                msg.extra = g_wantedSelection;
                BroadcastMessage(msg);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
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
        DrawWindow(true, 0xffff0001, 0xffff);
}

VA(0x005eaf50, 0x744)
DC_ADDRESS(0x1895a8, 0x504)
MAC_ADDRESS(0x1f63d8, 0x794)
OD_ADDRESS(0x70fa30, 0x6d9)
DC_LOC(1240, 224)
void TGiveResourceWindow::Update(bool bUpdate)
{
    // Declarations in the /Od SoD 3.1 body's order (0x70fa30), as in
    // TTradeResourceWindow::Update: msg, the two loop counters, an int zeroed
    // here and never read, and in the offer arm the two quantities, which
    // this dialog computes and never prints.
    message msg;
    int side;
    int row;
    // Dead in retail (never read; SoD 3.1 /Od 0x70fa30, unconfirmed in
    // Complete): iTradeQty.
    int iTradeQty = 0;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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

    msg.codeY = 14;
    sprintf(gText, (*GameText)[GENERAL_TEXT_KINGDOM_RESOURCES]);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_PLAYERS]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 15;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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
                msg.codeY = 3;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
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
                msg.codeY = 13;
                BroadcastMessage(msg);
                strcpy(gText,
                       gColors[
                           m_slotPlayerColor[g_wantedSelection]]);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 12;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        // Side 0 walks resources, side 1 the recipient slots (up to seven
        // other players, the same bound).
        for (row = 0; row < NUM_RESOURCES; ++row) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = row + 21;
                msg.extra = 6;
                BroadcastMessage(msg);
                msg.codeY = MARKET_SELL_WOOD_ID + row;
                BroadcastMessage(msg);
                msg.codeY = row + 35;
                BroadcastMessage(msg);

                msg.extra = reinterpret_cast<int>(gText);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + 35;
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
                    msg.codeY = row + 77;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = 6;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = row + 49;
                    msg.extra = m_slotPlayerColor[row];
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = 6;
                    BroadcastMessage(msg);
                } else {
                    msg.codeX = widget::WIDGET_CLEAR_STATUS;
                    msg.codeY = row + 77;
                    msg.extra = 6;
                    BroadcastMessage(msg);
                    msg.codeY = row + 49;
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

// Refreshes the buy-artifact dialog: the exchange-rate/idle title, the market
// subtitle, the panel enable-dim state, and a two-column loop over the paying
// resources and the artifact-for-sale slots (icon, per-artifact price via the
// inlined ratio math, selection highlight). The final repaint is bUpdate-gated.
// The two quantities are chosen first, then one of two singular/plural
// lookups; the two idle titles are separate sprintf calls; the resource
// message fields come before formatting its count; the common icon command
// precedes the column split, and its second-column assignment is repeated.
VA(0x005eb6a0, 0x7d9)
DC_ADDRESS(0x189aac, 0x580)
MAC_ADDRESS(0x1f6b6c, 0x774)  // ordermap clean run + arity ret 4
DC_LOC(1466, 248)
void TBuyArtifactWindow::Update(bool bUpdate)
{
    // Declarations in the /Od SoD 3.1 body's order (0x7102c0), as in
    // TTradeResourceWindow::Update: msg, the two loop counters, an int zeroed
    // here and never read, the three ComputeTradeRatios results; in the offer
    // arm the two quantities and the unit word.
    message msg;
    int col;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x7102c0, unconfirmed in
    // Complete): iTradeQty.
    int iTradeQty = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_ARTIFACT_FOR_RESOURCE_FORMAT],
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

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
        if (g_selectedUnits != 0) {
            SetWidgetOn(MARKET_DEAL_ID);
        } else {
            SetWidgetDisabled(MARKET_DEAL_ID);
        }
        SetWidgetOn(4);
        SetWidgetOn(3);
        SetWidgetOn(8);
        SetWidgetOn(0xc);
    } else {
        SetWidgetDisabled(MARKET_DEAL_ID);
        SetWidgetOff(4);
        SetWidgetOff(8);
        SetWidgetOff(0xc);
        SetWidgetOff(3);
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
                msg.codeY = 3;
                msg.extra = g_offeredSelection;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 8;
                msg.extra = g_availableGoods[g_wantedSelection];
                BroadcastMessage(msg);
                sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                        g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            // Both columns share the quantity-text broadcast.
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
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
                    msg.codeY = 0x38 + i;
                    BroadcastMessage(msg);
                    msg.codeY = 0x4d + i;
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
                    msg.codeY = 0x4d + i;
                    msg.extra = reinterpret_cast<int>(gText);
                    BroadcastMessage(msg);
                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = 0x38 + i;
                    msg.extra = g_availableGoods[i];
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
    // Declarations in the /Od SoD 3.1 body's order (0x710b80), as in
    // TTradeResourceWindow::Update: msg, the two loop counters, an int zeroed
    // here and never read, the three ComputeTradeRatios results; in the offer
    // arm the two quantities, the artifact and the unit word.
    message msg;
    int i2;
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x710b80, unconfirmed in
    // Complete): iTradeQty.
    int iTradeQty = 0;
    int iTempTradeRatio;
    int bTempLeftDenominated;
    int iTempMaxUnitsToTrade;
    msg.id = MESSAGE_WIDGET;

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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
        if (g_offeredSelection < kNumArtifactSlots) {
            art = g_dealHero->get_artifact(TArtifactSlot(g_offeredSelection)).type;
        } else {
            art = g_dealHero->get_backpack(
                (g_offeredSelection + g_tradeBackpackScroll - kNumArtifactSlots)
                % g_dealHero->get_number_in_backpack(true)).type;
        }
        if (iRightQty > 1)
            word = (*GameText)[GENERAL_TEXT_UNITS];
        else
            word = (*GameText)[GENERAL_TEXT_UNIT];
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_RESOURCE_FOR_ARTIFACT_FORMAT],
                iRightQty, word,
                gResourceNames[g_wantedSelection], akArtifactTraits[art].m_name);
    } else if (g_dealCompleted) {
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
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_ARTIFACTS_FORMAT], g_dealHero->name);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 0xf;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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

    if (g_dealHero->get_number_in_backpack(true) < 6) {
        SetWidgetDisabled(MARKET_ARTIFACT_LEFT_ARROW_ID);
        SetWidgetDisabled(MARKET_ARTIFACT_RIGHT_ARROW_ID);
    }

    for (i2 = 0; i2 < 2; ++i2) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (i2 == 0) {
                msg.codeY = 9;
                if (g_offeredSelection < kNumArtifactSlots) {
                    msg.extra = g_dealHero->get_artifact(TArtifactSlot(
                        g_offeredSelection)).type;
                } else {
                    msg.extra = g_dealHero->get_backpack(
                        (g_offeredSelection + g_tradeBackpackScroll - kNumArtifactSlots)
                        % g_dealHero->get_number_in_backpack(true)).type;
                }
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
                msg.extra = reinterpret_cast<int>(gText);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_selectedUnits);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
            } else {
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = 0xb;
                msg.extra = g_wantedSelection;
                BroadcastMessage(msg);
                if (g_dealLeftDenom)
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                            g_selectedUnits * g_priceRatio);
                else
                    sprintf(gText, DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), g_selectedUnits);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 0xc;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (i2 == 1) {
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = i + 0x2a;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + i;
                BroadcastMessage(msg);
                msg.codeY = i + 0x4d;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = i + 0x4d;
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
        if (i2 == 0) {
            for (i = 0; i < 0x17; ++i) {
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
OD_ADDRESS(0x711340, 0x770)
DC_LOC(1920, 235)
void TSellCreatureWindow::Update(bool bUpdate)
{
    // Declarations in the /Od SoD 3.1 body's order (0x711340), as in
    // TTradeResourceWindow::Update: msg, the two loop counters, an int zeroed
    // here and never read, the three ComputeTradeRatios results; in the offer
    // arm the two quantities.
    message msg;
    int side;
    int row;
    // Dead in retail (never read; SoD 3.1 /Od 0x711340, unconfirmed in
    // Complete): iTradeQty.
    int iTradeQty = 0;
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
        sprintf(gText, (*GameText)[GENERAL_TEXT_TRADE_CREATURE_FOR_RESOURCE_FORMAT], iLeftQty,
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
    msg.codeY = 2;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    strcpy(gText, gSpecialBuildingNames[6][4]);
    msg.codeY = 1;
    BroadcastMessage(msg);

    msg.codeY = 14;
    sprintf(gText, (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT], g_dealHero->name);
    BroadcastMessage(msg);

    strcpy(gText, (*GameText)[GENERAL_TEXT_TRADE_AVAILABLE]);
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = 15;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (g_offeredSelection != -1 && g_wantedSelection != -1) {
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

    for (side = 0; side < 2; ++side) {
        if (g_offeredSelection != -1 && g_wantedSelection != -1) {
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            if (side == 0) {
                msg.codeY = 10;
                msg.extra = g_dealHero->heroArmy.armies[g_offeredSelection] + 2;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = 4;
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
                msg.codeY = 11;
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
                msg.codeY = 12;
                msg.extra = reinterpret_cast<int>(gText);
            }
            BroadcastMessage(msg);
        }

        // Seven rows per pane: the hero's army slots on the creature side
        // (side 0) and the resources on the other; the bound is the resource
        // count, equal to armyGroup::ARMY_GROUP_SLOT_COUNT.
        for (row = 0; row < NUM_RESOURCES; ++row) {
            if (side == 0) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = MARKET_CREATURE_SLOT_0_ID + row;
                msg.extra = 6;
                BroadcastMessage(msg);

                if (g_dealHero->heroArmy.numTroops[row] == 0) {
                    msg.codeY = row + 132;
                    BroadcastMessage(msg);
                    msg.codeY = row + 35;
                } else {
                    msg.codeX = widget::WIDGET_SET_STATUS;
                    msg.extra = widget::WIDGET_ACTIVE;
                    BroadcastMessage(msg);

                    msg.codeY = row + 132;
                    msg.extra = 6;
                    BroadcastMessage(msg);

                    msg.codeY = row + 35;
                    BroadcastMessage(msg);

                    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                    msg.codeY = row + 132;
                    msg.extra = g_dealHero->heroArmy.armies[row] + 2;
                    BroadcastMessage(msg);

                    sprintf(gText,
                            DATA_COMPGEN(0x00660a1c, decimalFormat,
                                         "%d"),
                            g_dealHero->heroArmy.numTroops[row]);
                    msg.codeX = widget::WIDGET_SET_TEXT;
                    msg.codeY = row + 35;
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
                msg.codeY = row + 42;
                msg.extra = 6;
                BroadcastMessage(msg);
                msg.codeY = MARKET_BUY_WOOD_ID + row;
                BroadcastMessage(msg);
                msg.codeY = row + 77;
                BroadcastMessage(msg);

                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = row + 77;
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

// Every DC tradpost.obj caller indexes the ushort table itself; the trade
// ratio bodies below read g_marketValues directly, as that source did.
VA(0x005ecd10, 0x0B)
DC_ADDRESS(0x18ab8c, 0xe)
MAC_ADDRESS(0x1f8144, 0x14)
OD_ADDRESS(0x711c90, 0x1f)
DC_LOC(2160, 2)
long get_market_value(EGameResource resource)
{
    return g_marketValues[resource + 1];
}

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

// bInLeftDenominated, iInMaxUnitsToTrade. DC 2184..2197 proves both
// rounded ratios and the resource-limited maximum. Complete expands this
// ordinary helper in Update; the discarded maximum then disappears.
// The /Od SoD 3.1 body (0x711d70) stores the right resource's market value
// to a frame slot between leftValue and ratio (fild, fst, fdiv), so it is a
// local of its own (name inferred). Optimized code never stores it, but
// with it TTradeResourceWindow::Update is exact (99.78% -> 100%). The
// sell-creature helper's /Od body (0x7120e0) has the same local, and the
// sell-artifact one (0x711fd0) declares its three floats ahead of artifact.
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

// Both DC and Complete use 0.5.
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

// DC gives the market value its own row (2240, with the __utos conversion)
// before the division row 2241. The artifact reads and the clamp have one
// scope per body (a braced body has two), so they stay unbraced.
// Dreamcast's inLeftResource names the sold equipment or backpack position
// here, and inRightResource the resource asked for.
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
    if (inLeftResource < kNumArtifactSlots)
        artifact = g_dealHero->get_artifact(TArtifactSlot(inLeftResource));
    else
        // Retail bug: the backpack index ignores g_tradeBackpackScroll, which
        // update, WindowHandler's sale and update_sell_artifact_widget apply,
        // so a scrolled backpack is priced from the unscrolled row.
        artifact = g_dealHero->get_backpack(inLeftResource - kNumArtifactSlots);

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

// The left column is the hero's army; the exchange is the resource's market
// value over the creature's gold cost scaled by efficiency. When each creature
// buys at least one unit of the resource the ratio is left-denominated; below
// that it inverts to units-per-resource. The tradeable count is the stack size
// (less one when it is the hero's only army) divided by the ratio.
// Dreamcast's inLeftResource names the sold army slot here.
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
    // DC 2268 and 2274 store bInLeftDenominated in the zero and nonzero
    // inverted-ratio arms separately.
}

// The four private helpers below survive only as inlined bodies in the retail
// x86 WindowHandler. Dreamcast names and xrefs prove their source boundaries;
// their placement here restores the original source order after both surviving
// ComputeTradeRatios definitions.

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

// The shared message constructor owns the zero fields.
// DC names the local `msg`, tests the loop at 2334 and increments on its own
// body line 2339: a while loop over a counter that is zero before the
// backpack count is read (DC 0x18b424, retail 0x5ee17a ahead of the call).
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
    while (k < 5 && k < numInBackpack) {
        msg.codeY = k + 0x66;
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
    if (numInBackpack > 5) {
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
    if (numInBackpack > 5) {
        g_tradeBackpackScroll = static_cast<unsigned char>(
            (g_tradeBackpackScroll + numInBackpack - 1) % numInBackpack);
        UpdateMarketBackpack();
    }
}

// The resource-trade dialog handler. Widget subtype 0xd carries the two trade
// panels (execute the pending trade, jump the slider to max) and the tab
// buttons that hand the next pane back to DoMarket; subtype 0xc carries the
// sell/buy resource buttons, each re-selecting a side and recomputing the
// exchange ratio through the inlined ComputeTradeRatios. Hover events copy the
// rollover string.
VA(0x005ecfe0, 0x3ba)
DC_ADDRESS(0x18b540, 0x284)
MAC_ADDRESS(0x1f8ae4, 0x2c8)  // anchor-vtable 0x6439f8 slot 9
DC_LOC(2368, 133)
int TTradeResourceWindow::WindowHandler(message& msg)
{
    int r = CAdvPopup::WindowHandler(msg);
    if (r != 0)
        return r;

    int exit = 0;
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
                exit = 1;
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
    if (exit) {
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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     reinterpret_cast<int>(gText));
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
VA(0x005ed550, 0x2f1)
DC_ADDRESS(0x18b8d4, 0x26c)
MAC_ADDRESS(0x1f8f50, 0x314)  // anchor-vtable 0x643a34 slot 9
DC_LOC(2566, 116)
int TGiveResourceWindow::WindowHandler(message& msg)
{
    int r = CAdvPopup::WindowHandler(msg);
    if (r != 0)
        return r;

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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The buy-artifact dialog handler. Subtype 0xc picks the paying resource or an
// artifact-for-sale slot (each re-selection re-runs the inlined artifact-price
// ComputeTradeRatios); subtype 0xd commits the purchase (spend resources, give
// the artifact, empty the slot) or the two tab-command panels; subtype 0xe
// right-clicks an artifact slot into its info popup. Hover copies the rollover.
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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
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
// SetupNewTrade. Two separate ViewArtifact source calls remain separate on Mac;
// keep its shared call. Widget-local flags lower both compiler comparisons.
// As in DC 3029..3036, the quick view works inside its slot case (its default
// reaches the flag phase) and each backpack slot is one expression around
// get_number_in_backpack (DC 3034 has no slot/count locals). That caller cb (826)
// leaves the first SetupNewTrade's nested budget below ComputeTradeRatios'
// cb 162, so retail's resource arm calls it while the artifact arm expands it.
// DC 2957..2961 and 2985..2990 nest both select arms under the changed test.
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
    int dest;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MARKET_BUY_WOOD_ID: case MARKET_BUY_MERCURY_ID:
            case MARKET_BUY_ORE_ID: case MARKET_BUY_SULFUR_ID:
            case MARKET_BUY_CRYSTAL_ID: case MARKET_BUY_GEMS_ID:
            case MARKET_BUY_GOLD_ID:
                dest = msg.codeY - MARKET_BUY_WOOD_ID;
                if (dest != g_wantedSelection) {
                    g_wantedSelection = dest;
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
                dest = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                if (dest != g_offeredSelection) {
                    g_offeredSelection = dest;
                    updateFlag = 1;
                    if (g_wantedSelection != -1)
                        SetupNewTrade();
                }
                break;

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
                dest = msg.codeY - MARKET_ARTIFACT_SLOT_00_ID;
                type_artifact artifact;
                if (dest < kNumArtifactSlots)
                    artifact = g_dealHero->get_artifact(TArtifactSlot(dest));
                else
                    artifact = g_dealHero->get_backpack(
                        (dest + g_tradeBackpackScroll - kNumArtifactSlots)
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
                    if (g_offeredSelection < kNumArtifactSlots)
                        g_dealHero->remove_artifact(TArtifactSlot(g_offeredSelection));
                    else
                        g_dealHero->remove_backpack_artifact(
                            (g_tradeBackpackScroll + g_offeredSelection - kNumArtifactSlots)
                            % g_dealHero->get_number_in_backpack(true));
                }
                g_dealCompleted = 1;
                g_offeredSelection = g_wantedSelection = -1;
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
        if (slot < kNumArtifactSlots)
            artifact = g_dealHero->get_artifact(TArtifactSlot(slot));
        else
            artifact = g_dealHero->get_backpack(
                (slot + g_tradeBackpackScroll - kNumArtifactSlots)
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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}

// The sell-creature dialog handler. Subtype 0xc picks the buy-side resource or
// an army slot (each re-selection re-runs ComputeTradeRatios); subtype 0xd runs
// the sell/max panels and the two tab-command buttons; subtype 0xe right-clicks
// an army slot into ViewArmy. Hover copies the rollover string.
VA(0x005ee890, 0x33f)
DC_ADDRESS(0x18c4bc, 0x2f4)
MAC_ADDRESS(0x1f9ef8, 0x368)  // anchor-vtable 0x643ae8 slot 9
DC_LOC(3189, 129)
int TSellCreatureWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int switchWindow = 0;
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
                switchWindow = 1;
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
    if (switchWindow) {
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
        sprintf(gText, GetArmyName(g_dealHero->heroArmy.armies[slot], 2));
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
    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 0x93,
                     reinterpret_cast<int>(gText));
    DrawWindow(false, 0x92, 0x93);
    gpWindowManager->UpdateScreen(x + 8, y + 568, 585, 18);
}
