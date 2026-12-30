#include <string.h>

#include "towngatewindow.h"

#include "armygrp.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "game.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "screengeometry.h"
#include "slider.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "advmgr.h"
#include "bitmap816.h"
#include "csprite.h"
#include "dialogbox.h"
#include "hero.h"
#include "quicktownwindow.h"
#include "resourcemanager.h"
#include "town.h"

// The slider callback and the message handler share the current window.
static TTownGateWindow* g_townGatewayScreen;

TTownGateWindow::TTownGateWindow(bool _adventure_spell)
  : CAdvPopup(gScreen.originX + 247, gScreen.originY + 65, 306, 469,
              SAVEBACK | DROP_SHADOW),
    topTown(0), selectedTown(-1), adventure_spell(_adventure_spell)
{
    g_townGatewayScreen = this;

    const char* title = adventure_spell
        ? akSpellTraits[eSpellPortal].m_name : NULL;
    const char* selectTown = adventure_spell
        ? (*GameText)[GENERAL_TEXT_SELECT_DESTINATION] : NULL;

    Towns.reserve(playerData::TOWN_SLOT_COUNT * gpGame->GetNumAllies(giCurPlayer));
    Widgets.reserve(17);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, BACKGROUND_ID, "TPGate.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        0, 15, width, 30, title, "bigfont.fnt", font::HEADING,
        TITLE_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 125, 262, 20, selectTown, "smalfont.fnt", font::PRIMARY,
        SELECT_TEXT_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 155, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_0_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 180, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_1_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 205, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_2_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 230, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_3_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 255, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_4_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 280, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_5_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 305, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_6_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 330, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_7_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        14, 355, 262, 20, NULL, "smalfont.fnt", font::PRIMARY,
        TOWN_8_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new bitmapBorder(
        14, 151, 262, 24, SELECTOR_ID, "TPGateS.pcx", widget::BITMAP_BORDER));

    if (adventure_spell) {
        Widgets.push_back(new iconWidget(
            111, 44, 83, 61, ICON_ID, "SpellScr.def", eSpellPortal));
    } else {
        Widgets.push_back(new iconWidget(
            78, 40, 150, 70, ICON_ID, "hallinfr.def", CASTLE_GATE_ID));
    }

    Widgets.push_back(new slider(
        277, 120, SLIDER_FRAME_SIZE, 258, SLIDER_ID, 10, TownGateSliderCallback,
        slider::BROWN, NUM_TOWN_ENTRIES));
    Widgets.push_back(new button(
        15, 402, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK, "iOkay.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER));
    Widgets.push_back(new button(
        228, 402, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
        DIALOG_RETURN_CANCEL, "iCancel.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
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
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TTownGateWindow::AddTown(i32 new_town)
{
    Towns.push_back(new_town);
}

void TTownGateWindow::UpdateTownLocator(i32 i)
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
        msg.extra = reinterpret_cast<intptr_t>(gText);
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

    for (i32 i = 0; i < NUM_TOWN_ENTRIES; ++i)
        UpdateTownLocator(i);

    DrawWindow(true);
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
i32 TTownGateWindow::WindowHandler(message& msg)
{
    i32 handled = CAdvPopup::WindowHandler(msg);
    if (handled != 0)
        return handled;

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = NO_TOWN_ID;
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

void TTownGateWindow::TownGateSliderCallback(i32 state, heroWindow* parent_window)
{
    g_townGatewayScreen->topTown = state;
    g_townGatewayScreen->UpdateTownLocators();
    g_townGatewayScreen->DrawWindow(true);
}

// The window the slider calls back.
static TTownPortalWindow* g_townPortalWindow;

TTownPortalWindow::TTownPortalWindow(const hero* caster)
    : CAdvPopup(CenteredPopupX(WIDTH), CenteredPopupY(HEIGHT), WIDTH, HEIGHT,
                SAVEBACK | DROP_SHADOW),
      m_castleGate(caster == NULL), m_heroTown(NO_TOWN_ID), m_top(0),
      m_marked(NO_MARK)
{
    g_townPortalWindow = this;

    // The player's towns, then those of the allies.
    const playerData* player = gpGame->GetLocalPlayer();
    const i32 local = gpGame->GetLocalPlayerGamePos();
    i32 i;
    for (i = 0; i < player->numTowns; ++i) {
        if (Reaches(gpGame->GetTown(player->towns[i])))
            m_towns.push_back(player->towns[i]);
    }
    if (!m_castleGate || gHDOptions.hdPlus) {
        for (i = 0; i < static_cast<i32>(gpGame->townPool.size()); ++i) {
            const i32 owner = gpGame->townPool[i].playerOwner;
            if (owner != local && owner != NO_PLAYER
                && gpGame->GetTeam(owner) == gpGame->GetTeam(local)
                && Reaches(&gpGame->townPool[i]))
                m_towns.push_back(i);
        }
    }
    if (caster) {
        const type_point at = caster->get_location();
        m_heroTown = gpGame->GetTownId(at.x, at.y, at.z);
    }

    AddPlayerFrame(Widgets, WIDTH, HEIGHT, local, POPUP_FRAME_FIRST_ID, true);
    Widgets.push_back(new textWidget(0, 32, WIDTH, 30,
        m_castleGate ? GetBuildingName(eTownInferno, CASTLE_GATE_ID)
                     : akSpellTraits[eSpellPortal].m_name,
        "bigfont.fnt", font::HEADING, TITLE_ID, font::CENTER_JUSTIFIED));
    if (m_castleGate) {
        Widgets.push_back(new iconWidget(88, 57, 150, 70, ICON_ID,
            "hallinfr.def", CASTLE_GATE_ID));
    } else {
        Widgets.push_back(new iconWidget(121, 61, 83, 61, ICON_ID,
            "SpellScr.def", eSpellPortal));
    }
    Widgets.push_back(new textWidget(33, 142, 262, 20,
        (*GameText)[GENERAL_TEXT_SELECT_DESTINATION], "smalfont.fnt",
        font::PRIMARY, SELECT_TEXT_ID, font::CENTER_JUSTIFIED));
    for (i = 0; i <= ROWS; ++i) {
        Widgets.push_back(new bitmapBorder(ROWS_X, ROWS_Y - 1 + i * ROW_HEIGHT, 261, 2,
            NO_WIDGET_ID, "stripe3d.pcx", widget::BITMAP_BORDER));
    }
    CSprite* portrait = ResourceManager::GetSprite("itpa.def");
    CSprite* mark = ResourceManager::GetSprite("tp_sel.def");
    for (i = 0; i < ROWS; ++i) {
        const i32 y = ROWS_Y + i * ROW_HEIGHT;
        m_portraits[i] = new iconWidget(ROWS_X, y, portrait->GetWidth(),
            portrait->GetHeight(), PORTRAIT_ID + i, "itpa.def", town::EMPTY_TOWN_FRAME);
        Widgets.push_back(m_portraits[i]);
        m_names[i] = new textWidget(86, y, 200, ROW_HEIGHT, "",
            "smalfont.fnt", font::PRIMARY, NAME_ID + i,
            font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        Widgets.push_back(m_names[i]);
        m_marks[i] = new iconWidget(ROWS_X, y, mark->GetWidth(), mark->GetHeight(),
            MARK_ID + i, "tp_sel.def", MARK_FRAME_EMPTY);
        Widgets.push_back(m_marks[i]);
    }
    ResourceManager::Dispose(portrait);
    ResourceManager::Dispose(mark);

    const i32 count = static_cast<i32>(m_towns.size());
    slider* scroll = new slider(SLIDER_X, ROWS_Y, SLIDER_FRAME_SIZE, ROWS * ROW_HEIGHT,
        SLIDER_ID, count - ROWS + 1, SliderMoved, slider::BROWN, SLIDER_PAGE);
    Widgets.push_back(scroll);

    Bitmap816* box = ResourceManager::GetBitmap816("Box64x30.pcx");
    const i32 boxWidth = box ? box->GetWidth() : BUTTON_BOX_WIDTH;
    const i32 boxHeight = box ? box->GetHeight() : BUTTON_BOX_HEIGHT;
    ResourceManager::Dispose(box);
    Widgets.push_back(new bitmapBorder(OK_X - 1, BUTTONS_Y - 1, boxWidth, boxHeight,
        NO_WIDGET_ID, "Box64x30.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(CANCEL_X - 1, BUTTONS_Y - 1, boxWidth, boxHeight,
        NO_WIDGET_ID, "Box64x30.pcx", widget::BITMAP_BORDER));
    button* ok = new button(OK_X, BUTTONS_Y, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
        DIALOG_RETURN_OK, "iOkay.def", button::eButtonNormal, button::eButtonSelected,
        false, KEYCODE_ENTER);
    Widgets.push_back(ok);
    Widgets.push_back(new button(CANCEL_X, BUTTONS_Y, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
        DIALOG_RETURN_CANCEL, "iCancel.def", button::eButtonNormal,
        button::eButtonSelected, false, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        AddWidget(*it, APPEND_PRIORITY);
    ShowRows();
    if (count < ROWS)
        scroll->enable(false);
    ok->enable(false);
}

TTownPortalWindow::~TTownPortalWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    g_townPortalWindow = NULL;
}

i32 TTownPortalWindow::Choose()
{
    DoModal(false);
    return m_marked < 0 ? NO_TOWN_ID : m_towns[m_marked];
}

// The spell reaches any town, a gate the towns with a gate.
bool TTownPortalWindow::Reaches(const town* entry) const
{
    return !m_castleGate
        || (entry->townType == eTownInferno
            && entry->HasBuilding(CASTLE_GATE_ID, true));
}

// A town another hero stands in, or the caster's own, cannot be chosen.
bool TTownPortalWindow::Greyed(const town* entry) const
{
    return entry->occupyingHero != eHeroNone || entry->id == m_heroTown;
}

// The rows from m_top, the marked town framed.
void TTownPortalWindow::ShowRows()
{
    const i32 count = static_cast<i32>(m_towns.size());
    for (i32 i = 0; i < ROWS; ++i) {
        m_marks[i]->SetIconFrame(MARK_FRAME_EMPTY);
        if (m_top + i >= count) {
            m_portraits[i]->SetIconFrame(town::EMPTY_TOWN_FRAME);
            m_names[i]->SetText("");
            continue;
        }
        const town* entry = gpGame->GetTown(m_towns[m_top + i]);
        m_portraits[i]->SetIconFrame(entry->GetPortraitFrame(true));
        m_names[i]->SetText(entry->cName.c_str());
        m_names[i]->SetColor(Greyed(entry) ? font::HEADING_HIGHLIGHT
                                           : font::PRIMARY);
        if (m_top + i == m_marked)
            m_marks[i]->SetIconFrame(MARK_FRAME_MARKED);
    }
    DrawWindow(true);
}

void TTownPortalWindow::SliderMoved(i32 position, heroWindow*)
{
    if (!g_townPortalWindow)
        return;
    g_townPortalWindow->m_top = position;
    g_townPortalWindow->ShowRows();
}

// The radar shows the marked town; OK waits for a town that can be
// reached on the player's own turn.
void TTownPortalWindow::Mark(i32 index)
{
    m_marked = index;
    const town* entry = gpGame->GetTown(m_towns[index]);
    if (!m_castleGate) {
        const type_point at = entry->get_location();
        gpAdvManager->UpdateRadar(type_point(at.x - gScreen.heroColumn,
                                             at.y - gScreen.heroRow, at.z),
                                  true, true, false, false, false);
    }
    GetWidget(DIALOG_RETURN_OK)->enable(
        gpGame->GetLocalPlayer() == gpCurPlayer && !Greyed(entry));
    ShowRows();
}

i32 TTownPortalWindow::WindowHandler(message& msg)
{
    if (msg.id != MESSAGE_WIDGET)
        return MESSAGE_DISPATCH_CONSUME;
    const i32 row = msg.codeY - MARK_ID;
    const bool onRow = row >= 0 && row < ROWS
        && m_top + row < static_cast<i32>(m_towns.size());
    switch (msg.codeX) {
    case widget::WIDGET_DESELECT:
        if (msg.codeY == DIALOG_RETURN_CANCEL) {
            // The radar comes back to the map view.
            if (!m_castleGate)
                gpAdvManager->UpdateRadar(gpAdvManager->map_origin, true,
                                          true, false, false, false);
            m_marked = NO_MARK;
            return ExitDialog(msg);
        }
        if (msg.codeY == DIALOG_RETURN_OK)
            return ExitDialog(msg);
        break;
    case widget::WIDGET_SELECT:
        if (onRow)
            Mark(m_top + row);
        break;
    case widget::WIDGET_RIGHT_SELECT:
        if (onRow) {
            TQuickTownWindow view(gpGame->GetTown(m_towns[m_top + row]),
                                  TQuickTownWindow::ViewAll);
            view.x = msg.mouseX;
            view.y = msg.mouseY - view.height / 2;
            view.type |= DROP_SHADOW;
            view.QuickWindowWait();
        }
        break;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
