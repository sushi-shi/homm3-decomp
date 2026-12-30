#include <stdio.h>
#include <string.h>

#include "quickinfowindow.h"

#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "includes.h"
#include "kb.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "winmgr.h"
#include "artifact.h"
#include "dialogbox.h"
#include "misc.h"
#include "screengeometry.h"
#include "adventureobjecttype.h"

TQuickCreatureWindow::TQuickCreatureWindow(TViewLevel view_level,
    TCreatureType id, i32 count, TDisposition disposition, i32 cost)
    : TDialogBox(0, 0, 256, 256,
                 SAVEBACK | DROP_SHADOW)
{
    // In the HD edition the frame takes the local player's colour, as in
    // the other popups. The original leaves it in the default colours.
    if (gHDOptions.active) {
        for (i32 frameId = beginID; frameId <= endID; ++frameId) {
            BroadcastMessage(MESSAGE_WIDGET,
                             widget::WIDGET_SET_PLAYER_PALETTE_COLORS, frameId,
                             gpGame->GetLocalPlayerGamePos());
        }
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

// The middle of the box lies on the cell, short of the screen's left, top
// and bottom edges.
//
//   +--------------+
//   |   Artifact   |  y 24, medium font
//   |     [  ]     |  the picture in the middle
//   |  Centaur's   |  y 94, small font
//   |     Axe      |
//   +--------------+  164 x 164
TQuickArtifactWindow::TQuickArtifactWindow(i32 artifact, i32 cellX, i32 cellY)
    : heroWindow(max(0, cellX * ADV_TILE_SIZE - BEFORE_CELL),
                 min(max(0, cellY * ADV_TILE_SIZE - BEFORE_CELL),
                     gScreen.height - 1 - SIZE),
                 SIZE, SIZE, SAVEBACK | DROP_SHADOW)
{
    AddPlayerFrame(Widgets, SIZE, SIZE, gpGame->GetLocalPlayerGamePos(), POPUP_FRAME_FIRST_ID);
    const std::string title = format_string("{%s}", gQuickViewText[ARTIFACT]);
    Widgets.push_back(new textWidget(0, 24, SIZE, 32, title.c_str(),
        "medfont.fnt", font::WHITE, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    const i32 iconInset = (SIZE - ARTIFACT_ICON_SIZE) / 2;
    Widgets.push_back(new iconWidget(iconInset, iconInset,
        ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        NO_WIDGET_ID, "artifact.def", artifact));
    const i32 nameInset = 16;
    Widgets.push_back(new textWidget(nameInset, 94, SIZE - 2 * nameInset, 64,
        akArtifactTraits[artifact].m_name, "smalfont.fnt", font::WHITE,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        AddWidget(*it, APPEND_PRIORITY);
}

TQuickArtifactWindow::~TQuickArtifactWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TQuickArtifactWindow::QuickWindowWait()
{
    gpWindowManager->DoQuickView(this);
}
