#include "era.h"
#include "era_shop.h"
#include "text.h"
#include "era_input.h"
#include "includes.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

#include "recruit.h"

#include "advmgr.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifact.h"
#include "era_stock.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "dialogbox.h"
#include "exec.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcedisplay.h"
#include "screengeometry.h"
#include "slider.h"
#include "terrain.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "winmgr.h"

static TRecruitWindow* g_recruitWindow;
platform::Menu hmnuRecruitSave;

// The neutral backdrop comes first. Town alignments start at zero,
// so adding one also handles neutral creatures with alignment -1.
const char* CreatureBackgroundNames[kNumTownTypes + 1] = {
    "CrBkgNeu.pcx", "CrBkgCas.pcx", "CrBkgRam.pcx", "CrBkgTow.pcx",
    "CrBkgInf.pcx", "CrBkgNec.pcx", "CrBkgDun.pcx", "CrBkgStr.pcx",
    "CrBkgFor.pcx", "CrBkgEle.pcx"
};

// An upgrade charges only positive differences. Lower costs in one
// resource never offset higher costs in another.
void get_upgrade_cost(TCreatureType creature, TCreatureType upgrade, i32 amount,
                      i32 (&cost)[NUM_RESOURCES])
{
    i16 i;
    const i32* toCost = akCreatureTypeTraits[upgrade].cost;
    const i32* fromCost = akCreatureTypeTraits[creature].cost;

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (toCost[i] > fromCost[i])
            cost[i] = amount * (toCost[i] - fromCost[i]);
        else
            cost[i] = 0;
    }
}

void GetMonsterCost(TCreatureType monId, i32 (&resCost)[NUM_RESOURCES])
{
    i32 resource;
    for (resource = 0; resource < static_cast<i32>((NUM_RESOURCES * sizeof(resCost[0])) / sizeof(resCost[0])); ++resource)
        resCost[resource] = akCreatureTypeTraits[monId].cost[resource];
    resCost[GOLD] = Era::Recruitment::gold(resCost[GOLD]);
}

void RecruitSliderCallback(i32 state, heroWindow* parent_window)
{
    g_recruitWindow->m_recruitInfo->numberToBuy = state;
    g_recruitWindow->m_acceptButton->enable(state != 0);
    g_recruitWindow->m_recruitInfo->Update(false, -1);
    g_recruitWindow->DrawWindow(true);
}

// Creature cards are 100 pixels wide. All rows start at y=65.
// The last offered creature determines how many cards to lay out.
//
//   cards    x positions in the window
//     1                    193
//     2              133         253
//     3       30           193           356
//     4       28     138         248     358
//
// A gold-only price shifts both gold columns right by 24 pixels.
TRecruitWindow::TRecruitWindow(i32 x2, i32 y2, i32 altResource,
                               recruitUnit* recruit_info)
    : heroWindow(gScreen.originX + x2, gScreen.originY + y2, 485, 395,
                 SAVEBACK | DROP_SHADOW)
{
    i32 xShift = (altResource != const_no_resource) ? 0 : 24;

    Widgets.reserve(49);
    Widgets.push_back(new bitmapBorder(0, 0, 485, 395, 0,
        "TPrcrt.pcx",
        widget::BITMAP_BORDER));

    Widgets.push_back(new coloredBorderFrame(64, 222, 99, 76,
        RECRUIT_COST_FRAME_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));
    Widgets.push_back(new coloredBorderFrame(322, 222, 99, 76,
        RECRUIT_TOTAL_FRAME_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));
    Widgets.push_back(new coloredBorderFrame(172, 222, 67, 42,
        RECRUIT_AVAILABLE_FRAME_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));
    Widgets.push_back(new coloredBorderFrame(246, 222, 67, 42,
        RECRUIT_QUANTITY_FRAME_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));

    Widgets.push_back(new textWidget(15, 20, 456, 26,
        "",
        "bigfont.fnt",
        font::HEADING, RECRUIT_TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(66, 224, 95, 17,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new iconWidget(xShift + 74, 243,
        RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, RECRUIT_COST_GOLD_ICON_ID,
        "resource.def", GOLD));
    Widgets.push_back(new iconWidget(
        122, 243, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        RECRUIT_COST_RESOURCE_ICON_ID,
        "resource.def", GOLD));
    Widgets.push_back(new textWidget(xShift + 66, 279,
        48, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(114, 279, 48, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(173, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_AVAILABLE_LABEL],
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_AVAILABLE_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(174, 245, 63, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(247, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_QUANTITY_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textEntryWidget(248, 245, 63, 17,
        10, "0",
        "smalfont.fnt",
        font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        NULL, 0, RECRUIT_QUANTITY_ID, 0,
        textEntryWidget::READ_TYPE_INSET, 0, 0));

    m_quantitySlider = new slider(176, 279, 135, SLIDER_FRAME_SIZE, RECRUIT_SLIDER_ID,
        10, RecruitSliderCallback, slider::BROWN);
    Widgets.push_back(m_quantitySlider);

    Widgets.push_back(new textWidget(324, 224, 95, 17,
        (*GameText)[GENERAL_TEXT_TOTAL_COST],
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_TOTAL_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new iconWidget(xShift + 332, 243,
        RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE, RECRUIT_TOTAL_GOLD_ICON_ID,
        "resource.def", GOLD));
    Widgets.push_back(new iconWidget(
        380, 243, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        RECRUIT_TOTAL_RESOURCE_ICON_ID,
        "resource.def", GOLD));
    Widgets.push_back(new textWidget(xShift + 324, 279,
        48, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_TOTAL_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(372, 279, 48, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_TOTAL_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(8, 370, 468, 18,
        RECRUIT_STATUS_BAR_ID,
        "StatBar.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 370, 468, 18, NULL,
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_STATUS_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new bitmapBorder(
        133, 312, BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT, NO_WIDGET_ID,
        "Box64x32.pcx",
        widget::BITMAP_BORDER));
    m_maximumButton = new button(
        134, 313, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, RECRUIT_MAXIMUM_ID,
        "ircbtns.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_M);
    Widgets.push_back(m_maximumButton);

    Widgets.push_back(new bitmapBorder(
        211, 312, BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT, NO_WIDGET_ID,
        "Box64x32.pcx",
        widget::BITMAP_BORDER));
    m_acceptButton = new button(
        212, 313, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, RECRUIT_ACCEPT_ID,
        "iBY6432.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
    Widgets.push_back(m_acceptButton);

    Widgets.push_back(new bitmapBorder(
        289, 312, BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT, NO_WIDGET_ID,
        "Box64x32.pcx",
        widget::BITMAP_BORDER));
    Widgets.push_back(new button(
        290, 313, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT,
        RECRUIT_CANCEL_ID,
        "iCN6432.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));

    for (i32 i = 0; i < RECRUIT_SLOT_COUNT; i++)
        m_creatureWidgets[i] = NULL;

    if (recruit_info->MonType4 != eCreatureNone) {
        add_creature_widgets(28, 65, 180,
                             recruit_info->MonType1, 0);
        add_creature_widgets(138, 65, 180,
                             recruit_info->MonType2, 1);
        add_creature_widgets(248, 65, 180,
                             recruit_info->MonType3, 2);
        add_creature_widgets(358, 65, 180,
                             recruit_info->MonType4, 3);
    } else if (recruit_info->MonType3 != eCreatureNone) {
        add_creature_widgets(30, 65, 180,
                             recruit_info->MonType1, 0);
        add_creature_widgets(193, 65, 180,
                             recruit_info->MonType2, 1);
        add_creature_widgets(356, 65, 180,
                             recruit_info->MonType3, 2);
    } else if (recruit_info->MonType2 != eCreatureNone) {
        add_creature_widgets(133, 65, 180,
                             recruit_info->MonType1, 0);
        add_creature_widgets(253, 65, 180,
                             recruit_info->MonType2, 1);
    } else {
        add_creature_widgets(193, 65, 180,
                             recruit_info->MonType1, 0);
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    // With HD+ no number can be typed while another player has the turn.
    // The original locked the buttons and the slider only.
    if (gHDOptions.hdPlus && gpGame->GetLocalPlayer() != gpCurPlayer)
        GetWidget(RECRUIT_QUANTITY_ID)->enable(false);
}

TRecruitWindow::~TRecruitWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// RoE uses the neutral background for the four basic elementals.
// The callers still pass a y coordinate for a name, but this version
// creates only the background, creature sprite and selection frame.
void TRecruitWindow::add_creature_widgets(i32 start_x, i32 start_y, i32 name_y, TCreatureType creature, i32 slot)
{
    Widgets.push_back(new bitmapBorder(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->get_creature_alignment(creature) + 1],
        widget::BITMAP_BORDER));

    m_creatureWidgets[slot] = new iconWidget(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[creature].m_sprite_name,
        0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    Widgets.push_back(m_creatureWidgets[slot]);

    Widgets.push_back(new coloredBorderFrame(start_x - 1, start_y - 1,
        102, 132, slot + RECRUIT_CREATURE_0_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));
}

// The HD edition's presets (UI.RecruitDlg.AutoSet): the window opens
// with one creature chosen, or the most that can be bought
// (AutoSet.Max); Maximum toggles between the most and one; another
// card keeps the count; keys 1 to 4 pick the cards.
static bool HasRecruitPresets()
{
    return gHDOptions.active && gHDOptions.recruitAutoSet;
}

void recruitUnit::SetQuantity(i32 count)
{
    numberToBuy = max(0, min(count, maxAvail));
    g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
    g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
    Update(false, SELECTED_SLOT);
    g_recruitWindow->DrawWindow(true);
}

i32 recruitUnit::Open(i32 newPriority)
{
    message msg;
    i32 resCost[NUM_RESOURCES];

    g_recruitWindow = new TRecruitWindow(143, 16, altResource, this);
    if (!g_recruitWindow)
        MemError();

    g_recruitWindow->m_recruitInfo = this;
    numberToBuy = 0;
    totalGold = 0;
    totalResources = 0;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%s %s",
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE], GetArmyName(monsterType));
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TITLE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", goldPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    if (altResource != const_no_resource) {
        sprintf(gText, "%d", resourcesPerTroop);
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        g_recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = RECRUIT_COST_RESOURCE_ICON_ID;
        msg.extra = altResource;
        g_recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = RECRUIT_TOTAL_RESOURCE_ICON_ID;
        msg.extra = altResource;
        g_recruitWindow->BroadcastMessage(msg);
    } else {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_COST_RESOURCE_ICON_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        g_recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_TOTAL_RESOURCE_ICON_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        g_recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        g_recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_TOTAL_RESOURCE_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        g_recruitWindow->BroadcastMessage(msg);
    }

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    // Visit occupied cards in reverse so the first stock pointer
    // remains selected when the window opens.
    for (i32 slot = RECRUIT_SLOT_COUNT - 1; slot >= 0; slot--) {
        if (g_recruitWindow->m_creatureWidgets[slot])
            Update(true, slot);
    }

    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET,
        widget::WIDGET_SET_STATUS, DIALOG_RETURN_CLOSE,
        widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    gpWindowManager->AddWindow(g_recruitWindow, APPEND_PRIORITY, true);

    g_recruitWindow->m_quantitySlider->SetResolution(maxAvail + 1);
    updateNeeded = 0;
    // Never read.
    // Open clears this flag even though no error path tests it.
    errorExit = 0;
    g_recruitWindow->m_acceptButton->enable(false);

    GetMonsterCost(monsterType, resCost);
    if (Era::selectingStock(this) ? !Era::stockLimit(this) :
        (*numAvail == 0 || gpCurPlayer->resources[GOLD] < resCost[GOLD])) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }

    hmnuRecruitSave = hmnuCurrent;
    KBChangeMenu(gDefaultMenu);

    id = 0x4000;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
        "recruitManager");

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }
    if (HasRecruitPresets())
        SetQuantity(gHDOptions.recruitAutoSetMax ? maxAvail : 1);
    return 0;
}

// Restore the menu that was active before recruitment.
void recruitUnit::Close()
{
    gpWindowManager->RemoveWindow(g_recruitWindow);
    delete g_recruitWindow;
    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
        DIALOG_RETURN_CLOSE, widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    // Open clears updateNeeded and the purchase handler never sets it.
    if (type == TOWN && updateNeeded && bInTownMainScreen) {
        gpTownManager->ResetStrips();
        gpTownManager->townBank->Update(true, false);
    }
    status = STATUS_INACTIVE;
    KBChangeMenu(hmnuRecruitSave);
}

// War machines use creature IDs in the dialog and artifact IDs in
// the hero's inventory. The two tables are inverses, including the
// reversed order of the First Aid Tent and Ammo Cart.
TArtifact SiegeMonsterToSiegeArtifact(TCreatureType siegeMon)
{
    switch (siegeMon) {
    case eCreatureCatapult:
        return eArtifactCatapult;
    case eCreatureBallista:
        return eArtifactBallista;
    case eCreatureFirstAidTent:
        return eArtifactFirstAidTent;
    case eCreatureAmmoCart:
        return eArtifactAmmoCart;
    default:
        return eArtifactNone;
    }
}

TCreatureType siege_artifact_to_creature(TArtifact engine)
{
    switch (engine) {
    case eArtifactCatapult:
        return eCreatureCatapult;
    case eArtifactBallista:
        return eCreatureBallista;
    case eArtifactFirstAidTent:
        return eCreatureFirstAidTent;
    case eArtifactAmmoCart:
        return eCreatureAmmoCart;
    default:
        return eCreatureNone;
    }
}

// Quantity is limited by stock, gold and the first other resource
// with a nonzero price. A siege engine is available only if the
// hero does not already have the corresponding artifact.
void recruitUnit::Update(bool new_monster, i32 slot)
{
    message msg;

    if (slot == -1)
        slot = selectedPosition;

    UpdateCost();

    sprintf(gText, "%s %s",
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
        GetArmyName(monsterType));
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TITLE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    numAvail = available[slot];
    if ((akCreatureTypeTraits[monsterType].attributes & creatureSiegeWeapon) && !Era::selectingStock(this)) {
        *numAvail = 1 - thisHero->HasArtifact(
            SiegeMonsterToSiegeArtifact(monsterType));
        if (*numAvail < 0)
            *numAvail = 0;
        sprintf(gText, "%d", *numAvail - numberToBuy);
    } else {
        sprintf(gText, "%d", *numAvail - numberToBuy);
    }
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_AVAILABLE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    // Dwellings (0x49E4E0 and 0x49E508) skips the division for a
    // free resource. The stock and the other price still limit the order.
    const playerData& buyer = gpGame->player[InformedPlayer()];
    i32 maxGold = !goldPerTroop && Era::plugins() ? INT_MAX : buyer.resources[GOLD] / goldPerTroop;
    if (Era::selectingStock(this)) {
        maxAvail = Era::stockLimit(this);
    } else if (altResource != const_no_resource) {
        i32 byResource = !resourcesPerTroop && Era::plugins() ? INT_MAX :
            buyer.resources[altResource] / resourcesPerTroop;
        maxAvail = maxGold < byResource ? maxGold : byResource;
    } else {
        maxAvail = maxGold;
    }
    if (maxAvail > *numAvail)
        maxAvail = *numAvail;
    numberToBuy = min(numberToBuy, maxAvail);

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
        g_recruitWindow->m_quantitySlider->enable(false);
    } else {
        g_recruitWindow->m_acceptButton->enable(numberToBuy != 0 && maxAvail > 0 && !view_only);
        g_recruitWindow->m_maximumButton->enable(maxAvail > 0 && !view_only);
        g_recruitWindow->m_quantitySlider->enable(maxAvail > 0 && !view_only);
    }

    if (new_monster) {
        g_recruitWindow->m_quantitySlider->SetResolution(maxAvail + 1);
        g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
    }

    sprintf(gText, "%d", numberToBuy);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_QUANTITY_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    totalGold = numberToBuy * goldPerTroop;
    sprintf(gText, "%d", totalGold);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TOTAL_GOLD_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", goldPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    if (altResource == const_no_resource)
        resourcesPerTroop = 0;
    totalResources = numberToBuy * resourcesPerTroop;
    sprintf(gText, "%d", totalResources);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TOTAL_RESOURCE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", resourcesPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_RESOURCE_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_COLOR;
    msg.codeY = RECRUIT_CREATURE_0_ID;
    msg.extra = gGamePalette->Palette[31];
    g_recruitWindow->BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_COLOR;
    msg.codeY = RECRUIT_CREATURE_1_ID;
    msg.extra = gGamePalette->Palette[31];
    g_recruitWindow->BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_COLOR;
    msg.codeY = RECRUIT_CREATURE_2_ID;
    msg.extra = gGamePalette->Palette[31];
    g_recruitWindow->BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_COLOR;
    msg.codeY = RECRUIT_CREATURE_3_ID;
    msg.extra = gGamePalette->Palette[31];
    g_recruitWindow->BroadcastMessage(msg);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_COLOR;
    msg.codeY = selectedPosition + RECRUIT_CREATURE_0_ID;
    msg.extra = gGamePalette->Palette[36];
    g_recruitWindow->BroadcastMessage(msg);
}

void recruitUnit::SetRolloverText(i32 codeY)
{
    switch (codeY) {
    case RECRUIT_MAXIMUM_ID:
        strcpy(gText, gRecruitHelp[0].Rollover);
        break;
    case RECRUIT_ACCEPT_ID:
        strcpy(gText, gRecruitHelp[1].Rollover);
        break;
    case RECRUIT_CANCEL_ID:
        strcpy(gText, gRecruitHelp[2].Rollover);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    g_recruitWindow->BroadcastMessage(MESSAGE_WIDGET,
        widget::WIDGET_SET_TEXT, RECRUIT_STATUS_ID, reinterpret_cast<intptr_t>(gText));
    g_recruitWindow->DrawWindow(false, RECRUIT_STATUS_BAR_ID,
        RECRUIT_STATUS_ID);
    gpWindowManager->UpdateScreen(g_recruitWindow->x + 8,
        g_recruitWindow->y + 370, 468, 18);
}

// A timeout and a network abort both close the dialog without
// committing the selected quantity.
i32 ExitRecruitUnit(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_CLOSE;
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// Left-click a different card to select it or the selected card to
// inspect it. Right-click previews any card without changing the order.
i32 recruitUnit::Main(message& msg)
{
    if (Era::screenInput(Era::RecruitScreen, msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (g_turnDuration.IsExpired()) {
        return ExitRecruitUnit(msg);
    }

    if (gbRemoteOn) {
        bool msgReceived = false;
        CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
        if (handler) {
            handler->CheckHandleNet(true, &msgReceived);
            if (msgReceived) {
                if (handler->GetAbortPopupMsg())
                    return ExitRecruitUnit(msg);
            }
        }
    }

    u32 curTime = GameTime::Get();
    if (static_cast<i32>(
            curTime - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0) {
        i32 elapsed = curTime - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(DELAY, elapsed);

        const TCreatureType mon_type[RECRUIT_SLOT_COUNT] = {
            MonType1, MonType2, MonType3, MonType4
        };
        for (i32 slot = 0; slot < RECRUIT_SLOT_COUNT; slot++) {
            if (g_recruitWindow->m_creatureWidgets[slot]) {
                if (IsSiegeWeapon(mon_type[slot]))
                    g_recruitWindow->m_creatureWidgets[slot]
                        ->NextRandomSiegeEngineFrame();
                else
                    g_recruitWindow->m_creatureWidgets[slot]
                        ->NextRandomFrame();
            }
        }
        g_recruitWindow->DrawWindow(true);
    }

    i32 exitFlag = 0;
    i32 rightClick;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        rightClick = 1;
    } else {
        rightClick = 0;
    }
    // Keys 1 to 4 pick the creature cards.
    if (msg.id == MESSAGE_KEY_DOWN && HasRecruitPresets()
        && msg.codeX >= KEYCODE_1 && msg.codeX < KEYCODE_1 + RECRUIT_SLOT_COUNT) {
        const i32 card = msg.codeX - KEYCODE_1;
        if (card != selectedPosition
            && g_recruitWindow->GetWidget(RECRUIT_CREATURE_0_ID + card)) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SELECT;
            msg.codeY = RECRUIT_CREATURE_0_ID + card;
            msg.qualifier = 0;
        }
    }
    // Another card keeps the chosen count.
    const i32 previousCount = numberToBuy;
    const i32 previousPosition = selectedPosition;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case RECRUIT_QUANTITY_ID:
                if (rightClick)
                    break;
                msg.codeX = widget::WIDGET_GET_TEXT;
                g_recruitWindow->BroadcastMessage(msg);
                numberToBuy = atoi(reinterpret_cast<const char*>(msg.extra));
                if (numberToBuy < 0)
                    numberToBuy = 0;
                if (numberToBuy > maxAvail)
                    numberToBuy = maxAvail;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                Update(false, -1);
                break;

            case RECRUIT_CREATURE_0_ID:
                if (selectedPosition != 0 && !rightClick) {
                    selectedPosition = 0;
                    monsterType = MonType1;
                    numberToBuy = 0;
                    g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                    g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                    Update(true, 0);
                } else {
                    TViewArmyWindow view_army_window(
                        MonType1, VIEW_ARMY_X, VIEW_CREATURE_Y, !rightClick);
                    if (rightClick)
                        view_army_window.QuickView();
                    else
                        view_army_window.DoModal();
                }
                break;

            case RECRUIT_CREATURE_1_ID:
                if (selectedPosition != 1 && !rightClick) {
                    selectedPosition = 1;
                    monsterType = MonType2;
                    numberToBuy = 0;
                    g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                    g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                    Update(true, 1);
                } else {
                    TViewArmyWindow view_army_window(
                        MonType2, VIEW_ARMY_X, VIEW_CREATURE_Y, !rightClick);
                    if (rightClick)
                        view_army_window.QuickView();
                    else
                        view_army_window.DoModal();
                }
                break;

            case RECRUIT_CREATURE_2_ID:
                if (selectedPosition != 2 && !rightClick) {
                    selectedPosition = 2;
                    monsterType = MonType3;
                    numberToBuy = 0;
                    g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                    g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                    Update(true, 2);
                } else {
                    TViewArmyWindow view_army_window(
                        MonType3, VIEW_ARMY_X, VIEW_CREATURE_Y, !rightClick);
                    if (rightClick)
                        view_army_window.QuickView();
                    else
                        view_army_window.DoModal();
                }
                break;

            case RECRUIT_CREATURE_3_ID:
                if (selectedPosition != 3 && !rightClick) {
                    selectedPosition = 3;
                    monsterType = MonType4;
                    numberToBuy = 0;
                    g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                    g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                    Update(true, 3);
                } else {
                    TViewArmyWindow view_army_window(
                        MonType4, VIEW_ARMY_X, VIEW_CREATURE_Y, !rightClick);
                    if (rightClick)
                        view_army_window.QuickView();
                    else
                        view_army_window.DoModal();
                }
                break;
            }
            if (HasRecruitPresets() && selectedPosition != previousPosition)
                SetQuantity(max(previousCount, 1));
            g_recruitWindow->DrawWindow(true);
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case RECRUIT_MAXIMUM_ID:
                if (rightClick)
                    break;
                numberToBuy = HasRecruitPresets() && numberToBuy == maxAvail
                    ? min(1, maxAvail) : maxAvail;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                Update(false, -1);
                g_recruitWindow->DrawWindow(true);
                break;

            case RECRUIT_CANCEL_ID:
                if (rightClick)
                    break;
                numberToBuy = 0;
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                exitFlag = 1;
                break;

            case RECRUIT_ACCEPT_ID:
                if (rightClick)
                    break;
                if (numberToBuy == 0 && MonType2 == eCreatureNone) {
                    exitFlag = 1;
                    break;
                }

                if (Era::selectingStock(this)) {
                    if (numberToBuy < 0 || numberToBuy > Era::stockLimit(this))
                        break;
                } else if (akCreatureTypeTraits[monsterType].attributes
                    & creatureSiegeWeapon) {
                    if (thisHero->get_number_in_backpack(true) + numberToBuy
                        > HERO_BACKPACK_CAPACITY) {
                        NormalDialog((*GameText)[GENERAL_TEXT_RECRUIT_BACKPACK_FULL],
                                     NORMAL_DIALOG_DEFAULT);
                        exitFlag = 0;
                        break;
                    }

                    for (i32 i = 0; i < numberToBuy; i++) {
                        if (monsterType == eCreatureBallista) {
                            thisHero->GiveArtifact(eArtifactBallista);
                        } else if (monsterType == eCreatureFirstAidTent) {
                            thisHero->GiveArtifact(eArtifactFirstAidTent);
                        } else if (monsterType == eCreatureAmmoCart) {
                            thisHero->GiveArtifact(eArtifactAmmoCart);
                        }
                    }
                } else if (currArmyGroup->CanJoin(monsterType)) {
                    currArmyGroup->Add(monsterType, numberToBuy);
                } else {
                    if (bCurrArmyGroupIsTownGarrison) {
                        NormalDialog((*GameText)[GENERAL_TEXT_RECRUIT_GARRISON_FULL],
                                     NORMAL_DIALOG_DEFAULT);
                    } else {
                        NormalDialog(format_string(
                            (*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                            GetArmyName(monsterType, numberToBuy)).c_str(),
                            NORMAL_DIALOG_DEFAULT);
                    }
                    break;
                }

                if (!Era::selectingStock(this)) {
                    gpCurPlayer->resources[GOLD] -= numberToBuy * goldPerTroop;
                    if (altResource != const_no_resource)
                        gpCurPlayer->resources[altResource] -= numberToBuy * resourcesPerTroop;
                }
                *numAvail -= static_cast<i16>(numberToBuy);
                numberToBuy = 0;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);

                if (MonType2 == eCreatureNone || type == TOWN)
                    exitFlag = 1;
                // ERA removes the early exit at 0x5510B1. It redraws
                // the offer before closing at 0x5510FA. Only a purchase
                // on the map updates the adventure panel (0x49E398).
                if (!exitFlag || Era::plugins()) {
                    Update(true, selectedPosition);
                    if (type != TOWN && !Era::selectingStock(this))
                        gpAdvManager->UpdBottomView(true, true, true);
                    g_recruitWindow->DrawWindow(true);
                }
                break;
            }
            break;
        }
        if (exitFlag == 1) {
            msg.id = MESSAGE_EXECUTIVE;
            msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY == gpWindowManager->lastHover)
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->lastHover = msg.codeY;
        SetRolloverText(msg.codeY);
        break;
    }

    return MESSAGE_DISPATCH_CONSUME;
}

// The dialog has room for gold and one other resource per creature.
void recruitUnit::UpdateCost()
{
    i32 resCost[NUM_RESOURCES];
    GetMonsterCost(monsterType, resCost);
    goldPerTroop = resCost[GOLD];

    i32 i;
    for (i = 0; i < GOLD; i++) {
        if (resCost[i] != 0)
            break;
    }
    if (i < GOLD) {
        altResource = i;
        resourcesPerTroop = resCost[altResource];
    } else {
        altResource = const_no_resource;
        resourcesPerTroop = 0;
    }
}

// An army purchase adds creatures directly to the supplied group.
recruitUnit::recruitUnit(armyGroup* newGroup, bool bGroupIsTownGarrison,
    TCreatureType _MonType1, i16* _numMon1,
    TCreatureType _MonType2, i16* _numMon2,
    TCreatureType _MonType3, i16* _numMon3,
    TCreatureType _MonType4, i16* _numMon4)
{
    type = -1;
    view_only = false;
    bInTownMainScreen = 0;
    thisHero = NULL;
    currArmyGroup = newGroup;
    bCurrArmyGroupIsTownGarrison = bGroupIsTownGarrison;
    monsterType = _MonType1;
    numAvail = _numMon1;
    selectedPosition = 0;
    MonType1 = _MonType1;
    MonType2 = _MonType2;
    MonType3 = _MonType3;
    MonType4 = _MonType4;
    available[0] = _numMon1;
    available[1] = _numMon2;
    available[2] = _numMon3;
    available[3] = _numMon4;
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

// A war machine purchase gives an artifact to the hero.
recruitUnit::recruitUnit(hero* _thisHero,
    TCreatureType _MonType1, i16* _numMon1,
    TCreatureType _MonType2, i16* _numMon2,
    TCreatureType _MonType3, i16* _numMon3,
    TCreatureType _MonType4, i16* _numMon4)
{
    type = -1;
    view_only = false;
    bInTownMainScreen = 0;
    thisHero = _thisHero;
    currArmyGroup = NULL;
    bCurrArmyGroupIsTownGarrison = false;
    monsterType = _MonType1;
    numAvail = _numMon1;
    selectedPosition = 0;
    MonType1 = _MonType1;
    MonType2 = _MonType2;
    MonType3 = _MonType3;
    MonType4 = _MonType4;
    available[0] = _numMon1;
    available[1] = _numMon2;
    available[2] = _numMon3;
    available[3] = _numMon4;
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

// Upgrading a dwelling adds a choice without adding stock. Either
// purchase debits the same population counter.
//
//   card 0   upgraded creature  ---+
//                                   +--> population[newDwellingIndex]
//   card 1   basic creature     ---+
recruitUnit::recruitUnit(town* newTown, i32 newDwellingIndex, i32 bInInTownMainScreen)
{
    bInTownMainScreen = bInInTownMainScreen;
    type = TOWN;
    thisHero = NULL;
    monsterType = gDwellingType[newTown->townType][newDwellingIndex];
    numAvail = &newTown->population[newDwellingIndex];
    currArmyGroup = &newTown->get_army();
    bCurrArmyGroupIsTownGarrison = true;
    view_only = newTown->playerOwner != giCurPlayer;
    selectedPosition = 0;
    MonType1 = monsterType;
    MonType2 = eCreatureNone;
    MonType3 = eCreatureNone;
    MonType4 = eCreatureNone;
    available[0] = numAvail;
    available[1] = NULL;
    available[2] = NULL;
    available[3] = NULL;
    if (newDwellingIndex >= kNumCreatureTypesPerTown) {
        MonType2 = gDwellingType[newTown->townType][newDwellingIndex - kNumCreatureTypesPerTown];
        available[1] = numAvail;
    }
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

TRecruitQuickWindow::TRecruitQuickWindow(i32 x2, i32 y2)
    : heroWindow(x2, y2, RECRUIT_QUICK_WIDTH, RECRUIT_QUICK_HEIGHT,
                 SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(49);
}

TRecruitQuickWindow::~TRecruitQuickWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void QuickViewRecruit(town* newTown, i32 newDwellingIndex)
{
    TCreatureType MonType = gDwellingType[newTown->townType][newDwellingIndex];
    i16* numMon = &newTown->population[newDwellingIndex];
    QuickViewRecruit(MonType, numMon);
}

// The high-resolution layout opens it 20 pixels further left and 80 lower
// on the canvas.
void QuickViewRecruit(TCreatureType MonType, i16* numMon)
{
    const bool highResolution = gScreen.highResolutionLayout;
    QuickViewRecruit(MonType, numMon,
                     gScreen.originX + (highResolution ? 336 : 356),
                     gScreen.originY + (highResolution ? 96 : 16));
}

void QuickViewRecruit(TCreatureType MonType, i16* numMon, i32 x, i32 y)
{
    i32 MonCost;
    i32 ResCost;
    i32 altResource = 0;
    i32 resourceX = 0;
    i32 resCost[NUM_RESOURCES];
    i32 i;
    message msg;
    TRecruitQuickWindow* recruitWindow;

    GetMonsterCost(MonType, resCost);
    MonCost = resCost[GOLD];
    for (i = 0; i < GOLD; i++) {
        if (resCost[i] != 0)
            break;
    }
    if (i < GOLD) {
        altResource = i;
        ResCost = resCost[altResource];
        resourceX = 0;
    } else {
        altResource = const_no_resource;
        ResCost = 0;
        resourceX = 24;
    }

    recruitWindow = new TRecruitQuickWindow(x, y);
    if (!recruitWindow)
        MemError();

    recruitWindow->AddWidget(
        new bitmapBorder(0, 0, 161, 324, 0,
            "crtoinfo.pcx",
            widget::BITMAP_BORDER), APPEND_PRIORITY);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    recruitWindow->BroadcastMessage(msg);

    recruitWindow->AddWidget(new textWidget(0, 20, 161, 20,
        GetArmyName(MonType),
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_CREATURE_NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED), APPEND_PRIORITY);

    recruitWindow->AddWidget(new bitmapBorder(30, 44, 100, 130,
        RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->get_creature_alignment(MonType) + 1],
        widget::BITMAP_BORDER), APPEND_PRIORITY);
    iconWidget* creature = new iconWidget(30, 44, 100, 130,
        RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[MonType].m_sprite_name,
        0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE);
    recruitWindow->AddWidget(creature, APPEND_PRIORITY);
    Era::animateView(creature, MonType);

    sprintf(gText,
        "%s %d",
        (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL], *numMon);
    recruitWindow->AddWidget(new textWidget(30, 182, 100, 17, gText,
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED), APPEND_PRIORITY);
    recruitWindow->AddWidget(new textWidget(32, 218, 96, 19,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED), APPEND_PRIORITY);

    recruitWindow->AddWidget(new iconWidget(
        resourceX + 40, 238, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        RECRUIT_COST_GOLD_ICON_ID,
        "resource.def",
        GOLD), APPEND_PRIORITY);
    recruitWindow->AddWidget(new iconWidget(
        90, 238, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        RECRUIT_COST_RESOURCE_ICON_ID,
        "resource.def",
        GOLD), APPEND_PRIORITY);
    recruitWindow->AddWidget(new textWidget(
        resourceX + (Era::plugins() ? 36 : 40), 273, Era::plugins() ? 40 : 32, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED), APPEND_PRIORITY);
    recruitWindow->AddWidget(new textWidget(90, 273, 32, 17,
        "",
        "smalfont.fnt",
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED), APPEND_PRIORITY);

    sprintf(gText,
        "%d",
        MonCost);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    recruitWindow->BroadcastMessage(msg);

    if (altResource != const_no_resource) {
        sprintf(gText,
            "%d",
            ResCost);
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = RECRUIT_COST_RESOURCE_ICON_ID;
        msg.extra = altResource;
        recruitWindow->BroadcastMessage(msg);
    } else {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_COST_RESOURCE_ICON_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        recruitWindow->BroadcastMessage(msg);

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        recruitWindow->BroadcastMessage(msg);
    }

    gpWindowManager->DoQuickView(recruitWindow);
}

// The recruit-all window of the HD edition.
//
//   +--------------------------------------------+
//   |                  Recruit                   |
//   |  +--------+  +--------+  +--------+        |   one 108-pixel column
//   |  |creature|  |creature|  |creature|  ...   |   per built level,
//   |  +--------+  +--------+  +--------+        |   lowest level left
//   |  {left} [n]  {left} [n]  {left} [n]        |
//   |  [==slider]  [==slider]  [==slider]        |
//   |  [min][max]  [min][max]  [min][max]        |
//   |  cost        cost        cost              |
//   |            total of each resource          |
//   |        [Maximum] [Recruit] [Cancel]        |
//   |  status line                               |
//   +--------------------------------------------+
namespace {

enum ERecruitAllWidgetId {
    RECRUIT_ALL_ACCEPT_ID = 1,
    RECRUIT_ALL_CANCEL_ID = 2,
    RECRUIT_ALL_MAXIMUM_ID = 3,
    RECRUIT_ALL_BACKGROUND_0_ID = 10,
    RECRUIT_ALL_CREATURE_0_ID = 20,
    RECRUIT_ALL_COUNT_0_ID = 30,
    RECRUIT_ALL_SLIDER_0_ID = 40,
    RECRUIT_ALL_MINIMUM_0_ID = 50,
    RECRUIT_ALL_MAXIMUM_0_ID = 60,
    RECRUIT_ALL_FRAME_0_ID = 70,
    RECRUIT_ALL_TOTAL_ICON_0_ID = 100,
    RECRUIT_ALL_TOTAL_0_ID = 110,
    RECRUIT_ALL_TITLE_ID = 120,
    RECRUIT_ALL_STATUS_ID = 777,
    RECRUIT_ALL_COST_ICON_0_ID = 1000,
    RECRUIT_ALL_COST_0_ID = 1100,
    RECRUIT_ALL_LEFT_0_ID = 1110,
    RECRUIT_ALL_BOX_ID = 1200,
    RECRUIT_ALL_DIALOG_FRAME_ID = 2000
};

// The row of gRecruitHelp for the Maximum button.
enum { RECRUIT_HELP_MAXIMUM = 0 };

class TRecruitAllWindow : public CAdvPopup {
public:
    TRecruitAllWindow(town* recruitTown);
    virtual ~TRecruitAllWindow();

    bool HasDwellings() const { return m_builtLevels > 0; }
    // Show the window; true when Recruit closed it.
    bool Run();
    // Buy the planned creatures into the army, highest level first.
    bool Recruit(armyGroup& army);

    virtual i32 WindowHandler(message& msg);

private:
    // A column is as wide as the creature's picture. Its frame stands one
    // pixel out on every side:
    //
    //        +------ 100 ------+  8  +---
    //     64 |                 |     |
    //        |    creature     |     |
    //    195 | left   | number |     |
    //    221 | ==== slider === |     |
    //    241 | min    |    max |     |
    //    278 | icon       icon |     |
    //    313 | cost       cost |     |
    //        +-----------------+     +---
    enum ELayout {
        HEIGHT = 512,
        SIDE_MARGIN = 22,
        CREATURE_WIDTH = 100,
        CREATURE_HEIGHT = 130,
        COLUMN_GAP = 8,
        COLUMN_PITCH = CREATURE_WIDTH + COLUMN_GAP,
        HALF_COLUMN = CREATURE_WIDTH / 2,
        COLUMNS_Y = 64,
        // The height of the frame's picture, BuyAllBk.pcx (102 x 270).
        COLUMN_FRAME_HEIGHT = 270,
        NUMBERS_Y = 195,
        NUMBERS_HEIGHT = 24,
        LIMIT_BUTTONS_Y = 241,
        // What a level's cost shows: gold and one other resource.
        COST_RESOURCES = 2,
        COST_GAP = 12,
        COST_PITCH = RESOURCE_ICON_SIZE + COST_GAP,
        TOTALS_Y = 332,
        // The total's number may be wider than its icon.
        TOTAL_TEXT_MARGIN = 16,
        BUTTON_GAP = 16,
        BUTTON_PITCH = DIALOG_BUTTON_WIDTH + BUTTON_GAP,
        STATUS_MARGIN = 8,
        // The buffer of a typed number: six digits and their end.
        NUMBER_BUFFER_SIZE = 7
    };

    struct TLevel {
        bool built;
        TCreatureType basic;
        TCreatureType upgraded;
        TCreatureType chosen;
        // The price of the chosen creature.
        i32 cost[NUM_RESOURCES];
        i32 dwelling;
        i32 pool;
        i32 count;
        // The resources the dwelling's own creature costs, gold first.
        i32 costResources[COST_RESOURCES];
        i32 costResourceCount;
    };

    const i32* Cost(i32 level) const;
    // The most this level can take next to the rest of the plan.
    i32 MaximumFor(i32 level) const;
    void SetCount(i32 level, i32 count);
    void SetCreature(i32 level, TCreatureType creature);
    void FillFromTop();
    void AddLevelWidgets(i32 level, i32 x);
    void AddTotalWidgets();
    void AddButton(i32 x, i32 y, i32 id, const char* image, i32 hotkey);
    // Bring every text, slider and button up to date with the plan.
    void Refresh();
    void OnSliderMoved();
    void OnCountTyped(i32 level);
    virtual i32 OnWidgetDeselect(i32 id, bool& bExitFlag);
    virtual textWidget* GetRolloverWidget();

    static void SliderMoved(i32 state, heroWindow* window);

    town* m_town;
    TLevel m_level[kNumCreatureTypesPerTown];
    i32 m_builtLevels;
    // The treasury left after the plan, and the plan's total cost.
    i32 m_left[NUM_RESOURCES];
    i32 m_total[NUM_RESOURCES];
    // The resources of the totals row, gold first.
    i32 m_totalResources[NUM_RESOURCES];
    i32 m_totalResourceCount;
    slider* m_slider[kNumCreatureTypesPerTown];
    iconWidget* m_creature[kNumCreatureTypesPerTown];
    textWidget* m_status;
    bool m_accepted;
    u32 m_nextFrame;
};

TRecruitAllWindow::TRecruitAllWindow(town* recruitTown)
    : CAdvPopup(0, 0, 0, HEIGHT, SAVEBACK | DROP_SHADOW),
      m_town(recruitTown), m_builtLevels(0), m_totalResourceCount(0),
      m_status(NULL), m_accepted(false), m_nextFrame(0)
{
    playerData* local = gpGame->GetLocalPlayer();
    i32 resource;
    for (resource = 0; resource < NUM_RESOURCES; ++resource) {
        m_left[resource] = local->resources[resource];
        m_total[resource] = 0;
    }
    i32 level;
    for (level = 0; level < kNumCreatureTypesPerTown; ++level) {
        TLevel& entry = m_level[level];
        entry.dwelling = m_town->HasBuilding(DWELLING_0_UPG_ID + level, true)
            ? level + kNumCreatureTypesPerTown : level;
        entry.built = m_town->HasBuilding(DWELLING_0_ID + entry.dwelling, false);
        entry.basic = gDwellingType[m_town->townType][level];
        entry.upgraded = gDwellingType[m_town->townType][entry.dwelling];
        entry.chosen = entry.upgraded;
        GetMonsterCost(entry.chosen, entry.cost);
        entry.pool = m_town->population[entry.dwelling];
        entry.count = 0;
        entry.costResourceCount = 0;
        for (resource = NUM_RESOURCES - 1; resource >= 0; --resource) {
            if (akCreatureTypeTraits[entry.upgraded].cost[resource] != 0
                && entry.costResourceCount < COST_RESOURCES)
                entry.costResources[entry.costResourceCount++] = resource;
        }
        m_slider[level] = NULL;
        m_creature[level] = NULL;
        if (entry.built)
            ++m_builtLevels;
    }
    // The plan starts with the most of each level, highest first.
    for (level = kNumCreatureTypesPerTown - 1; level >= 0; --level)
        SetCount(level, MaximumFor(level));
    if (!m_builtLevels)
        return;

    // At least two columns wide, a little above the middle of the screen.
    width = max(m_builtLevels, 2) * COLUMN_PITCH - COLUMN_GAP + 2 * SIDE_MARGIN;
    x = CenteredPopupX(width);
    y = CenteredPopupY(height) - 16;
    Widgets.reserve(200);
    AddDialogBoxFrame(*this, RECRUIT_ALL_DIALOG_FRAME_ID,
                      gpGame->GetLocalPlayerGamePos(), true);

    textWidget* title = new textWidget(
        0, 0, width, COLUMNS_Y, (*GameText)[GENERAL_TEXT_RECRUIT_TITLE], "bigfont.fnt",
        font::PRIMARY, RECRUIT_ALL_TITLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    Widgets.push_back(title);
    AddWidget(title, APPEND_PRIORITY);

    // A single column stands in the middle of a two-column window.
    const i32 firstX = (m_builtLevels == 1 ? COLUMN_PITCH / 2 : 0) + SIDE_MARGIN;
    i32 column = 0;
    for (level = 0; level < kNumCreatureTypesPerTown; ++level) {
        if (!m_level[level].built)
            continue;
        AddLevelWidgets(level, firstX + column * COLUMN_PITCH);
        ++column;
    }
    AddTotalWidgets();

    const i32 buttonX = (width - (2 * BUTTON_PITCH + DIALOG_BUTTON_WIDTH)) / 2;
    const i32 buttonY = height - 80;
    const bool ownTurn = local == gpCurPlayer;
    AddButton(buttonX, buttonY, RECRUIT_ALL_MAXIMUM_ID, "ircbtns.def", KEYCODE_M);
    AddButton(buttonX + BUTTON_PITCH, buttonY, RECRUIT_ALL_ACCEPT_ID, "IBY6432.def",
              KEYCODE_ENTER);
    AddButton(buttonX + 2 * BUTTON_PITCH, buttonY, RECRUIT_ALL_CANCEL_ID, "ICN6432.def",
              KEYCODE_ESCAPE);
    i32 pool = 0;
    for (level = 0; level < kNumCreatureTypesPerTown; ++level)
        pool += m_level[level].built ? m_level[level].pool : 0;
    GetWidget(RECRUIT_ALL_MAXIMUM_ID)->enable(ownTurn && pool > 0);

    m_status = AddStatusLine(*this, STATUS_MARGIN,
                             height - STATUS_BAR_HEIGHT - STATUS_MARGIN,
                             width - 2 * STATUS_MARGIN, RECRUIT_ALL_STATUS_ID);

    Refresh();
}

TRecruitAllWindow::~TRecruitAllWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TRecruitAllWindow::AddButton(i32 buttonX, i32 buttonY, i32 id,
                                  const char* image, i32 hotkey)
{
    bitmapBorder* box = new bitmapBorder(
        buttonX - 1, buttonY - 1, BUTTON_BOX_WIDTH, TALL_BUTTON_BOX_HEIGHT,
        RECRUIT_ALL_BOX_ID + id, "box64x32.pcx", widget::BITMAP_BORDER);
    Widgets.push_back(box);
    AddWidget(box, APPEND_PRIORITY);
    button* control = new button(buttonX, buttonY, 0, 0, id, image,
                                 button::eButtonNormal, button::eButtonSelected,
                                 false, hotkey);
    control->FitToImage();
    Widgets.push_back(control);
    AddWidget(control, APPEND_PRIORITY);
}

// A column: the frame, the creature on the town's background, the
// number left and the number to buy, the slider, the minimum and
// maximum buttons and the cost of one or two resources.
void TRecruitAllWindow::AddLevelWidgets(i32 level, i32 columnX)
{
    TLevel& entry = m_level[level];
    std::vector<widget*> added;
    added.push_back(new bitmapBorder(
        columnX - 1, COLUMNS_Y - 1, CREATURE_WIDTH + 2, COLUMN_FRAME_HEIGHT,
        RECRUIT_ALL_FRAME_0_ID + level, "BuyAllBk.pcx", widget::BITMAP_BORDER));
    added.push_back(new bitmapBorder(
        columnX, COLUMNS_Y, CREATURE_WIDTH, CREATURE_HEIGHT,
        RECRUIT_ALL_BACKGROUND_0_ID + level,
        CreatureBackgroundNames[m_town->townType + 1], widget::BITMAP_BORDER));
    m_creature[level] = new iconWidget(
        columnX, COLUMNS_Y, CREATURE_WIDTH, CREATURE_HEIGHT,
        RECRUIT_ALL_CREATURE_0_ID + level,
        akCreatureTypeTraits[entry.chosen].m_sprite_name, 0, cs_wait, false, 0,
        widget::ICON_WIDGET_CREATURE);
    added.push_back(m_creature[level]);
    textWidget* left = new textWidget(
        columnX, NUMBERS_Y, 51, NUMBERS_HEIGHT, "", "smalfont.fnt", font::PRIMARY,
        RECRUIT_ALL_LEFT_0_ID + level,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    left->set_help_text((*GameText)[GENERAL_TEXT_RECRUIT_AVAILABLE_LABEL], NULL,
                        false);
    added.push_back(left);
    added.push_back(new textEntryWidget(
        columnX + HALF_COLUMN, NUMBERS_Y, 52, NUMBERS_HEIGHT, NUMBER_BUFFER_SIZE, "0",
        "medfont.fnt", font::PRIMARY,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, NULL, 0,
        RECRUIT_ALL_COUNT_0_ID + level, widget::NULL_WIDGET,
        textEntryWidget::READ_TYPE_INSET, 0, 0));
    m_slider[level] = new slider(
        columnX + 2, 221, 96, SLIDER_FRAME_SIZE, RECRUIT_ALL_SLIDER_0_ID + level, entry.pool + 1,
        SliderMoved, slider::BROWN);
    added.push_back(m_slider[level]);
    button* minimum = new button(columnX, LIMIT_BUTTONS_Y, 0, 0,
                                 RECRUIT_ALL_MINIMUM_0_ID + level, "ircmi.def");
    minimum->FitToImage();
    minimum->set_help_text("0", NULL, false);
    added.push_back(minimum);
    button* maximum = new button(columnX + HALF_COLUMN, LIMIT_BUTTONS_Y, 0, 0,
                                 RECRUIT_ALL_MAXIMUM_0_ID + level, "ircma.def");
    maximum->FitToImage();
    maximum->set_help_text(gRecruitHelp[RECRUIT_HELP_MAXIMUM].Rollover, NULL, false);
    added.push_back(maximum);
    for (i32 i = 0; i < entry.costResourceCount; ++i) {
        const i32 offset = entry.costResourceCount == COST_RESOURCES
            ? i * COST_PITCH + COST_GAP : (CREATURE_WIDTH - RESOURCE_ICON_SIZE) / 2;
        added.push_back(new iconWidget(
            columnX + offset, 278, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
            RECRUIT_ALL_COST_ICON_0_ID + level * COST_RESOURCES + i,
            "resource.def", entry.costResources[i]));
        added.push_back(new textWidget(
            columnX + offset - COST_GAP, 313, RESOURCE_ICON_SIZE + 2 * COST_GAP, 20,
            "", "smalfont.fnt", font::PRIMARY,
            RECRUIT_ALL_COST_0_ID + level * COST_RESOURCES + i,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    }
    for (size_t next = 0; next < added.size(); ++next) {
        Widgets.push_back(added[next]);
        AddWidget(added[next], APPEND_PRIORITY);
    }
    m_creature[level]->set_help_text(GetArmyName(entry.chosen), NULL, true);
}

// One icon and number per resource that some column costs, gold first,
// centred under the columns.
void TRecruitAllWindow::AddTotalWidgets()
{
    i32 resource;
    for (resource = NUM_RESOURCES - 1; resource >= 0; --resource) {
        for (i32 level = 0; level < kNumCreatureTypesPerTown; ++level) {
            const TLevel& entry = m_level[level];
            if (entry.built
                && akCreatureTypeTraits[entry.upgraded].cost[resource] != 0) {
                m_totalResources[m_totalResourceCount++] = resource;
                break;
            }
        }
    }
    const i32 lineHeight = smallFont->fs.height * 3 / 2;
    i32 iconX = (width - (m_totalResourceCount * COST_PITCH - COST_GAP)) / 2;
    for (i32 i = 0; i < m_totalResourceCount; ++i) {
        widget* icon = new iconWidget(
            iconX, lineHeight + TOTALS_Y, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
            RECRUIT_ALL_TOTAL_ICON_0_ID + i,
            "resource.def", m_totalResources[i]);
        widget* total = new textWidget(
            iconX - TOTAL_TEXT_MARGIN, lineHeight + TOTALS_Y + RESOURCE_ICON_SIZE,
            RESOURCE_ICON_SIZE + 2 * TOTAL_TEXT_MARGIN, 32,
            "", "smalfont.fnt", font::PRIMARY,
            RECRUIT_ALL_TOTAL_0_ID + i,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        Widgets.push_back(icon);
        AddWidget(icon, APPEND_PRIORITY);
        Widgets.push_back(total);
        AddWidget(total, APPEND_PRIORITY);
        iconX += COST_PITCH;
    }
}

const i32* TRecruitAllWindow::Cost(i32 level) const
{
    return m_level[level].cost;
}

i32 TRecruitAllWindow::MaximumFor(i32 level) const
{
    const TLevel& entry = m_level[level];
    if (!entry.built)
        return 0;
    const i32* cost = Cost(level);
    i32 most = entry.pool;
    for (i32 resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (cost[resource] > 0)
            most = min(most, (m_left[resource] + cost[resource] * entry.count)
                                 / cost[resource]);
    }
    return max(most, 0);
}

void TRecruitAllWindow::SetCount(i32 level, i32 count)
{
    TLevel& entry = m_level[level];
    if (!entry.built)
        return;
    count = max(0, min(count, MaximumFor(level)));
    const i32* cost = Cost(level);
    for (i32 resource = 0; resource < NUM_RESOURCES; ++resource) {
        const i32 change = cost[resource] * (count - entry.count);
        m_left[resource] -= change;
        m_total[resource] += change;
    }
    entry.count = count;
}

// The other creature of the level keeps the count as far as the
// treasury allows.
void TRecruitAllWindow::SetCreature(i32 level, TCreatureType creature)
{
    TLevel& entry = m_level[level];
    const i32 count = entry.count;
    SetCount(level, 0);
    entry.chosen = creature;
    GetMonsterCost(creature, entry.cost);
    SetCount(level, count);
    iconWidget* icon = m_creature[level];
    icon->SetSprite(akCreatureTypeTraits[creature].m_sprite_name);
    icon->set_help_text(GetArmyName(creature), NULL, true);
}

// From the highest level down, the first level below its most and every
// level under it take their most; when all are full, all are emptied.
void TRecruitAllWindow::FillFromTop()
{
    i32 level;
    for (level = kNumCreatureTypesPerTown - 1; level >= 0; --level) {
        if (m_level[level].built && m_level[level].count < MaximumFor(level))
            break;
    }
    if (level < 0) {
        for (level = kNumCreatureTypesPerTown - 1; level >= 0; --level)
            SetCount(level, 0);
        return;
    }
    for (; level >= 0; --level)
        SetCount(level, MaximumFor(level));
}

void TRecruitAllWindow::Refresh()
{
    i32 total = 0;
    i32 level;
    for (level = 0; level < kNumCreatureTypesPerTown; ++level) {
        const TLevel& entry = m_level[level];
        if (!entry.built)
            continue;
        total += entry.count;
        const i32 most = MaximumFor(level);
        sprintf(gText, "{%d}", entry.pool - entry.count);
        static_cast<textWidget*>(GetWidget(RECRUIT_ALL_LEFT_0_ID + level))
            ->SetText(gText);
        sprintf(gText, "%d", entry.count);
        textEntryWidget* count =
            static_cast<textEntryWidget*>(GetWidget(RECRUIT_ALL_COUNT_0_ID + level));
        if (!count->focus)
            count->SetText(gText);
        count->enable(most > 0);
        m_slider[level]->SetResolution(most + 1);
        m_slider[level]->SetState(entry.count);
        m_slider[level]->enable(most > 0 && gpGame->GetLocalPlayer() == gpCurPlayer);
        GetWidget(RECRUIT_ALL_MINIMUM_0_ID + level)->enable(most > 0 && entry.count > 0);
        GetWidget(RECRUIT_ALL_MAXIMUM_0_ID + level)->enable(most > entry.count);
        for (i32 i = 0; i < entry.costResourceCount; ++i) {
            sprintf(gText, "%d", Cost(level)[entry.costResources[i]] * entry.count);
            static_cast<textWidget*>(GetWidget(RECRUIT_ALL_COST_0_ID + level * COST_RESOURCES + i))
                ->SetText(gText);
        }
    }
    for (i32 i = 0; i < m_totalResourceCount; ++i) {
        sprintf(gText, "%d", m_total[m_totalResources[i]]);
        static_cast<textWidget*>(GetWidget(RECRUIT_ALL_TOTAL_0_ID + i))->SetText(gText);
    }
    GetWidget(RECRUIT_ALL_ACCEPT_ID)
        ->enable(total > 0 && gpGame->GetLocalPlayer() == gpCurPlayer);
}

// The slider that moved is the one that no longer shows its count.
void TRecruitAllWindow::SliderMoved(i32 state, heroWindow* window)
{
    static_cast<TRecruitAllWindow*>(window)->OnSliderMoved();
}

void TRecruitAllWindow::OnSliderMoved()
{
    for (i32 level = 0; level < kNumCreatureTypesPerTown; ++level) {
        if (m_slider[level] && m_slider[level]->currentState != m_level[level].count) {
            SetCount(level, m_slider[level]->currentState);
            break;
        }
    }
    Refresh();
    DrawWindow(true);
}

void TRecruitAllWindow::OnCountTyped(i32 level)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_GET_TEXT;
    msg.codeY = RECRUIT_ALL_COUNT_0_ID + level;
    BroadcastMessage(msg);
    SetCount(level, atoi(reinterpret_cast<const char*>(msg.extra)));
    Refresh();
    DrawWindow(true);
}

textWidget* TRecruitAllWindow::GetRolloverWidget()
{
    return m_status;
}

i32 TRecruitAllWindow::OnWidgetDeselect(i32 id, bool& bExitFlag)
{
    if (id >= RECRUIT_ALL_CREATURE_0_ID
        && id < RECRUIT_ALL_CREATURE_0_ID + kNumCreatureTypesPerTown) {
        const i32 level = id - RECRUIT_ALL_CREATURE_0_ID;
        const TLevel& entry = m_level[level];
        if (entry.basic != entry.upgraded) {
            SetCreature(level, entry.chosen == entry.upgraded ? entry.basic
                                                              : entry.upgraded);
            button::PlayClickSound();
        }
    } else if (id >= RECRUIT_ALL_MINIMUM_0_ID
               && id < RECRUIT_ALL_MINIMUM_0_ID + kNumCreatureTypesPerTown) {
        SetCount(id - RECRUIT_ALL_MINIMUM_0_ID, 0);
    } else if (id >= RECRUIT_ALL_MAXIMUM_0_ID
               && id < RECRUIT_ALL_MAXIMUM_0_ID + kNumCreatureTypesPerTown) {
        const i32 level = id - RECRUIT_ALL_MAXIMUM_0_ID;
        SetCount(level, MaximumFor(level));
    } else {
        switch (id) {
        case RECRUIT_ALL_MAXIMUM_ID:
            FillFromTop();
            break;
        case RECRUIT_ALL_ACCEPT_ID:
            m_accepted = true;
            bExitFlag = true;
            return 0;
        case RECRUIT_ALL_CANCEL_ID:
            bExitFlag = true;
            return 0;
        default:
            return 0;
        }
    }
    Refresh();
    DrawWindow(true);
    return 0;
}

i32 TRecruitAllWindow::WindowHandler(message& msg)
{
    if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT
        && msg.codeY >= RECRUIT_ALL_COUNT_0_ID
        && msg.codeY < RECRUIT_ALL_COUNT_0_ID + kNumCreatureTypesPerTown)
        OnCountTyped(msg.codeY - RECRUIT_ALL_COUNT_0_ID);
    const i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    const u32 now = GameTime::Get();
    if (static_cast<i32>(now - m_nextFrame) >= 0) {
        m_nextFrame = now + recruitUnit::DELAY;
        for (i32 level = 0; level < kNumCreatureTypesPerTown; ++level) {
            if (m_creature[level])
                m_creature[level]->NextRandomFrame();
        }
        DrawWindow(true);
    }
    return 0;
}

bool TRecruitAllWindow::Run()
{
    DoModal(false);
    return m_accepted;
}

bool TRecruitAllWindow::Recruit(armyGroup& army)
{
    playerData* local = gpGame->GetLocalPlayer();
    if (local != gpCurPlayer)
        return false;
    bool bought = false;
    for (i32 level = kNumCreatureTypesPerTown - 1; level >= 0; --level) {
        const TLevel& entry = m_level[level];
        if (!entry.built || entry.count <= 0
            || !army.AddToLargestStack(entry.chosen, entry.count))
            continue;
        const i32* cost = Cost(level);
        for (i32 resource = 0; resource < NUM_RESOURCES; ++resource)
            local->resources[resource] -= cost[resource] * entry.count;
        m_town->population[entry.dwelling] = static_cast<i16>(
            m_town->population[entry.dwelling] - entry.count);
        bought = true;
    }
    return bought;
}

} // namespace

bool RecruitAllFromTown(town* recruitTown, armyGroup* army)
{
    if (!recruitTown || recruitTown->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    TRecruitAllWindow window(recruitTown);
    if (!window.HasDwellings())
        return false;
    if (!window.Run() || !army)
        return false;
    return window.Recruit(*army);
}
