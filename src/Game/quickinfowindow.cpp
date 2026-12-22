#include <stdio.h>
#include <string.h>

#include "quickinfowindow.h"

#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "winmgr.h"

TQuickCreatureWindow::TQuickCreatureWindow(TViewLevel view_level,
    TCreatureType id, int count, TDisposition disposition, int cost)
    : TDialogBox(0, 0, 256, 256,
                 SAVEBACK | DROP_SHADOW)
{
    // The frame takes the local player's colour, as in the other popups.
    // The original left it in the default colours.
    for (int frameId = beginID; frameId <= endID; ++frameId) {
        BroadcastMessage(MESSAGE_WIDGET,
                         widget::WIDGET_SET_PLAYER_PALETTE_COLORS, frameId,
                         gpGame->GetLocalPlayerGamePos());
    }

    Widgets.reserve(Widgets.size() + 3);

    Widgets.push_back(new iconWidget(
        99, 26, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, 1000, "TwCrPort.def",
        id + CREATURE_PORTRAIT_FIRST_FRAME));
    AddWidget(Widgets.back(), APPEND_PRIORITY);

    if (view_level == ViewAll) {
        if (count < 1000) {
            sprintf(gText, "%d %s", count, GetArmyName(id, count));
        } else {
            sprintf(gText, "%dk %s", count / 1000,
                    GetArmyName(id, count));
        }
    } else {
        sprintf(gText, "%s %s",
                armyGroup::GetArmySizeName(count, ARMY_SIZE_MONSTER),
                GetArmyName(id));
    }

    Widgets.push_back(new textWidget(
        16, 110, 224, 36, gText, "smalfont.fnt", font::PRIMARY,
        1001, font::CENTER_JUSTIFIED));
    AddWidget(Widgets.back(), APPEND_PRIORITY);

    if (view_level == ViewAll) {
        switch (disposition) {
        case Flee:
            strcpy(gText,
                   (*GameText)[GENERAL_TEXT_QUICK_CREATURE_FLEE]);
            break;
        case Attack:
            strcpy(gText,
                   (*GameText)[GENERAL_TEXT_QUICK_CREATURE_ATTACK]);
            break;
        case Join:
            strcpy(gText,
                   (*GameText)[GENERAL_TEXT_QUICK_CREATURE_JOIN]);
            break;
        case JoinPrice:
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_QUICK_CREATURE_JOIN_COST_FORMAT],
                    cost);
            break;
        }

        Widgets.push_back(new textWidget(
            16, 156, 224, 74, gText, "smalfont.fnt", font::PRIMARY,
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
