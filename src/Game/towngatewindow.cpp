#include "va.h"

#include <string.h>

#include "towngatewindow.h"

#include "armygrp.h"
#include "border.h"
#include "button.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "slider.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// The slider callback and the message handler share the current window.
static TTownGateWindow* g_townGatewayScreen;

TTownGateWindow::TTownGateWindow(bool _adventure_spell)
  : CAdvPopup(247, 65, 306, 469,
              SAVEBACK | DROP_SHADOW),
    topTown(0), selectedTown(-1), adventure_spell(_adventure_spell)
{
    g_townGatewayScreen = this;

    const char* title = adventure_spell
        ? akSpellTraits[eSpellPortal].m_name : NULL;
    const char* selectTown = adventure_spell
        ? (*GameText)[GENERAL_TEXT_SELECT_DESTINATION] : NULL;

    Towns.reserve(72 * gpGame->GetNumAllies(giCurPlayer));
    Widgets.reserve(17);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, BACKGROUND_ID, "TPGate.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        0, 15, width, 30, title, "bigfont.fnt", font::HEADING,
        TITLE_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 125, 262, 20, selectTown, "smalfont.fnt", font::PRIMARY,
        SELECT_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 155, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_0_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 180, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_1_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 205, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_2_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 230, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_3_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 255, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_4_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 280, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_5_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 305, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_6_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 330, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_7_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        14, 355, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_8_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new bitmapBorder(
        14, 151, 262, 24, SELECTOR_ID, "TPGateS.pcx", widget::BITMAP_BORDER));

    if (adventure_spell) {
        Widgets.push_back(new iconWidget(
            111, 44, 83, 61, ICON_ID, "SpellScr.def",
            eSpellPortal, 0, false, 0, widget::ICON_WIDGET));
    } else {
        Widgets.push_back(new iconWidget(
            78, 40, 150, 70, ICON_ID, "hallinfr.def",
            CASTLE_GATE_ID, 0, false, 0, widget::ICON_WIDGET));
    }

    Widgets.push_back(new slider(
        277, 120, 16, 258, SLIDER_ID, 10, TownGateSliderCallback,
        slider::BROWN, NUM_TOWN_ENTRIES, false));
    Widgets.push_back(new button(
        15, 402, 64, 30, DIALOG_RETURN_OK, "iOkay.def",
        0, 1, false, KEYCODE_ENTER, widget::BUTTON));
    Widgets.push_back(new button(
        228, 402, 64, 30,
        DIALOG_RETURN_CANCEL, "iCancel.def", 0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.codeY = SELECTOR_ID;
    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    BroadcastMessage(msg);

    exitCommand = -1;
}

TTownGateWindow::~TTownGateWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TTownGateWindow::AddTown(int new_town)
{
    Towns.push_back(new_town);
}

void TTownGateWindow::UpdateTownLocator(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = TOWN_0_ID + i;
    msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;

    if (topTown + i >= Towns.size()) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
    } else {
        msg.codeX = widget::WIDGET_SET_STATUS;
        BroadcastMessage(msg);

        strcpy(gText, gpGame->GetTownName(Towns[topTown + i]));
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.extra = reinterpret_cast<int>(gText);
        BroadcastMessage(msg);

        msg.codeX = widget::WIDGET_SET_COLOR;
        const town* whichTown = gpGame->GetTown(Towns[topTown + i]);
        if ((whichTown->HasBuilding(CASTLE_GATE_ID, true) || adventure_spell)
            && whichTown->occupyingHero < 0) {
            msg.extra = font::PRIMARY;
            if (topTown + i == selectedTown) {
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_STATUS;
                msg.codeY = SELECTOR_ID;
                msg.extra = widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
                msg.codeX = widget::WIDGET_SET_Y;
                msg.extra = 25 * i + 151;
            }
        } else {
            msg.extra = font::PRIMARY_HIGHLIGHT;
            BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_ACTIVE;
        }
    }

    BroadcastMessage(msg);
}

void TTownGateWindow::UpdateTownLocators()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.codeY = SELECTOR_ID;
    msg.extra = widget::WIDGET_DRAWN;
    BroadcastMessage(msg);

    for (int i = 0; i < NUM_TOWN_ENTRIES; ++i)
        UpdateTownLocator(i);

    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TTownGateWindow::DoModal()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.codeY = SLIDER_ID;
    msg.extra = Towns.size() - (NUM_TOWN_ENTRIES - 1);
    BroadcastMessage(msg);

    UpdateTownLocators();

    GetWidget(DIALOG_RETURN_OK)->enable(false);
    heroWindow::DoModal(false);
}

// A row selects a town. OK returns its map ID and Cancel returns -1.
int TTownGateWindow::WindowHandler(message& msg)
{
    int handled = CAdvPopup::WindowHandler(msg);
    if (handled != 0)
        return handled;

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = -1;
                msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            case DIALOG_RETURN_OK:
                gpWindowManager->dialogReturn =
                    g_townGatewayScreen->Towns[g_townGatewayScreen->selectedTown];
                msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            }
            break;
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case TOWN_0_ID:
            case TOWN_1_ID:
            case TOWN_2_ID:
            case TOWN_3_ID:
            case TOWN_4_ID:
            case TOWN_5_ID:
            case TOWN_6_ID:
            case TOWN_7_ID:
            case TOWN_8_ID:
                g_townGatewayScreen->selectedTown =
                    g_townGatewayScreen->topTown + msg.codeY - TOWN_0_ID;
                if (gpCurPlayer->IsLocalHuman())
                    GetWidget(DIALOG_RETURN_OK)->enable(true);
                g_townGatewayScreen->UpdateTownLocators();
            }
        }
    }

    return MESSAGE_DISPATCH_CONSUME;
}

static void TownGateSliderCallback(int state, heroWindow* parent_window)
{
    g_townGatewayScreen->topTown = state;
    g_townGatewayScreen->UpdateTownLocators();
    g_townGatewayScreen->DrawWindow(true,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
