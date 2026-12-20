#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string.h>
#if defined(_MSC_VER)
#include <xutility>
#else
#include <algorithm>
#endif

#include "recruit.h"

#include "advmgr.h"
#include "armygrp.h"
#include "artifact.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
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
#include "slider.h"
#include "terrain.h"
#include "textntry.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "winmgr.h"

// Evidence: the Mac table of contents stores the window pointer
// directly. Its source name is inferred.
DATA(0x0069d5e8) static TRecruitWindow* g_recruitWindow;
DATA(0x0069d5f4) HMENU hmnuRecruitSave;

// The neutral backdrop comes first. Town alignments start at zero,
// so adding one also handles neutral creatures with alignment -1.
//
// Evidence: the Complete array and its ten strings precede the button
// sprites in recruit.obj. Dreamcast has the same order at 0x1ce660
// with nine backgrounds before Conflux was added.
DATA(0x0068290c) const char* CreatureBackgroundNames[kNumTownTypes + 1] = {
    "CrBkgNeu.pcx", "CrBkgCas.pcx", "CrBkgRam.pcx", "CrBkgTow.pcx",
    "CrBkgInf.pcx", "CrBkgNec.pcx", "CrBkgDun.pcx", "CrBkgStr.pcx",
    "CrBkgFor.pcx", "CrBkgEle.pcx"
};

// An upgrade charges only positive differences. Lower costs in one
// resource never offset higher costs in another.
VA(0x0054e750, 0x64)
DC_ADDRESS(0x118adc, 0x5a)
MAC_ADDRESS(0x14d19c, 0x70)
DC_LOC(157, 11)
void get_upgrade_cost(TCreatureType creature, TCreatureType upgrade, long amount,
                      long (&cost)[NUM_RESOURCES])
{
    short i;
    const int* toCost = akCreatureTypeTraits[upgrade].cost;
    const int* fromCost = akCreatureTypeTraits[creature].cost;

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (toCost[i] > fromCost[i])
            cost[i] = amount * (toCost[i] - fromCost[i]);
        else
            cost[i] = 0;
    }
}

VA(0x0054e7c0, 0x31)
DC_ADDRESS(0x118b38, 0x30)
MAC_ADDRESS(0x14d20c, 0x7c)
OD_ADDRESS(0x630620, 0x48)
DC_LOC(172, 7)
void GetMonsterCost(int monId, int (&resCost)[NUM_RESOURCES])
{
    int resource;
    MEMCPY(resCost, akCreatureTypeTraits[monId].cost,
           NUM_RESOURCES * sizeof(resCost[0]), resource);
}

VA(0x0054e800, 0x4F)
DC_ADDRESS(0x118b68, 0x4a)
MAC_ADDRESS(0x14d288, 0x88)
OD_ADDRESS(0x630680, 0x70)
DC_LOC(183, 6)
void RecruitSliderCallback(int state, heroWindow* parent_window)
{
    g_recruitWindow->m_recruitInfo->numberToBuy = state;
    g_recruitWindow->m_acceptButton->enable(state != 0);
    g_recruitWindow->m_recruitInfo->Update(false, -1);
    g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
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
//
// Evidence: assigning the shift back to altResource changes the Windows
// temporary locations. Dreamcast clears four portrait pointers in a
// loop. Mac 0x14e624 passes the M key to the Maximum button.
VA(0x0054e850, 0x1295)
DC_ADDRESS(0x118bb4, 0xc08)
MAC_ADDRESS(0x14d310, 0x186c)
OD_ADDRESS(0x630710, 0x1193)
DC_LOC(192, 97)
TRecruitWindow::TRecruitWindow(int x2, int y2, int altResource,
                               recruitUnit* recruit_info)
    : heroWindow(x2, y2, 485, 395,
                 SAVEBACK | DROP_SHADOW)
{
    int xShift = (altResource != const_no_resource) ? 0 : 24;

    Widgets.reserve(49);
    Widgets.push_back(new bitmapBorder(0, 0, 485, 395, 0,
        DATA_COMPGEN(0x00682a0c, recruitBackground, "TPrcrt.pcx"),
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
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, RECRUIT_TITLE_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(66, 224, 95, 17,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new iconWidget(xShift + 74, 243,
        32, 32, RECRUIT_COST_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(122, 243, 32, 32,
        RECRUIT_COST_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(xShift + 66, 279,
        48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(114, 279, 48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new textWidget(173, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_AVAILABLE_LABEL],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(174, 245, 63, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(247, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_QUANTITY_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textEntryWidget(248, 245, 63, 17,
        10, DATA_COMPGEN(0x00682a08, recruitZeroText, "0"),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        NULL, 0, RECRUIT_QUANTITY_ID, 0,
        textEntryWidget::READ_TYPE_INSET, 0, 0));

    m_quantitySlider = new slider(176, 279, 135, 16, RECRUIT_SLIDER_ID,
        10, RecruitSliderCallback, slider::BROWN, 0, false);
    Widgets.push_back(m_quantitySlider);

    Widgets.push_back(new textWidget(324, 224, 95, 17,
        (*GameText)[GENERAL_TEXT_TOTAL_COST],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_TOTAL_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(xShift + 332, 243,
        32, 32, RECRUIT_TOTAL_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(380, 243, 32, 32,
        RECRUIT_TOTAL_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(xShift + 324, 279,
        48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_TOTAL_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(372, 279, 48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_TOTAL_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(8, 370, 468, 18,
        RECRUIT_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(8, 370, 468, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_STATUS_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new bitmapBorder(133, 312, 66, 34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        widget::BITMAP_BORDER));
    m_maximumButton = new button(134, 313, 64, 32, RECRUIT_MAXIMUM_ID,
        DATA_COMPGEN(0x006829ec, recruitMaximumButton, "ircbtns.def"),
        0, 1, false, KEYCODE_M, widget::BUTTON);
    Widgets.push_back(m_maximumButton);

    Widgets.push_back(new bitmapBorder(211, 312, 66,
        34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        widget::BITMAP_BORDER));
    m_acceptButton = new button(212, 313, 64, 32, RECRUIT_ACCEPT_ID,
        DATA_COMPGEN(0x006829e0, recruitAcceptButton, "iBY6432.def"),
        0, 1, false, KEYCODE_ENTER, widget::BUTTON);
    Widgets.push_back(m_acceptButton);

    Widgets.push_back(new bitmapBorder(289, 312, 66,
        34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        widget::BITMAP_BORDER));
    Widgets.push_back(new button(290, 313, 64, 32,
        RECRUIT_CANCEL_ID,
        DATA_COMPGEN(0x006829d4, recruitCancelButton, "iCN6432.def"),
        0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));

    for (int i = 0; i < 4; i++)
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

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x0054faf0, 0x21, SCALAR_DELETING_DTOR, TRecruitWindow)

VA(0x0054fb20, 0x6B)
DC_ADDRESS(0x1197bc, 0x62)
MAC_ADDRESS(0x14eb7c, 0xac)
OD_ADDRESS(0x631d60, 0xa8)
DC_LOC(292, 6)
TRecruitWindow::~TRecruitWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// RoE uses the neutral background for the four basic elementals.
// The callers still pass a y coordinate for a name, but this version
// creates only the background, creature sprite and selection frame.
VA(0x0054fb90, 0x30D)
DC_ADDRESS(0x119820, 0x12c)
MAC_ADDRESS(0x14ec28, 0x2a0)
OD_ADDRESS(0x631e40, 0x1d0)
DC_LOC(302, 13)
void TRecruitWindow::add_creature_widgets(long start_x, long start_y, long name_y, TCreatureType creature, long slot)
{
    Widgets.push_back(new bitmapBorder(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->get_creature_alignment(creature) + 1],
        widget::BITMAP_BORDER));

    m_creatureWidgets[slot] = new iconWidget(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[creature].m_sprite_name,
        0, 2, false, 0, widget::ICON_WIDGET_CREATURE);
    Widgets.push_back(m_creatureWidgets[slot]);

    Widgets.push_back(new coloredBorderFrame(start_x - 1, start_y - 1,
        102, 132, slot + RECRUIT_CREATURE_0_ID, gGamePalette->Palette[31], widget::COLORED_BORDER));
}

VA(0x0054fea0, 0x42E)
DC_ADDRESS(0x11994c, 0x398)
MAC_ADDRESS(0x14eec8, 0x438)
DC_LOC(319, 130)
int recruitUnit::Open(int newPriority)
{
    message msg;
    int resCost[NUM_RESOURCES];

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
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", goldPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    if (altResource != const_no_resource) {
        sprintf(gText, "%d", resourcesPerTroop);
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = reinterpret_cast<int>(gText);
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

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    // Visit occupied cards in reverse so the first stock pointer
    // remains selected when the window opens.
    for (int slot = 3; slot >= 0; slot--) {
        if (g_recruitWindow->m_creatureWidgets[slot])
            Update(true, slot);
    }

    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET,
        widget::WIDGET_SET_STATUS, DIALOG_RETURN_CLOSE,
        widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    gpWindowManager->AddWindow(g_recruitWindow, -1, true);

    g_recruitWindow->m_quantitySlider->SetResolution(maxAvail + 1);
    updateNeeded = 0;
    // Dead in retail (never read; SoD 3.1 /Od 0x63243f, confirmed in Complete):
    // Open clears this flag even though no error path tests it.
    errorExit = 0;
    g_recruitWindow->m_acceptButton->enable(false);

    GetMonsterCost(monsterType, resCost);
    if (*numAvail == 0 || gpCurPlayer->resources[GOLD] < resCost[GOLD]) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }

    hmnuRecruitSave = hmnuCurrent;
    KBChangeMenu(gDefaultMenu);

    id = 0x4000;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
        DATA_COMPGEN(0x00682a18, recruitManagerName, "recruitManager"));

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }
    return 0;
}

// Restore the menu that was active before recruitment.
VA(0x005502d0, 0x8C)
DC_ADDRESS(0x119ce4, 0x80)
MAC_ADDRESS(0x14f300, 0xcc)
OD_ADDRESS(0x6326b0, 0xc6)
DC_LOC(453, 18)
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
    status = 0;
    KBChangeMenu(hmnuRecruitSave);
}

// War machines use creature IDs in the dialog and artifact IDs in
// the hero's inventory. The two tables are inverses, including the
// reversed order of the First Aid Tent and Ammo Cart.
DC_ADDRESS(0x119d64, 0x32)
MAC_ADDRESS(0x14f3cc, 0x50)
DC_LOC(473, 16)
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
    }
    return eArtifactNone;
}

VA(0x00550360, 0x3C)
DC_ADDRESS(0x119d98, 0x32)
MAC_ADDRESS(0x14f41c, 0x50)
OD_ADDRESS(0x632830, 0x5e)
DC_LOC(492, 16)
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
    }
    return eCreatureNone;
}

// Quantity is limited by stock, gold and the first other resource
// with a nonzero price. A siege engine is available only if the
// hero does not already have the corresponding artifact.
VA(0x005503a0, 0x594)
DC_ADDRESS(0x119dcc, 0x4b4)
MAC_ADDRESS(0x14f46c, 0x5cc)
DC_LOC(511, 153)
void recruitUnit::Update(bool new_monster, long slot)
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
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    numAvail = available[slot];
    if (akCreatureTypeTraits[monsterType].attributes & creatureSiegeWeapon) {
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
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    long maxGold = gpCurPlayer->resources[GOLD] / goldPerTroop;
    if (altResource != const_no_resource) {
        int byResource = gpCurPlayer->resources[altResource] / resourcesPerTroop;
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
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    totalGold = numberToBuy * goldPerTroop;
    sprintf(gText, "%d", totalGold);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TOTAL_GOLD_ID;
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", goldPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    if (altResource == const_no_resource)
        resourcesPerTroop = 0;
    totalResources = numberToBuy * resourcesPerTroop;
    sprintf(gText, "%d", totalResources);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_TOTAL_RESOURCE_ID;
    msg.extra = reinterpret_cast<int>(gText);
    g_recruitWindow->BroadcastMessage(msg);

    sprintf(gText, "%d", resourcesPerTroop);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_RESOURCE_ID;
    msg.extra = reinterpret_cast<int>(gText);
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

// Evidence: SoD 0x6330e0 emits this ordinary method before Main.
// Marking it inline moves it after Main.
DC_ADDRESS(0x11a280, 0x74)
MAC_ADDRESS(0x14fa38, 0xec)
DC_LOC(666, 25)
void recruitUnit::SetRolloverText(int codeY)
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
        widget::WIDGET_SET_TEXT, RECRUIT_STATUS_ID, reinterpret_cast<int>(gText));
    g_recruitWindow->DrawWindow(false, RECRUIT_STATUS_BAR_ID,
        RECRUIT_STATUS_ID);
    gpWindowManager->UpdateScreen(g_recruitWindow->x + 8,
        g_recruitWindow->y + 370, 468, 18);
}

// A timeout and a network abort both close the dialog without
// committing the selected quantity.
DC_ADDRESS(0x11a2f4, 0x18)
MAC_ADDRESS(0x14fb24, 0x30)
DC_LOC(693, 6)
int ExitRecruitUnit(message& msg)
{
    gpWindowManager->dialogReturn = DIALOG_RETURN_CLOSE;
    msg.id = MESSAGE_EXECUTIVE;
    msg.codeX = EXECUTIVE_COMMAND_RETURN_RESULT;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// Left-click a different card to select it or the selected card to
// inspect it. Right-click previews any card without changing the order.
//
// Evidence: Dreamcast records exitFlag separately from the right-click
// modifier and four scopes for the army window. Mac 0x14fb94 and
// 0x14fc10 retain the two ExitRecruitUnit calls.
VA(0x00550940, 0xA08)
DC_ADDRESS(0x11a30c, 0x970)
MAC_ADDRESS(0x14fb54, 0xb8c)
DC_LOC(704, 374)
int recruitUnit::Main(message& msg)
{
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

    unsigned long curTime = GameTime::Get();
    if (static_cast<long>(
            curTime - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0) {
        long elapsed = curTime - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(DELAY, elapsed);

        const TCreatureType mon_type[4] = {
            MonType1, MonType2, MonType3, MonType4
        };
        for (int slot = 0; slot < 4; slot++) {
            if (g_recruitWindow->m_creatureWidgets[slot]) {
                if (IsSiegeWeapon(mon_type[slot]))
                    g_recruitWindow->m_creatureWidgets[slot]
                        ->NextRandomSiegeEngineFrame();
                else
                    g_recruitWindow->m_creatureWidgets[slot]
                        ->NextRandomFrame();
            }
        }
        g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                    heroWindow::MAX_WIDGET_ID);
    }

    int exitFlag = 0;
    int rightClick;
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        rightClick = 1;
    } else {
        rightClick = 0;
    }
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
                        MonType1, 119, 32, !rightClick);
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
                        MonType2, 119, 32, !rightClick);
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
                        MonType3, 119, 32, !rightClick);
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
                        MonType4, 119, 32, !rightClick);
                    if (rightClick)
                        view_army_window.QuickView();
                    else
                        view_army_window.DoModal();
                }
                break;
            }
            g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                        heroWindow::MAX_WIDGET_ID);
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case RECRUIT_MAXIMUM_ID:
                if (rightClick)
                    break;
                numberToBuy = maxAvail;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                Update(false, -1);
                g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                            heroWindow::MAX_WIDGET_ID);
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

                if (akCreatureTypeTraits[monsterType].attributes
                    & creatureSiegeWeapon) {
                    if (thisHero->get_number_in_backpack(true) + numberToBuy
                        > HERO_BACKPACK_CAPACITY) {
                        NormalDialog((*GameText)[GENERAL_TEXT_RECRUIT_BACKPACK_FULL],
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                        exitFlag = 0;
                        break;
                    }

                    for (int i = 0; i < numberToBuy; i++) {
                        if (monsterType == eCreatureBallista) {
                            thisHero->GiveArtifact(eArtifactBallista, true, true);
                        } else if (monsterType == eCreatureFirstAidTent) {
                            thisHero->GiveArtifact(eArtifactFirstAidTent, true, true);
                        } else if (monsterType == eCreatureAmmoCart) {
                            thisHero->GiveArtifact(eArtifactAmmoCart, true, true);
                        }
                    }
                } else if (currArmyGroup->CanJoin(monsterType)) {
                    currArmyGroup->Add(monsterType, numberToBuy, -1);
                } else {
                    if (bCurrArmyGroupIsTownGarrison) {
                        NormalDialog((*GameText)[GENERAL_TEXT_RECRUIT_GARRISON_FULL],
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        NormalDialog(format_string(
                            (*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                            GetArmyName(monsterType, numberToBuy)).c_str(),
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;
                }

                gpCurPlayer->resources[GOLD] -=
                    numberToBuy * goldPerTroop;
                if (altResource != const_no_resource)
                    gpCurPlayer->resources[altResource] -=
                        numberToBuy * resourcesPerTroop;
                *numAvail -= static_cast<short>(numberToBuy);
                numberToBuy = 0;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);

                if (MonType2 == eCreatureNone
                    || type == TOWN) {
                    exitFlag = 1;
                } else {
                    Update(true, selectedPosition);
                    gpAdvManager->UpdBottomView(true, true, true);
                    g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                                heroWindow::MAX_WIDGET_ID);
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
DC_ADDRESS(0x11ac7c, 0x88)
MAC_ADDRESS(0x1506e0, 0xd8)
DC_LOC(1082, 26)
void recruitUnit::UpdateCost()
{
    int resCost[NUM_RESOURCES];
    GetMonsterCost(monsterType, resCost);
    goldPerTroop = resCost[GOLD];

    int i;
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
VA(0x00551350, 0x101)
DC_ADDRESS(0x11ad04, 0xae)
MAC_ADDRESS(0x1507b8, 0xc4)
OD_ADDRESS(0x634290, 0xe2)
DC_LOC(1120, 27)
recruitUnit::recruitUnit(armyGroup* newGroup, bool bGroupIsTownGarrison,
    TCreatureType _MonType1, short* _numMon1,
    TCreatureType _MonType2, short* _numMon2,
    TCreatureType _MonType3, short* _numMon3,
    TCreatureType _MonType4, short* _numMon4)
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
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

// A war machine purchase gives an artifact to the hero.
VA(0x00551460, 0xFE)
DC_ADDRESS(0x11adb4, 0xa4)
MAC_ADDRESS(0x15087c, 0xc0)
OD_ADDRESS(0x6343b0, 0xe0)
DC_LOC(1158, 27)
recruitUnit::recruitUnit(hero* _thisHero,
    TCreatureType _MonType1, short* _numMon1,
    TCreatureType _MonType2, short* _numMon2,
    TCreatureType _MonType3, short* _numMon3,
    TCreatureType _MonType4, short* _numMon4)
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
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

// Upgrading a dwelling adds a choice without adding stock. Either
// purchase debits the same population counter.
//
//   card 0   upgraded creature  ---+
//                                   +--> population[newDwellingIndex]
//   card 1   basic creature     ---+
VA(0x00551560, 0x14B)
DC_ADDRESS(0x11ae58, 0xca)
MAC_ADDRESS(0x15093c, 0x130)
DC_LOC(1188, 27)
recruitUnit::recruitUnit(town* newTown, int newDwellingIndex, int bInInTownMainScreen)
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
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + DELAY;
    UpdateCost();
}

DC_ADDRESS(0x11af24, 0x74)
MAC_ADDRESS(0x150a6c, 0x58)
DC_LOC(1219, 3)
TRecruitQuickWindow::TRecruitQuickWindow(int x2, int y2)
    : heroWindow(x2, y2, 160, 320,
                 SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(49);
}

VA_COMPGEN(0x005516b0, 0x21, SCALAR_DELETING_DTOR, TRecruitQuickWindow)

VA(0x005516e0, 0x6B)
DC_ADDRESS(0x11af98, 0x62)
MAC_ADDRESS(0x150ac4, 0xac)
OD_ADDRESS(0x634760, 0xa8)
DC_LOC(1224, 5)
TRecruitQuickWindow::~TRecruitQuickWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x00551750, 0x24)
DC_ADDRESS(0x11affc, 0x2c)
MAC_ADDRESS(0x150b70, 0x48)
DC_LOC(1232, 5)
void QuickViewRecruit(town* newTown, int newDwellingIndex)
{
    TCreatureType MonType = gDwellingType[newTown->townType][newDwellingIndex];
    short* numMon = &newTown->population[newDwellingIndex];
    QuickViewRecruit(MonType, numMon);
}

// Evidence: Dreamcast and Android take a char here. Windows passes
// a full-width creature ID from 0x551768 to 0x551780. The SoD jump
// allows buckets 2390..2392, with TCreatureType at 2391 and char at 2817.
VA(0x00551780, 0x641)
DC_ADDRESS(0x11b028, 0x514)
MAC_ADDRESS(0x150bb8, 0x688)
DC_LOC(1239, 162)
void QuickViewRecruit(TCreatureType MonType, short* numMon)
{
    int MonCost;
    int ResCost;
    int altResource = 0;
    int resourceX = 0;
    int resCost[NUM_RESOURCES];
    int i;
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

    recruitWindow = new TRecruitQuickWindow(356, 16);
    if (!recruitWindow)
        MemError();

    recruitWindow->AddWidget(
        new bitmapBorder(0, 0, 161, 324, 0,
            DATA_COMPGEN(0x00682a28, quickRecruitBackground,
                "crtoinfo.pcx"),
            widget::BITMAP_BORDER), -1);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    recruitWindow->BroadcastMessage(msg);

    recruitWindow->AddWidget(new textWidget(0, 20, 161, 20,
        GetArmyName(MonType),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_CREATURE_NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET), -1);

    recruitWindow->AddWidget(new bitmapBorder(30, 44, 100, 130,
        RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->get_creature_alignment(MonType) + 1],
        widget::BITMAP_BORDER), -1);
    recruitWindow->AddWidget(new iconWidget(30, 44, 100, 130,
        RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[MonType].m_sprite_name,
        0, 2, false, 0, widget::ICON_WIDGET_CREATURE), -1);

    sprintf(gText,
        DATA_COMPGEN(0x00660c98, quickRecruitAvailabilityFormat, "%s %d"),
        (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL], *numMon);
    recruitWindow->AddWidget(new textWidget(30, 182, 100, 17, gText,
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET), -1);
    recruitWindow->AddWidget(new textWidget(32, 218, 96, 19,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET), -1);

    recruitWindow->AddWidget(new iconWidget(resourceX + 40, 238, 32, 32,
        RECRUIT_COST_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, quickRecruitResourceSprite,
            "resource.def"),
        GOLD, 0, false, 0,
        widget::ICON_WIDGET), -1);
    recruitWindow->AddWidget(new iconWidget(90, 238, 32, 32,
        RECRUIT_COST_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, quickRecruitResourceSprite,
            "resource.def"),
        GOLD, 0, false, 0, widget::ICON_WIDGET), -1);
    recruitWindow->AddWidget(new textWidget(resourceX + 40, 273, 32, 17,
        DATA_COMPGEN(0x00691210, quickRecruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET), -1);
    recruitWindow->AddWidget(new textWidget(90, 273, 32, 17,
        DATA_COMPGEN(0x00691210, quickRecruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET), -1);

    sprintf(gText,
        DATA_COMPGEN(0x00660a1c, quickRecruitDecimalFormat, "%d"),
        MonCost);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<int>(gText);
    recruitWindow->BroadcastMessage(msg);

    if (altResource != const_no_resource) {
        sprintf(gText,
            DATA_COMPGEN(0x00660a1c, quickRecruitDecimalFormat, "%d"),
            ResCost);
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = RECRUIT_COST_RESOURCE_ID;
        msg.extra = reinterpret_cast<int>(gText);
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

VA_COMPGEN(0x0054d120, 0x209, VECTOR_INSERT, widget)
