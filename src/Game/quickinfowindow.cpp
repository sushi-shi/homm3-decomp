#include "messages.h"
#include <stdio.h>
#include <string.h>

#include "quickinfowindow.h"

#include "creaturetype.h"
#include "exec.h"
#include "iconwdgt.h"
#include "kb.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "winmgr.h"

TQuickCreatureWindow::TQuickCreatureWindow(TViewLevel view_level,
    TCreatureType id, i32 count, TDisposition disposition, i32 cost)
    : TDialogBox(0, 0, 256, 256,
                 SAVEBACK | DROP_SHADOW)
{
    utf8::Text text;
    Widgets.reserve(Widgets.size() + 3);

    Widgets.push_back(new iconWidget(
        99, 26, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, 1000, "TwCrPort.def",
        id + CREATURE_PORTRAIT_FIRST_FRAME));
    AddWidget(Widgets.back(), APPEND_PRIORITY);

    if (view_level == ViewAll) {
        if (count < 1000) {
            text = language::FormatText("%d %s", count, GetArmyName(id, count));
        } else {
            text = language::FormatText("%dk %s", count / 1000,
                    GetArmyName(id, count));
        }
    } else {
        text = language::FormatText("%s %s",
                armyGroup::GetArmySizeName(count, ARMY_SIZE_MONSTER),
                GetArmyName(id));
    }

    Widgets.push_back(new textWidget(
        16, 110, 224, 36, text, "smalfont.fnt", font::PRIMARY,
        1001, font::CENTER_JUSTIFIED));
    AddWidget(Widgets.back(), APPEND_PRIORITY);

    if (view_level == ViewAll) {
        switch (disposition) {
        case Flee:
            text = (*GameText)[GENERAL_TEXT_QUICK_CREATURE_FLEE];
            break;
        case Attack:
            text = (*GameText)[GENERAL_TEXT_QUICK_CREATURE_ATTACK];
            break;
        case Join:
            text = (*GameText)[GENERAL_TEXT_QUICK_CREATURE_JOIN];
            break;
        case JoinPrice:
            text = language::FormatText((*GameText)[GENERAL_TEXT_QUICK_CREATURE_JOIN_COST_FORMAT],
                    cost);
            break;
        }

        Widgets.push_back(new textWidget(
            16, 156, 224, 74, text, "smalfont.fnt", font::PRIMARY,
            1001, font::CENTER_JUSTIFIED));
        AddWidget(Widgets.back(), APPEND_PRIORITY);
    }
}

TQuickCreatureWindow::~TQuickCreatureWindow()
{
}

void TQuickCreatureWindow::QuickWindowWait()
{
    gpWindowManager->DoQuickView(this);
}
