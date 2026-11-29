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
DATA(0x006aa608) static TTownGateWindow* g_townGateWindow;

static void townGateSliderCallback(int state, heroWindow* parentWindow);

VA(0x005c1ab0, 0x882)
DC_ADDRESS(0x1690b0, 0x774)
MAC_ADDRESS(0x1b7448, 0xfc4)
TTownGateWindow::TTownGateWindow(bool adventureSpell)
  : CAdvPopup(247, 65, 306, 469,
              WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED),
    m_topTown(0), m_selectedTown(-1), m_adventureSpell(adventureSpell)
{
    g_townGateWindow = this;

    const char* title = m_adventureSpell
        ? akSpellTraits[SPELL_TOWN_PORTAL].m_name : NULL;
    const char* selectTown = m_adventureSpell
        ? g_generalText->GetText(GENERAL_TEXT_SELECT_DESTINATION) : NULL;

    m_towns.reserve(72 * g_game->getNumAllies(g_netLocalGamePos));
    m_widgets.reserve(17);

    m_widgets.push_back(new bitmapBorder(
        0, 0, m_width, m_height, BACKGROUND_ID, "TPGate.pcx", 0x800));
    m_widgets.push_back(new textWidget(
        0, 15, m_width, 30, title, "bigfont.fnt", font::HEADING,
        TITLE_TEXT_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 125, 262, 20, selectTown, "smalfont.fnt", font::PRIMARY,
        SELECT_TEXT_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 155, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_0_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 180, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_1_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 205, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_2_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 230, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_3_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 255, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_4_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 280, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_5_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 305, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_6_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 330, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_7_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        14, 355, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_8_ID, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new bitmapBorder(
        14, 151, 262, 24, SELECTOR_ID, "TPGateS.pcx", 0x800));

    if (m_adventureSpell) {
        m_widgets.push_back(new iconWidget(
            111, 44, 83, 61, ICON_ID, "SpellScr.def",
            9, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    } else {
        m_widgets.push_back(new iconWidget(
            78, 40, 150, 70, ICON_ID, "hallinfr.def",
            22, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    m_widgets.push_back(new slider(
        277, 120, 16, 258, SLIDER_ID, 10, townGateSliderCallback,
        slider::BROWN, NUM_TOWN_ENTRIES, false));
    m_widgets.push_back(new button(
        15, 402, 64, 30, DIALOG_RETURN_OK, "iOkay.def", 0, 1, false, 28, 2));
    m_widgets.push_back(new button(
        228, 402, 64, 30,
        DIALOG_RETURN_CANCEL, "iCancel.def", 0, 1, false, 1, 2));

    for (std::vector<widget*>::iterator it = m_widgets.begin();
         it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }

    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.m_codeY = 0;
    msg.m_extra = g_game->getLocalPlayerGamePos();
    broadcastMessage(msg);

    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
    msg.m_codeY = SELECTOR_ID;
    msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    broadcastMessage(msg);

    m_exitCommand = -1;
}

VA_COMPGEN(0x005c2340, 0x21, SCALAR_DELETING_DTOR, TTownGateWindow)

VA(0x005c2370, 0x8f)
DC_ADDRESS(0x169824, 0x6a)
MAC_ADDRESS(0x1b8544, 0xc8)
TTownGateWindow::~TTownGateWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x005c2400, 0x1AF)
DC_ADDRESS(0x169890, 0x1c)
MAC_ADDRESS(0x1b860c, 0x94)
void TTownGateWindow::addTown(int newTown)
{
    m_towns.push_back(newTown);
}

VA(0x005c25b0, 0x1B5)
DC_ADDRESS(0x1698ac, 0x13c)
MAC_ADDRESS(0x1b86a0, 0x214)
void TTownGateWindow::updateTownLocator(int i)
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeY = TOWN_0_ID + i;
    msg.m_extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;

    if (m_topTown + i >= m_towns.size()) {
        msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
    } else {
        msg.m_codeX = widget::WIDGET_SET_STATUS;
        broadcastMessage(msg);

        strcpy(g_text, g_game->getTownName(m_towns[m_topTown + i]));
        msg.m_codeX = widget::WIDGET_SET_TEXT;
        msg.m_extraText = g_text;
        broadcastMessage(msg);

        msg.m_codeX = widget::WIDGET_SET_COLOR;
        const town* whichTown = g_game->getTown(m_towns[m_topTown + i]);
        if ((whichTown->hasBuilding(EXTRA_1_ID, true) || m_adventureSpell)
            && whichTown->m_visitingHeroId < 0) {
            msg.m_extra = font::PRIMARY;
            if (m_topTown + i == m_selectedTown) {
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_STATUS;
                msg.m_codeY = SELECTOR_ID;
                msg.m_extra = widget::WIDGET_DRAWN;
                broadcastMessage(msg);
                msg.m_codeX = widget::WIDGET_SET_Y;
                msg.m_extra = 25 * i + 151;
            }
        } else {
            msg.m_extra = font::PRIMARY_HIGHLIGHT;
            broadcastMessage(msg);
            msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
            msg.m_extra = widget::WIDGET_ACTIVE;
        }
    }

    broadcastMessage(msg);
}

// E:\gamedcs\towngatewindow.cpp:168
// Inlined in DoModal, WindowHandler, and TownGateSliderCallback. Dreamcast
// preserves the call boundary and one loop scope.
DC_ADDRESS(0x1699e8, 0x9e)
MAC_ADDRESS(0x1b88bc, 0xc0)
void TTownGateWindow::updateTownLocators()
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
    msg.m_codeY = SELECTOR_ID;
    msg.m_extra = widget::WIDGET_DRAWN;
    broadcastMessage(msg);

    for (int i = 0; i < NUM_TOWN_ENTRIES; ++i)
        updateTownLocator(i);

    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

VA(0x005c2770, 0xC8)
DC_ADDRESS(0x169a88, 0x58)
MAC_ADDRESS(0x1b897c, 0xac)
void TTownGateWindow::doModal()
{
    message msg;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.m_codeY = SLIDER_ID;
    msg.m_extra = m_towns.size() - (NUM_TOWN_ENTRIES - 1);
    broadcastMessage(msg);

    updateTownLocators();

    getWidget(DIALOG_RETURN_OK)->enable(0);
    heroWindow::doModal(false);
}

// E:\gamedcs\towngatewindow.cpp:208
// The two widget verdicts this window answers: a list-row select moves the
// highlight, and a button deselect stamps gpWindowManager->dialogReturn with
// the chosen town id (or -1 for Cancel) and rewrites the message into the
// shared END_DIALOG forward. Every state read goes through the file-local
// window pointer, not `this` - only GetWidget uses the receiver.
// The END_DIALOG forward is written out in BOTH deselect arms.
VA(0x005c2840, 0x13B)
DC_ADDRESS(0x169ae0, 0xc6)
MAC_ADDRESS(0x1b8a28, 0x154)  // anchor-vtable (slot 9) + CAdvPopup::WindowHandler
int TTownGateWindow::windowHandler(message& msg)
{
    int handled = CAdvPopup::windowHandler(msg);
    if (handled != 0)
        return handled;

    if (msg.m_id == MESSAGE_WIDGET) {
        switch (msg.m_codeX) {
        case widget::WIDGET_SELECT:
            if (msg.m_codeY >= TOWN_0_ID && msg.m_codeY <= TOWN_8_ID) {
                g_townGateWindow->m_selectedTown =
                    g_townGateWindow->m_topTown + msg.m_codeY - TOWN_0_ID;
                if (g_currentPlayer->isLocalHuman())
                    getWidget(DIALOG_RETURN_OK)->enable(1);
                g_townGateWindow->updateTownLocators();
            }
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.m_codeY) {
            case DIALOG_RETURN_CANCEL:
                g_windowManager->m_dialogReturn = -1;
                msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            case DIALOG_RETURN_OK:
                g_windowManager->m_dialogReturn =
                    g_townGateWindow->m_towns[g_townGateWindow->m_selectedTown];
                msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
                return MESSAGE_DISPATCH_FORWARD;
            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
    }

    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005c2980, 0x89)
DC_ADDRESS(0x169ba8, 0x64)
MAC_ADDRESS(0x1b8b7c, 0x54)
static void townGateSliderCallback(int state, heroWindow* parentWindow)
{
    g_townGateWindow->m_topTown = state;
    g_townGateWindow->updateTownLocators();
    g_townGateWindow->drawWindow(true,
        WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}
