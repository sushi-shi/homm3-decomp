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

// Every retail reference to this slot is in towngatewindow.obj. Dreamcast's
// constructor line 41 is the matching source-private current-window store.
// Name fits retail's .bss order; no native spelling.
DATA(0x006aa608) static TTownGateWindow* g_townGatewayScreen;

static void TownGateSliderCallback(int state, heroWindow* parent_window);

VA(0x005c1ab0, 0x882)
DC_ADDRESS(0x1690b0, 0x774)
MAC_ADDRESS(0x1b7448, 0xfc4)
OD_ADDRESS(0x6d47f0, 0xb08)
DC_LOC(40, 59)
TTownGateWindow::TTownGateWindow(bool _adventure_spell)
  : CAdvPopup(247, 65, 306, 469,
              SAVEBACK | DROP_SHADOW),
    topTown(0), selectedTown(-1), adventure_spell(_adventure_spell)
{
    g_townGatewayScreen = this;

    const char* title = adventure_spell
        ? akSpellTraits[eSpellTownPortal].m_name : NULL;
    const char* selectTown = adventure_spell
        ? (*GameText)[GENERAL_TEXT_SELECT_DESTINATION] : NULL;

    Towns.reserve(72 * gpGame->GetNumAllies(giCurPlayer));
    Widgets.reserve(17);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, BACKGROUND_ID, "TPGate.pcx", 0x800));
    Widgets.push_back(new textWidget(
        0, 15, width, 30, title, "bigfont.fnt", font::HEADING,
        TITLE_TEXT_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 125, 262, 20, selectTown, "smalfont.fnt", font::PRIMARY,
        SELECT_TEXT_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 155, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_0_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 180, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_1_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 205, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_2_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 230, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_3_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 255, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_4_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 280, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_5_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 305, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_6_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 330, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_7_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        14, 355, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_8_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new bitmapBorder(
        14, 151, 262, 24, SELECTOR_ID, "TPGateS.pcx", 0x800));

    if (adventure_spell) {
        Widgets.push_back(new iconWidget(
            111, 44, 83, 61, ICON_ID, "SpellScr.def",
            9, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    } else {
        Widgets.push_back(new iconWidget(
            78, 40, 150, 70, ICON_ID, "hallinfr.def",
            22, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    Widgets.push_back(new slider(
        277, 120, 16, 258, SLIDER_ID, 10, TownGateSliderCallback,
        slider::BROWN, NUM_TOWN_ENTRIES, false));
    Widgets.push_back(new button(
        15, 402, 64, 30, DIALOG_RETURN_OK, "iOkay.def", 0, 1, false, 28, 2));
    Widgets.push_back(new button(
        228, 402, 64, 30,
        DIALOG_RETURN_CANCEL, "iCancel.def", 0, 1, false, 1, 2));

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

VA_COMPGEN(0x005c2340, 0x21, SCALAR_DELETING_DTOR, TTownGateWindow)

VA(0x005c2370, 0x8f)
DC_ADDRESS(0x169824, 0x6a)
MAC_ADDRESS(0x1b8544, 0xc8)
OD_ADDRESS(0x6d56a0, 0xb7)
DC_LOC(101, 5)
TTownGateWindow::~TTownGateWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x005c2400, 0x1AF)
DC_ADDRESS(0x169890, 0x1c)
MAC_ADDRESS(0x1b860c, 0x94)
OD_ADDRESS(0x6d5790, 0x24)
DC_LOC(110, 3)
void TTownGateWindow::AddTown(int new_town)
{
    Towns.push_back(new_town);
}

VA(0x005c25b0, 0x1B5)
DC_ADDRESS(0x1698ac, 0x13c)
MAC_ADDRESS(0x1b86a0, 0x214)
OD_ADDRESS(0x6d57c0, 0x196)
DC_LOC(115, 51)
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
        if ((whichTown->HasBuilding(EXTRA_1_ID, true) || adventure_spell)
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

// Inlined in DoModal, WindowHandler, and TownGateSliderCallback. Dreamcast
// preserves the call boundary and one loop scope.
DC_ADDRESS(0x1699e8, 0x9e)
MAC_ADDRESS(0x1b88bc, 0xc0)
DC_LOC(168, 14)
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

VA(0x005c2770, 0xC8)
DC_ADDRESS(0x169a88, 0x58)
MAC_ADDRESS(0x1b897c, 0xac)
OD_ADDRESS(0x6d5ad0, 0x7c)
DC_LOC(184, 21)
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

// The two widget verdicts this window answers: a list-row select moves the
// highlight, and a button deselect stamps gpWindowManager->dialogReturn with
// the chosen town id (or -1 for Cancel) and rewrites the message into the
// shared END_DIALOG forward. Every state read goes through the file-local
// window pointer, not `this` - only GetWidget uses the receiver.
// The END_DIALOG forward is written out in BOTH deselect arms.
VA(0x005c2840, 0x13B)
DC_ADDRESS(0x169ae0, 0xc6)
MAC_ADDRESS(0x1b8a28, 0x154)  // anchor-vtable (slot 9) + CAdvPopup::WindowHandler
DC_LOC(208, 48)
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

VA(0x005c2980, 0x89)
DC_ADDRESS(0x169ba8, 0x64)
MAC_ADDRESS(0x1b8b7c, 0x54)
OD_ADDRESS(0x6d5d20, 0x43)
DC_LOC(259, 5)
static void TownGateSliderCallback(int state, heroWindow* parent_window)
{
    g_townGatewayScreen->topTown = state;
    g_townGatewayScreen->UpdateTownLocators();
    g_townGatewayScreen->DrawWindow(true,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
