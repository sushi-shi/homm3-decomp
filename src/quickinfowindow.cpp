// 4 functions in link order.
#include "va.h"

#include <stdio.h>
#include <string.h>

#include "quickinfowindow.h"

#include "creaturetype.h"
#include "exec.h"
#include "iconwdgt.h"
#include "kb.h"
#include "terrain.h"
#include "textwdgt.h"
#include "winmgr.h"

VA(0x0052f8c0, 0x430)
DC_ADDRESS(0x11787c, 0x2e0)
MAC_ADDRESS(0x14b6bc, 0x514)
TQuickCreatureWindow::TQuickCreatureWindow(TViewLevel view_level,
    TCreatureType id, int count, TDisposition disposition, int cost)
    : TDialogBox(0, 0, 256, 256,
                 WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    Widgets.reserve(Widgets.size() + 3);

    Widgets.push_back(new iconWidget(
        99, 26, 58, 64, 1000, "TwCrPort.def", id + 2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    addWidget(Widgets.back(), -1);

    if (view_level == ViewAll) {
        if (count < 1000) {
            sprintf(gText, "%d %s", count, getArmyName(id, count));
        } else {
            sprintf(gText, "%dk %s", count / 1000,
                    getArmyName(id, count));
        }
    } else {
        sprintf(gText, "%s %s", armyGroup::getArmySizeName(count, 1),
                getArmyName(id, 0));
    }

    Widgets.push_back(new textWidget(
        16, 110, 224, 36, gText, "smalfont.fnt", font::PRIMARY,
        1001, font::CENTER_JUSTIFIED, 0, 8));
    addWidget(Widgets.back(), -1);

    if (view_level == ViewAll) {
        switch (disposition) {
        case Flee:
            strcpy(gText,
                   (*g_generalText)[GENERAL_TEXT_QUICK_CREATURE_FLEE]);
            break;
        case Attack:
            strcpy(gText,
                   (*g_generalText)[GENERAL_TEXT_QUICK_CREATURE_ATTACK]);
            break;
        case Join:
            strcpy(gText,
                   (*g_generalText)[GENERAL_TEXT_QUICK_CREATURE_JOIN]);
            break;
        case JoinPrice:
            sprintf(gText,
                    (*g_generalText)[GENERAL_TEXT_QUICK_CREATURE_JOIN_COST_FORMAT],
                    cost);
            break;
        }

        Widgets.push_back(new textWidget(
            16, 156, 224, 74, gText, "smalfont.fnt", font::PRIMARY,
            1001, font::CENTER_JUSTIFIED, 0, 8));
        addWidget(Widgets.back(), -1);
    }
}

VA_COMPGEN(0x0052fcf0, 0x21, SCALAR_DELETING_DTOR, TQuickCreatureWindow)

VA(0x0052fd20, 0xB)
DC_ADDRESS(0x117b5c, 0x2e)
MAC_ADDRESS(0x14bbd0, 0x60)
TQuickCreatureWindow::~TQuickCreatureWindow()
{
}

// Original: TQuickCreatureWindow::QuickWindowWait; quickinfowindow.cpp:88
// Identical quick-window wrappers share one body. Mac retains this
// ordinary wrapper.
DC_ADDRESS(0x117b8c, 0x28)
MAC_ADDRESS(0x14bc30, 0x2c)
void TQuickCreatureWindow::quickWindowWait()
{
    gpWindowManager->doQuickView(this);
}
