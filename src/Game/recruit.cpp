#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>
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
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "resourcedisplay.h"
#include "terrain.h"
#include "textntry.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "winmgr.h"

// The recruit dialog's window, .bss 0x69d5e8. Name provisional (the
// gp<Type> house convention); recruitUnit::Open builds it,
// recruitUnit::Close RemoveWindow()s and deletes it, and Update
// broadcasts every widget refresh through it. Mac's direct TOC storage
// confirms this pointer belongs to the TU rather than a public interface.
DATA(0x0069d5e8) static TRecruitWindow* g_recruitWindow;
DATA(0x0069d5f4) HMENU__* hmnuRecruitSave;

// Dreamcast original: CreatureBackgroundNames. Complete adds Conflux.
// Retail stores the neutral entry at 0x68290c; callers fold alignment + 1
// into the indexed address 0x682910. Mac create_portrait_widget (0x201300)
// likewise loads table[alignment + 1], retaining the four-byte displacement.
// Defined here, not in armygrp.cpp: retail's table and its ten literals
// open recruit.obj's .data (0x68290c..0x6829d3, then iCN6432.def), and
// Dreamcast has the same run directly ahead of recruit.obj's strings
// (0x1ce660, then TPrcrt.pcx ... recruitManager).
DATA(0x0068290c) const char* CreatureBackgroundNames[10] = {
    "CrBkgNeu.pcx", "CrBkgCas.pcx", "CrBkgRam.pcx", "CrBkgTow.pcx",
    "CrBkgInf.pcx", "CrBkgNec.pcx", "CrBkgDun.pcx", "CrBkgStr.pcx",
    "CrBkgFor.pcx", "CrBkgEle.pcx"
};

// recruit.cpp-owned rollover text pointers. Each has exactly one retail
// reader, the SetRolloverText expansion in recruitUnit::Main; the adjacent
// TRecruitWindow constructor initializes the dialog family that owns them.
VA(0x0054e750, 0x64)
DC_ADDRESS(0x118adc, 0x5a)
MAC_ADDRESS(0x14d19c, 0x70)
DC_LOC(157, 11)
void get_upgrade_cost(TCreatureType creature, TCreatureType upgrade, long amount, long* cost)
{
    const int* toCost = akCreatureTypeTraits[upgrade].cost;
    const int* fromCost = akCreatureTypeTraits[creature].cost;

    for (int i = 0; i < NUM_RESOURCES; i++) {
        if (toCost[i] > fromCost[i])
            cost[i] = (toCost[i] - fromCost[i]) * amount;
        else
            cost[i] = 0;
    }
}

VA(0x0054e7c0, 0x31)
DC_ADDRESS(0x118b38, 0x30)
MAC_ADDRESS(0x14d20c, 0x7c)
DC_LOC(172, 7)
void GetMonsterCost(int monId, int* resCost)
{
    int resource;
    MEMCPY(resCost, akCreatureTypeTraits[monId].cost,
           NUM_RESOURCES * sizeof(resCost[0]), resource);
}

// ---------------------------------------------------------------------

// ---------------------------------------------------------------------
VA(0x0054e800, 0x4F)
DC_ADDRESS(0x118b68, 0x4a)
MAC_ADDRESS(0x14d288, 0x88)
DC_LOC(183, 6)
void RecruitSliderCallback(int state, heroWindow* parent_window)
{
    g_recruitWindow->m_recruitInfo->numberToBuy = state;
    g_recruitWindow->m_acceptButton->enable(state != 0);
    g_recruitWindow->m_recruitInfo->Update(false, -1);
    g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
}

// Retail's 49-slot reserve and the 29 fixed widgets explain the long body:
// each push_back carries VC6's checked vector-growth path, followed by the
// variable one-to-four creature cards and a final AddWidget registration
// pass. The resource columns shift right 24 pixels when no alternate
// resource exists; retail spells that branchlessly in edi.
// DC line 193 stores the 0/24 selection in r10, where it had copied
// altResource for the base call; this DC records no locals for any of the
// constructor's scopes (not even the clear-loop index), so that register
// reuse does not distinguish a parameter overwrite from a separate local.
// Retail's dead-parameter homes do: a separate `xShift` keeps altResource's
// [ebp+0x10] occupied until its last use, so the vector temporaries color
// into x2/y2's [ebp+0x8]/[ebp+0xc] as retail does (99.93 -> 100). The
// parameter overwrite rotated every temporary home one slot. Writing the
// selection as `altResource != -1 ? 0 : 24` gives retail's inc/neg/sbb
// in EDI; `== -1 ? 24 : 0`, the if/else and default-then-if forms
// measured lower.
// DC lines 207/215/218/224 name the four TTextResource::operator[] calls
// below; restoring that canonical wrapper is VC6 byte-flat.
// DC lines 247/249 implement a four-element clear loop, not four source
// assignments; Mac 0x14e9c8..0x14e9d4 unrolls it. Keep the native loop
// rather than flattening it to four source stores.
VA(0x0054e850, 0x1295)
DC_ADDRESS(0x118bb4, 0xc08)
MAC_ADDRESS(0x14d310, 0x186c)  // unique x86/DC structure + constructor call
DC_LOC(192, 97)
TRecruitWindow::TRecruitWindow(int x2, int y2, int altResource,
                               recruitUnit* recruit_info)
    : heroWindow(x2, y2, 485, 395,
                 SAVEBACK | DROP_SHADOW)
{
    int xShift = (altResource != -1) ? 0 : 24;

    Widgets.reserve(49);
    Widgets.push_back(new bitmapBorder(0, 0, 485, 395, 0,
        DATA_COMPGEN(0x00682a0c, recruitBackground, "TPrcrt.pcx"),
        0x800));

    Widgets.push_back(new coloredBorderFrame(64, 222, 99, 76,
        RECRUIT_COST_FRAME_ID, gGamePalette->Palette[31], 0x400));
    Widgets.push_back(new coloredBorderFrame(322, 222, 99, 76,
        RECRUIT_TOTAL_FRAME_ID, gGamePalette->Palette[31], 0x400));
    Widgets.push_back(new coloredBorderFrame(172, 222, 67, 42,
        RECRUIT_AVAILABLE_FRAME_ID, gGamePalette->Palette[31], 0x400));
    Widgets.push_back(new coloredBorderFrame(246, 222, 67, 42,
        RECRUIT_QUANTITY_FRAME_ID, gGamePalette->Palette[31], 0x400));

    Widgets.push_back(new textWidget(15, 20, 456, 26,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x00660b24, recruitBigFont, "bigfont.fnt"),
        font::HEADING, RECRUIT_TITLE_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(66, 224, 95, 17,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new iconWidget(xShift + 74, 243,
        32, 32, RECRUIT_COST_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(122, 243, 32, 32,
        RECRUIT_COST_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(xShift + 66, 279,
        48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(114, 279, 48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(173, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_AVAILABLE_LABEL],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(174, 245, 63, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(247, 223, 65, 21,
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_QUANTITY_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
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
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new iconWidget(xShift + 332, 243,
        32, 32, RECRUIT_TOTAL_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(380, 243, 32, 32,
        RECRUIT_TOTAL_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, recruitResourceSprite, "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new textWidget(xShift + 324, 279,
        48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_TOTAL_GOLD_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(372, 279, 48, 17,
        DATA_COMPGEN(0x00691210, recruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_TOTAL_RESOURCE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(8, 370, 468, 18,
        RECRUIT_STATUS_BAR_ID,
        DATA_COMPGEN(0x00660b10, recruitStatusBar, "StatBar.pcx"),
        0x800));
    Widgets.push_back(new textWidget(8, 370, 468, 18, NULL,
        DATA_COMPGEN(0x0065f2f8, recruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_STATUS_ID, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new bitmapBorder(133, 312, 66, 34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        0x800));
    m_maximumButton = new button(134, 313, 64, 32, RECRUIT_MAXIMUM_ID,
        DATA_COMPGEN(0x006829ec, recruitMaximumButton, "ircbtns.def"),
        0, 1, false, 0x32, 2);
    Widgets.push_back(m_maximumButton);

    Widgets.push_back(new bitmapBorder(211, 312, 66,
        34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        0x800));
    m_acceptButton = new button(212, 313, 64, 32, RECRUIT_ACCEPT_ID,
        DATA_COMPGEN(0x006829e0, recruitAcceptButton, "iBY6432.def"),
        0, 1, false, KEYCODE_ENTER, 2);
    Widgets.push_back(m_acceptButton);

    Widgets.push_back(new bitmapBorder(289, 312, 66,
        34, -1,
        DATA_COMPGEN(0x006829f8, recruitButtonBorder, "Box64x32.pcx"),
        0x800));
    Widgets.push_back(new button(290, 313, 64, 32,
        RECRUIT_CANCEL_ID,
        DATA_COMPGEN(0x006829d4, recruitCancelButton, "iCN6432.def"),
        0, 1, false, KEYCODE_ESCAPE, 2));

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
DC_LOC(292, 6)
TRecruitWindow::~TRecruitWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// Complete-only elemental-card rule: when the campaign/version flag is
// zero, the four base elementals have alignment -1 and select the neutral
// background at table index zero. `name_y` is genuinely unused here; the
// constructor uses it for the adjacent name widgets after calling this
// helper.
VA(0x0054fb90, 0x30D)
DC_ADDRESS(0x119820, 0x12c)
MAC_ADDRESS(0x14ec28, 0x2a0)  // anchor-callee + anchor-global
DC_LOC(302, 13)
void TRecruitWindow::add_creature_widgets(long start_x, long start_y, long name_y, TCreatureType creature, long slot)
{
    Widgets.push_back(new bitmapBorder(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->getAlignment(creature) + 1],
        0x800));

    m_creatureWidgets[slot] = new iconWidget(start_x, start_y, 100, 130,
        slot + RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[creature].m_sprite_name,
        0, 2, false, 0, iconWidget::ICON_STYLE_CREATURE);
    Widgets.push_back(m_creatureWidgets[slot]);

    Widgets.push_back(new coloredBorderFrame(start_x - 1, start_y - 1,
        102, 132, slot + RECRUIT_CREATURE_0_ID, gGamePalette->Palette[31], 0x400));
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

    const char* creatureName = GetArmyName(monsterType, 2);
    sprintf(gText, "%s %s",
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE], creatureName);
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

    if (altResource != -1) {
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
    errorExit = 0;
    g_recruitWindow->m_acceptButton->enable(false);

    GetMonsterCost(monsterType, resCost);
    if (*numAvail == 0 || gpCurPlayer->resources[GOLD] < resCost[GOLD]) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }

    hmnuRecruitSave = hmnuCurrent;
    KBChangeMenu(gDefaultMenu);

    priority = newPriority;
    id = 0x4000;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
        DATA_COMPGEN(0x00682a18, recruitManagerName, "recruitManager"));

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        g_recruitWindow->m_acceptButton->enable(false);
        g_recruitWindow->m_maximumButton->enable(false);
    }
    return 0;
}

// This body is what types townManager's +0x13c: it calls
// TResourceDisplay::Update through the member.
VA(0x005502d0, 0x8C)
DC_ADDRESS(0x119ce4, 0x80)
MAC_ADDRESS(0x14f300, 0xcc)
DC_LOC(453, 18)
void recruitUnit::Close()
{
    gpWindowManager->RemoveWindow(g_recruitWindow);
    delete g_recruitWindow;
    // DIALOG_RETURN_CLOSE is the exit-button id the whole window family
    // uses.
    gpWindowManager->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
        DIALOG_RETURN_CLOSE, widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    if (type == RECRUIT_SOURCE_TOWN && updateNeeded && bInTownMainScreen) {
        gpTownManager->ResetStrips();
        gpTownManager->townBank->Update(true, false);
    }
    status = 0;
    KBChangeMenu(hmnuRecruitSave);
}

// E:\gamedcs\recruit.cpp:492
// The last two arms are NOT a typo and NOT the inverse of
// SiegeMonsterToSiegeArtifact: retail's jump table sends the Ammo Cart
// artifact (5) to the First Aid Tent creature (0x93) and the First Aid
// Tent artifact (6) to the Ammo Cart creature (0x94), while the
// creature->artifact switch inlined into recruitUnit::Update pairs
// them the other way round (0x93->6, 0x94->5). Both directions are
// transcribed exactly as the bytes read them.
// no out-of-line retail body:
// recruitUnit::Update is its only call site, so /Ob2
// inlined it there as the jump table at 0x5504d4 and /OPT:REF dropped
// the unreferenced standalone copy. Dreamcast records an external
// (S_GPROC32) recruit.obj procedure.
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

// Windows Update matches all 55 CFG blocks and 29 calls. The remaining
// products at +0x390/+0x41c needed each per-troop cost's address expression
// created before numberToBuy's. Reversing the multiplication is byte-flat;
// operand references after UpdateCost restore the retail cost-first imul.
// Mac code0+0x14f85c loads numberToBuy before goldPerTroop too; this does
// not decide VC6's load order. Reviewed retail ABI aliases for gpCurrentPlayer
// and gSystemPalette make the named relocations agree but do not change the
// 99.989845% score, so this source keeps the canonical global names.
// The reviewed Mac Update and native-header candidate are both 1484 B;
// 1367/1484 bytes and all 33 ordered calls agree. Mac's 20 uses of the
// recruit-window pointer resolve directly to the TU's zero-filled TOC cell.
// Remaining Mac differences are register and stack-home choices; this does
// not decide VC6's load order at the Windows multiplication sites.
// DC line 521 calls TTextResource::operator[] for the recruit title. Restoring
// that canonical source call is VC6 byte-flat and clears its audit finding.
VA(0x005503a0, 0x594)
DC_ADDRESS(0x119dcc, 0x4b4)
MAC_ADDRESS(0x14f46c, 0x5cc)  // anchor-global
DC_LOC(511, 153)
void recruitUnit::Update(bool new_monster, long slot)
{
    message msg;

    if (slot == -1)
        slot = selectedPosition;

    UpdateCost();
    int& resourceCost = resourcesPerTroop;
    long& goldCost = goldPerTroop;
    int& quantity = numberToBuy;

    sprintf(gText, "%s %s",
        (*GameText)[GENERAL_TEXT_RECRUIT_TITLE],
        GetArmyName(monsterType, 2));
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
    if (altResource != -1) {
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

    totalGold = goldCost * quantity;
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

    if (altResource == -1)
        resourcesPerTroop = 0;
    totalResources = resourceCost * quantity;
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

// / :693. Dreamcast and Mac retain both helpers
// as functions. VC6 expands them into Main and /OPT:REF leaves no standalone
// recruit-band row. Keeping SetRolloverText inline is a working hypothesis:
// with its body ordinary and visible here, VC6 retains the call and Main drops
// from 99.95448% to 87.196785%. The small exit helper needs no inline keyword:
// VC6 auto-inlines it while Mac retains its call.
DC_ADDRESS(0x11a280, 0x74)
MAC_ADDRESS(0x14fa38, 0xec)
DC_LOC(666, 25)
inline void recruitUnit::SetRolloverText(int codeY)
{
    switch (codeY) {
    case RECRUIT_MAXIMUM_ID:
        strcpy(gText, gRecruitHelp[0].Rollover);
        break;
    case RECRUIT_CANCEL_ID:
        strcpy(gText, gRecruitHelp[2].Rollover);
        break;
    case RECRUIT_ACCEPT_ID:
        strcpy(gText, gRecruitHelp[1].Rollover);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    // Mac 0x14fab0..0x14fac4 passes gText directly as the four-int
    // broadcast payload; the callee owns message construction. DC line 687
    // also calls that overload, with no recorded caller message operation.
    g_recruitWindow->BroadcastMessage(MESSAGE_WIDGET,
        widget::WIDGET_SET_TEXT, RECRUIT_STATUS_ID, reinterpret_cast<int>(gText));
    g_recruitWindow->DrawWindow(false, RECRUIT_STATUS_BAR_ID,
        RECRUIT_STATUS_ID);
    gpWindowManager->UpdateScreen(g_recruitWindow->x + 8,
        g_recruitWindow->y + 370, 468, 18);
}

// Mac 0x14fb24 is retained at both timeout/remote-abort call sites
// (0x14fb94 and 0x14fc10).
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

// The message command map is fixed by the retail switch tables: 0x20e is the
// typed quantity, 0x214 the maximum button, 0x21a..0x21d the four creature
// borders, and 0x7801/0x7802 the cancel/accept controls. Right-select is
// carried independently in qualifier bit 9 and opens a quick army view.
// DC 705..723 and Mac 0x14fb94/0x14fc10 return through ExitRecruitUnit at
// the timeout and at the remote abort; VC6 merges the two expansions into
// the tail after the network check.
// DC local `exitFlag` (int, stack-homed; DC 752, 1045, 1058) and Mac r23
// (0x14fd30, 0x1502ac, 0x1502d4, 0x150360, 0x150618, 0x150670) are the
// finish flag: three arms set it, the full-backpack arm clears it again, and
// one test after the widget-command switch ends the dialog. VC6 threads the
// three constant stores straight into that block. The right-click bit is a
// separate value (DC r13 from the braced if/else at 754..761, Mac r24).
// Mac reloads numberToBuy for every slider update and for the cancel
// arm's accept-button state, and returns from the unchanged-hover test
// (DC 1069/1070, Mac 0x1506a8).
// The admitted Mac Main pair is currently unavailable: CodeWarrior emits an
// anonymous 16-byte zero template for DC's const mon_type[4] array that Mac
// retail never loads; Main also expands SetRolloverText in the candidate while
// Mac retail calls its retained helper.
VA(0x00550940, 0xA08)
DC_ADDRESS(0x11a30c, 0x970)
MAC_ADDRESS(0x14fb54, 0xb8c)  // anchor-callee + switch-table bracket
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

    long elapsed = GameTime::Get()
                   - glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
    if (elapsed >= 0) {
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(100, elapsed);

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
                if (selectedPosition != RECRUIT_SLOT_0 && !rightClick) {
                    selectedPosition = RECRUIT_SLOT_0;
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
                if (selectedPosition != RECRUIT_SLOT_1 && !rightClick) {
                    selectedPosition = RECRUIT_SLOT_1;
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
                if (selectedPosition != RECRUIT_SLOT_2 && !rightClick) {
                    selectedPosition = RECRUIT_SLOT_2;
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
                if (selectedPosition != RECRUIT_SLOT_3 && !rightClick) {
                    selectedPosition = RECRUIT_SLOT_3;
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
                            thisHero->GiveArtifact(type_artifact(eArtifactBallista), 1, true);
                        } else if (monsterType == eCreatureFirstAidTent) {
                            thisHero->GiveArtifact(type_artifact(eArtifactFirstAidTent), 1, true);
                        } else if (monsterType == eCreatureAmmoCart) {
                            thisHero->GiveArtifact(type_artifact(eArtifactAmmoCart), 1, true);
                        }
                    }
                } else if (currArmyGroup->CanJoin(monsterType)) {
                    currArmyGroup->Add(monsterType, numberToBuy, -1);
                } else {
                    if (bCurrArmyGroupIsTownGarrison) {
                        NormalDialog((*GameText)[GENERAL_TEXT_RECRUIT_GARRISON_FULL],
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        const char* creatureName =
                            GetArmyName(monsterType, numberToBuy);
                        NormalDialog(format_string(
                            (*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT], creatureName).c_str(),
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;
                }

                gpCurPlayer->resources[GOLD] -=
                    goldPerTroop * numberToBuy;
                if (altResource != -1)
                    gpCurPlayer->resources[altResource] -=
                        resourcesPerTroop * numberToBuy;
                *numAvail -= static_cast<short>(numberToBuy);
                numberToBuy = 0;
                g_recruitWindow->m_quantitySlider->SetState(numberToBuy);
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);

                if (MonType2 == eCreatureNone
                    || type == RECRUIT_SOURCE_TOWN) {
                    exitFlag = 1;
                } else {
                    Update(true, selectedPosition);
                    gpAdvManager->UpdBottomView(true, true, true);
                    g_recruitWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                                heroWindow::MAX_WIDGET_ID);
                }
                break;

            case RECRUIT_CANCEL_ID:
                if (rightClick)
                    break;
                numberToBuy = 0;
                g_recruitWindow->m_acceptButton->enable(numberToBuy != 0);
                exitFlag = 1;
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

// Dreamcast and Mac keep this source-visible helper out of line. Without an
// explicit inline specifier, VC6 still expands it in all three constructors.
// Raw NB11 names the sole surviving local `resCost`, while the body calls the
// exact GetMonsterCost helper before deriving the two costs.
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
        resourcesPerTroop = resCost[i];
    } else {
        altResource = -1;
        resourcesPerTroop = 0;
    }
}

// The ten Dreamcast parameters each land on the field the DC roster names,
// the first (type, count-pointer) pair also seeding monsterType/numAvail.
// DC lines 1121..1141 preserve the full field-store order below.
VA(0x00551350, 0x101)
DC_ADDRESS(0x11ad04, 0xae)
MAC_ADDRESS(0x1507b8, 0xc4)  // anchor-callee(baseManager ctor) + anchor-vtable 0x640c70
DC_LOC(1120, 27)
recruitUnit::recruitUnit(armyGroup* newGroup, bool bGroupIsTownGarrison,
    TCreatureType _MonType1, short* _numMon1,
    TCreatureType _MonType2, short* _numMon2,
    TCreatureType _MonType3, short* _numMon3,
    TCreatureType _MonType4, short* _numMon4)
{
    type = RECRUIT_SOURCE_NONE;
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
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + 100;
    UpdateCost();
}

// The nine hero-flavoured parameters; identical body with thisHero taking
// the armyGroup pair's place. DC lines 1159..1179 establish the complete
// field-store order below.
VA(0x00551460, 0xFE)
DC_ADDRESS(0x11adb4, 0xa4)
MAC_ADDRESS(0x15087c, 0xc0)  // anchor-callee(baseManager ctor) + anchor-vtable 0x640c70
DC_LOC(1158, 27)
recruitUnit::recruitUnit(hero* _thisHero,
    TCreatureType _MonType1, short* _numMon1,
    TCreatureType _MonType2, short* _numMon2,
    TCreatureType _MonType3, short* _numMon3,
    TCreatureType _MonType4, short* _numMon4)
{
    // DC lines 1159..1179 put the source fields in this order after
    // baseManager construction.
    type = RECRUIT_SOURCE_NONE;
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
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + 100;
    UpdateCost();
}

VA(0x00551560, 0x14B)
DC_ADDRESS(0x11ae58, 0xca)
MAC_ADDRESS(0x15093c, 0x130)
DC_LOC(1188, 27)
recruitUnit::recruitUnit(town* newTown, int newDwellingIndex, int bInInTownMainScreen)
{
    bInTownMainScreen = bInInTownMainScreen;
    type = RECRUIT_SOURCE_TOWN;
    thisHero = NULL;
    monsterType = gDwellingType[newTown->townType][newDwellingIndex];
    numAvail = &newTown->population[newDwellingIndex];
    currArmyGroup = &newTown->get_army();
    bCurrArmyGroupIsTownGarrison = true;
    view_only = newTown->playerOwner != giCurPlayer;
    MonType2 = eCreatureNone;
    MonType3 = eCreatureNone;
    MonType4 = eCreatureNone;
    selectedPosition = 0;
    MonType1 = monsterType;
    available[0] = numAvail;
    available[1] = NULL;
    available[2] = NULL;
    available[3] = NULL;
    if (newDwellingIndex >= TOWN_DWELLING_COUNT) {
        MonType2 = gDwellingType[newTown->townType][newDwellingIndex - TOWN_DWELLING_COUNT];
        available[1] = numAvail;
    }
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] = GameTime::Get() + 100;
    UpdateCost();
}

// Dreamcast and Mac retain this constructor;
// inlined into the sole Windows caller, QuickViewRecruit.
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
DC_LOC(1224, 5)
TRecruitQuickWindow::~TRecruitQuickWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x00551750, 0x24)
DC_ADDRESS(0x11affc, 0x2c)
MAC_ADDRESS(0x150b70, 0x48)
DC_LOC(1232, 5)
void QuickViewRecruit(town* newTown, int newDwellingIndex)
{
    QuickViewRecruit(
        gDwellingType[newTown->townType][newDwellingIndex],
        &newTown->population[newDwellingIndex]);
}

// DC recruit.cpp:1295 names GetArmyName.
VA(0x00551780, 0x641)
DC_ADDRESS(0x11b028, 0x514)
MAC_ADDRESS(0x150bb8, 0x688)
DC_LOC(1239, 162)
void QuickViewRecruit(TCreatureType MonType, short* numMon)
{
    message msg;
    int resCost[NUM_RESOURCES];
    GetMonsterCost(MonType, resCost);

    int i;
    for (i = 0; i < GOLD; i++) {
        if (resCost[i] != 0)
            break;
    }
    int altResource;
    int resourcesPerTroop;
    int resourceX;
    if (i < GOLD) {
        altResource = i;
        resourcesPerTroop = resCost[i];
        resourceX = 0;
    } else {
        altResource = -1;
        resourcesPerTroop = 0;
        resourceX = 24;
    }

    TRecruitQuickWindow* recruitWindow =
        new TRecruitQuickWindow(356, 16);
    if (!recruitWindow)
        MemError();

    recruitWindow->AddWidget(
        new bitmapBorder(0, 0, 161, 324, 0,
            DATA_COMPGEN(0x00682a28, quickRecruitBackground,
                "crtoinfo.pcx"),
            0x800), -1);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    recruitWindow->BroadcastMessage(msg);

    recruitWindow->AddWidget(new textWidget(0, 20, 161, 20,
        GetArmyName(MonType, 2),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_CREATURE_NAME_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8), -1);

    recruitWindow->AddWidget(new bitmapBorder(30, 44, 100, 130,
        RECRUIT_CREATURE_BACKGROUND_0_ID,
        CreatureBackgroundNames[gpGame->getAlignment(MonType) + 1],
        0x800), -1);
    recruitWindow->AddWidget(new iconWidget(30, 44, 100, 130,
        RECRUIT_CREATURE_ICON_0_ID,
        akCreatureTypeTraits[MonType].m_sprite_name,
        0, 2, false, 0, iconWidget::ICON_STYLE_CREATURE), -1);

    sprintf(gText,
        DATA_COMPGEN(0x00660c98, quickRecruitAvailabilityFormat, "%s %d"),
        (*GameText)[GENERAL_TEXT_CREATURES_AVAILABLE_LABEL], *numMon);
    recruitWindow->AddWidget(new textWidget(30, 182, 100, 17, gText,
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_AVAILABLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8), -1);
    recruitWindow->AddWidget(new textWidget(32, 218, 96, 19,
        (*GameText)[GENERAL_TEXT_COST_PER_TROOP],
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_LABEL_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8), -1);

    recruitWindow->AddWidget(new iconWidget(resourceX + 40, 238, 32, 32,
        RECRUIT_COST_GOLD_ICON_ID,
        DATA_COMPGEN(0x00660224, quickRecruitResourceSprite,
            "resource.def"),
        6, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN), -1);
    recruitWindow->AddWidget(new iconWidget(90, 238, 32, 32,
        RECRUIT_COST_RESOURCE_ICON_ID,
        DATA_COMPGEN(0x00660224, quickRecruitResourceSprite,
            "resource.def"),
        6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN), -1);
    recruitWindow->AddWidget(new textWidget(resourceX + 40, 273, 32, 17,
        DATA_COMPGEN(0x00691210, quickRecruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_GOLD_ID,
        font::CENTER_JUSTIFIED, 0, 8), -1);
    recruitWindow->AddWidget(new textWidget(90, 273, 32, 17,
        DATA_COMPGEN(0x00691210, quickRecruitEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, quickRecruitSmallFont, "smalfont.fnt"),
        font::PRIMARY, RECRUIT_COST_RESOURCE_ID,
        font::CENTER_JUSTIFIED, 0, 8), -1);

    sprintf(gText,
        DATA_COMPGEN(0x00660a1c, quickRecruitDecimalFormat, "%d"),
        resCost[GOLD]);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = RECRUIT_COST_GOLD_ID;
    msg.extra = reinterpret_cast<int>(gText);
    recruitWindow->BroadcastMessage(msg);

    if (altResource != -1) {
        sprintf(gText,
            DATA_COMPGEN(0x00660a1c, quickRecruitDecimalFormat, "%d"),
            resourcesPerTroop);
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

// COMDAT pairing: vector<widget*>::insert, the single shared COMDAT window
// constructors all over the tree reach.
VA_COMPGEN(0x0054d120, 0x209, VECTOR_INSERT, widget)
