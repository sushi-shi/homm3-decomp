#include "text.h"
#include "va.h"

#include <stdio.h>
#include <string.h>

#include "hillfortwindow.h"

#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "recruit.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "winmgr.h"

// Original file-static UpdateHillFort; definition follows the handler.
static void UpdateHillFort(bool bFirstUpdate);

// Retail's constructor stores the active dialog here and its destructor
// clears the same slot before the widget-vector teardown.
// Name fits retail's .bss order; no native spelling.
DATA(0x00699194) static THillFortWindow* g_hillFortView;

// Complete adds the base-map elemental exclusions to the IsBaseCreature
// checks. Snapshot the creature type before reading the map version.

// The three .rdata objects hillfortwindow.obj contributes, in retail's own
// order: the per-slot upgrade-button icons indexed by TUpgradeSlot::state,
// the same three colours for the upgrade-all button indexed by
// UpgradeAllButtonState, and the level multiplier Recalculate scales the
// gold cost by. The float row is bounded exactly - 0x63eb4c + 7*4 lands on
// the vftable at 0x63eb68.
DATA(0x0063eb34)
static const char* const g_upgradeIconNames[3] = {
    "aphlf1y.def", "aphlf1g.def", "aphlf1r.def"
};

DATA(0x0063eb40)
static const char* const g_upgradeAllIconNames[3] = {
    "aphlf4y.def", "aphlf4g.def", "aphlf4r.def"
};

DATA(0x0063eb4c)
const float hill_fort_discount[7] = {
    0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 1.0f
};

VA(0x004e75f0, 0x7E9)
DC_ADDRESS(0x0d641c, 0x710)
MAC_ADDRESS(0x10843c, 0xe20)
DC_LOC(65, 101)
THillFortWindow::THillFortWindow()
    : heroWindow(50, 50, 652, 348, SAVEBACK)
{
    g_hillFortView = this;
    hero* currentHero = gpGame->GetCurrHero();

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(
        0, 0, 652, 348, BACKGROUND_ID,
        DATA_COMPGEN(0x0067f1e0, hillFortBackground, "APhlftBk.pcx"),
        0x800));
    Widgets.push_back(new textWidget(
        0, 20, 652, 348, gQuickViewText[HILL_FORT],
        DATA_COMPGEN(0x00660b24, hillFortBigFont, "bigfont.fnt"),
        font::HEADING, TITLE_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new bitmapBorder(
        30, 60, 58, 64, HERO_PORTRAIT_ID,
        akHeroTraits[currentHero->portrait].m_large_portrait_name, 0x800));
    Widgets.push_back(new bitmapBackedTextWidget(
        7, 0x142, 0x27d, 0x13, NULL,
        DATA_COMPGEN(0x0065f2f8, hillFortSmallFont, "smalfont.fnt"),
        DATA_COMPGEN(0x0067f1d0, hillFortRolloverBackground,
                     "APhlftrt.pcx"),
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 8));
    RolloverWidget = Widgets.back();

    Widgets.push_back(new bitmapBorder(
        293, 274, 66, 32, BACKGROUND_ID,
        DATA_COMPGEN(0x0067016c, hillFortOkayBorder, "Box64x30.pcx"),
        0x800));

    button* newButton = new button(
        294, 275, 64, 30, DIALOG_RETURN_OK,
        DATA_COMPGEN(0x00670160, hillFortOkayButton, "iOkay.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_ESCAPE);
    newButton->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(newButton);

    int xStep;
    int x;
    int y;
    int width;
    int height;
    int i;

    x = 0x6b;
    y = 60;
    width = 58;
    height = 64;
    xStep = 0x4c;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        int id = CREATURE_PORTRAIT_1_ID + i;
        int num_id = CREATURE_NUM_1_ID + i;
        int gold_icon_id = GOLD_ICON_1_ID + i;
        int gold_cost_id = GOLD_COST_1_ID + i;
        int res_icon_id = RES_ICON_1_ID + i;
        int resCostId = RES_COST_1_ID + i;
        int numY = y + height - caligFont->fs.height;

        Widgets.push_back(new iconWidget(
            x, y, width, height, id,
            DATA_COMPGEN(0x006601e0, hillFortCreatureSprite,
                         "twcrport.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            x, numY, width, height, "",
            DATA_COMPGEN(0x006700b4, hillFortCountFont, "Verd10B.fnt"),
            font::PRIMARY, num_id, font::RIGHT_JUSTIFIED, 0, 8));
        Widgets.push_back(new iconWidget(
            x - 3, y + 68, 62, 18, gold_icon_id,
            DATA_COMPGEN(0x00660cd4, hillFortResourceSprite,
                         "smalres.def"),
            6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            x - 3, y + 68, 62, 18, "",
            DATA_COMPGEN(0x0065f2f8, hillFortSmallFont, "smalfont.fnt"),
            font::PRIMARY, gold_cost_id, font::RIGHT_JUSTIFIED, 0, 8));
        Widgets.push_back(new iconWidget(
            x - 3, y + 88, 62, 18, res_icon_id,
            DATA_COMPGEN(0x00660cd4, hillFortResourceSprite,
                         "smalres.def"),
            6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            x - 3, y + 88, 62, 18, "",
            DATA_COMPGEN(0x0065f2f8, hillFortSmallFont, "smalfont.fnt"),
            font::PRIMARY, resCostId, font::RIGHT_JUSTIFIED, 0, 8));
        x += xStep;
    }

    x = 0x68;
    y = 237;
    width = 62;
    height = 20;
    xStep = 0x4c;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        int iconId = TOTAL_RES_ICON_1_ID + i;
        int costId = TOTAL_RES_COST_1_ID + i;
        Widgets.push_back(new iconWidget(
            x, y, width, height, iconId,
            DATA_COMPGEN(0x00660cd4, hillFortResourceSprite,
                         "smalres.def"),
            i, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            x, y, width, height, "",
            DATA_COMPGEN(0x0065f2f8, hillFortSmallFont, "smalfont.fnt"),
            font::PRIMARY, costId, font::RIGHT_JUSTIFIED, 0, 8));
        x += xStep;
    }

    x = 0x6b;
    y = 171;
    width = 58;
    height = 29;
    xStep = 0x4c;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        int buttonId = UPGRADE_BUTTON_1_ID + i;
        newButton = new button(
            x, y, width, height, buttonId,
            g_upgradeIconNames[UPGRADE_STATE_TOO_EXPENSIVE], 0, 1, false, 0, 2);
        newButton->set_hotkey(i + 2);
        Widgets.push_back(newButton);
        x += xStep;
    }

    newButton = new button(
        30, 232, 58, 29, UPGRADE_ALL_BUTTON_ID,
        DATA_COMPGEN(0x0067f1a0, hillFortUpgradeAllButton, "aphlf4y.def"),
        0, 1, false, 0, 2);
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    UpdateHillFort(true);
}

VA_COMPGEN(0x004e7de0, 0x21, SCALAR_DELETING_DTOR, THillFortWindow)

VA(0x004e7e10, 0x75)
DC_ADDRESS(0x0d6b2c, 0x68)
MAC_ADDRESS(0x10925c, 0xb4)
DC_LOC(169, 5)
THillFortWindow::~THillFortWindow()
{
    g_hillFortView = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Complete's handler uses named widget cases directly; this source query
// retains the DC help-table range, including every background and cost row.
DC_ADDRESS(0x0d6b94, 0x1a)
DC_LOC(178, 3)
int THillFortWindow::convertID2HelpID(int id) const
{
    if (id < BACKGROUND_ID || id > UPGRADE_BUTTON_7_ID)
        return -1;
    return id - BACKGROUND_ID;
}

VA(0x004e7e90, 0x1F)
DC_ADDRESS(0x0d6bb0, 0x22)
MAC_ADDRESS(0x109310, 0x48)
OD_ADDRESS(0x582840, 0x33)
DC_LOC(186, 4)
void THillFortWindow::DoModal()
{
    Recalculate(false);
    gpWindowManager->DoDialog(this, HillFortWindowHandler, 0);
}

// SoD emits this between DoModal and Recalculate (0x582880).
// Complete expands the ordinary helper twice in Recalculate.
DC_ADDRESS(0x0d6bd4, 0x22)
MAC_ADDRESS(0x109358, 0xb0)
DC_LOC(192, 7)
bool CanAfford(const long cost[], const long playerRes[])
{
    for (int i = 0; i < NUM_RESOURCES; i++) {
        if (cost[i] > playerRes[i])
            return false;
    }
    return true;
}

// Dreamcast's loop block names six ID locals, in emission order: res_cost_id,
// res_icon_id, button_id, gold_icon_id, num_id, gold_cost_id; it names no i.
// The clear order at entry is szGoldCost, szResourceCost, resourceIndex,
// szCount. The resourceIndex == -1 arm comes first, and the CodeView-named
// CanAfford is a separate helper. The affordability verdict
// is two constant stores on the loop's two exits (hence the goto), not a
// ternary.
VA(0x004e7eb0, 0x64D)
DC_ADDRESS(0x0d6bf8, 0x52a)
MAC_ADDRESS(0x109408, 0x734)  // source/call order + DoModal/handler call sites
DC_LOC(203, 246)
void THillFortWindow::Recalculate(bool DrawDimmedButtons)
{
    message msg;
    int i;
    hero* currHero = gpGame->GetCurrHero();

    bool upgrade_all_valid = false;
    bool all_upgraded = true;
    // Mac clears the two seven-resource arrays through bzero.
    ZeroMemory(totalCost, sizeof totalCost);

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TUpgradeSlot& s = slot[i];
        s.m_countText[0] = 0;
        s.m_goldCost[0] = 0;
        s.m_resourceCost[0] = 0;
        s.m_resourceIndex = -1;
        s.m_type = currHero->heroArmy.armies[i];
        s.m_count = currHero->heroArmy.numTroops[i];
        s.m_level = akCreatureTypeTraits[s.m_type].level;
        sprintf(s.m_countText, "%d", s.m_count);
        ZeroMemory(s.m_cost, sizeof s.m_cost);

        if (gpGame->is_base_creature_type(s.m_type)) {
            upgrade_all_valid = true;
            all_upgraded = false;
            if (s.m_level == 0) {
                strcpy(s.m_goldCost, (*GameText)[GENERAL_TEXT_FREE]);
                strcpy(s.m_resourceCost, "");
            } else {
                get_upgrade_cost(s.m_type,
                                 gpGame->get_upgraded_creature_type(s.m_type),
                                 s.m_count, s.m_cost);
                s.m_cost[GOLD] = static_cast<int>(
                    s.m_cost[GOLD] * hill_fort_discount[s.m_level]);
                totalCost[GOLD] += s.m_cost[GOLD];
                for (int r = 0; r < GOLD; r++) {
                    if (s.m_cost[r]) {
                        totalCost[r] += s.m_cost[r];
                        s.m_resourceIndex = r;
                    }
                }
                sprintf(s.m_goldCost, "%d", s.m_cost[GOLD]);
                if (s.m_resourceIndex == -1)
                    sprintf(s.m_resourceCost, "");
                else
                    sprintf(s.m_resourceCost, "%d",
                            s.m_cost[s.m_resourceIndex]);
            }
        } else {
            strcpy(s.m_goldCost, (*GameText)[GENERAL_TEXT_UPGRADE_NOT_AVAILABLE]);
        }

        int portraitId = CREATURE_PORTRAIT_1_ID + i;
        int num_id = CREATURE_NUM_1_ID + i;
        int gold_icon_id = GOLD_ICON_1_ID + i;
        int gold_cost_id = GOLD_COST_1_ID + i;
        int res_icon_id = RES_ICON_1_ID + i;
        int res_cost_id = RES_COST_1_ID + i;
        int button_id = UPGRADE_BUTTON_1_ID + i;

        if (s.m_type != eCreatureNone && s.m_count > 0) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = portraitId;
            msg.extra = s.m_type + 2;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = num_id;
            msg.extra = reinterpret_cast<int>(s.m_countText);
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = gold_cost_id;
            msg.extra = reinterpret_cast<int>(s.m_goldCost);
            BroadcastMessage(msg);

            if (s.m_resourceIndex == -1) {
                msg.id = MESSAGE_WIDGET;
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = res_icon_id;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
                msg.id = MESSAGE_WIDGET;
                msg.codeX = widget::WIDGET_SET_ICON_FRAME;
                msg.codeY = res_icon_id;
                msg.extra = s.m_resourceIndex;
                BroadcastMessage(msg);

                msg.id = MESSAGE_WIDGET;
                msg.codeX = widget::WIDGET_SET_TEXT;
                msg.codeY = res_cost_id;
                msg.extra = reinterpret_cast<int>(s.m_resourceCost);
                BroadcastMessage(msg);
            }

            if (!gpGame->is_base_creature_type(s.m_type)) {
                s.m_state = UPGRADE_STATE_NONE;
            } else if (CanAfford(s.m_cost, gpCurPlayer->resources)) {
                s.m_state = UPGRADE_STATE_AFFORDABLE;
            } else {
                s.m_state = UPGRADE_STATE_TOO_EXPENSIVE;
            }

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_ICON_NAME;
            msg.codeY = button_id;
            msg.extra = reinterpret_cast<int>(g_upgradeIconNames[s.m_state]);
            BroadcastMessage(msg);
        } else {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = portraitId;
            msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = num_id;
            msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = gold_icon_id;
            msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = res_icon_id;
            msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = button_id;
            msg.extra = DrawDimmedButtons ? widget::WIDGET_DIMMED
                                          : widget::WIDGET_DIMMED_NODRAW;
            BroadcastMessage(msg);
        }
    }

    for (i = 0; i < NUM_RESOURCES; i++) {
        int iconID = TOTAL_RES_ICON_1_ID + i;
        int totalID = TOTAL_RES_COST_1_ID + i;
        char totalCostText[10];
        if (totalCost[i] > 0) {
            sprintf(totalCostText, "%d", totalCost[i]);
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = totalID;
            msg.extra = reinterpret_cast<int>(totalCostText);
            BroadcastMessage(msg);
        } else {
            strcpy(totalCostText, "");
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = totalID;
            msg.extra = reinterpret_cast<int>(totalCostText);
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.codeY = iconID;
            msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
            BroadcastMessage(msg);
        }
    }

    if (CanAfford(totalCost, gpCurPlayer->resources) && upgrade_all_valid)
        UpgradeAllButtonState = UPGRADE_STATE_AFFORDABLE;
    else if (all_upgraded)
        UpgradeAllButtonState = UPGRADE_STATE_NONE;
    else
        UpgradeAllButtonState = UPGRADE_STATE_TOO_EXPENSIVE;

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_NAME;
    msg.codeY = UPGRADE_ALL_BUTTON_ID;
    msg.extra = reinterpret_cast<int>(g_upgradeAllIconNames[UpgradeAllButtonState]);
    BroadcastMessage(msg);
}

VA(0x004e8500, 0x18F)
DC_ADDRESS(0x0d7124, 0x134)
MAC_ADDRESS(0x109b3c, 0x260)
DC_LOC(458, 32)
void THillFortWindow::UpgradeSlot(int which, bool show_message)
{
    switch (slot[which].m_state) {
    case UPGRADE_STATE_NONE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_ALREADY_UPGRADED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;

    case UPGRADE_STATE_TOO_EXPENSIVE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_CANNOT_AFFORD_ONE],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;

    case UPGRADE_STATE_AFFORDABLE:
        if (slot[which].m_type != eCreatureNone && slot[which].m_count > 0
            && gpGame->is_base_creature_type(slot[which].m_type)) {
            TCreatureType upgraded =
                gpGame->get_upgraded_creature_type(slot[which].m_type);
            gpGame->GetCurrHero()->heroArmy.armies[which] = upgraded;
            for (int i = 0; i < NUM_RESOURCES; i++)
                gpCurPlayer->resources[i] -= slot[which].m_cost[i];
        }
        break;
    }
}

// DC504/508 owns the two dialogs; 514..515 loops over seven UpgradeSlot
// calls. Inlined in the handler.
DC_ADDRESS(0x0d7258, 0x9c)
MAC_ADDRESS(0x109d9c, 0x11c)
DC_LOC(500, 20)
void THillFortWindow::UpgradeAll()
{
    switch (UpgradeAllButtonState) {
    case UPGRADE_STATE_NONE:
        NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_ALL_UPGRADED],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case UPGRADE_STATE_TOO_EXPENSIVE:
        NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_CANNOT_AFFORD_ALL],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case UPGRADE_STATE_AFFORDABLE:
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            UpgradeSlot(i, false);
        break;
    }
}

VA(0x004e8690, 0x1B8)
DC_ADDRESS(0x0d72f4, 0x162)
MAC_ADDRESS(0x109eb8, 0x210)
DC_LOC(530, 73)
void THillFortWindow::HandleClick(message& msg)
{
    bool rightClick =
        (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0;

    switch (msg.codeY) {
    case HERO_PORTRAIT_ID:
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                gpGame->GetCurrHero()->name, gpGame->GetCurrHero()->get_class_name());
        if (rightClick)
            NormalDialog(gText,
                NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        else
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;

    case CREATURE_NUM_1_ID:
    case CREATURE_NUM_2_ID:
    case CREATURE_NUM_3_ID:
    case CREATURE_NUM_4_ID:
    case CREATURE_NUM_5_ID:
    case CREATURE_NUM_6_ID:
    case CREATURE_NUM_7_ID:
        msg.codeY -= CREATURE_NUM_1_ID;
        msg.codeY += CREATURE_PORTRAIT_1_ID;
        // fall through - the count row shares the portrait row's popup
    case CREATURE_PORTRAIT_1_ID:
    case CREATURE_PORTRAIT_2_ID:
    case CREATURE_PORTRAIT_3_ID:
    case CREATURE_PORTRAIT_4_ID:
    case CREATURE_PORTRAIT_5_ID:
    case CREATURE_PORTRAIT_6_ID:
    case CREATURE_PORTRAIT_7_ID:
        {
            TCreatureType creature =
                g_hillFortView->GetCreatureType(msg.codeY - CREATURE_PORTRAIT_1_ID);
            if (creature != eCreatureNone) {
                TViewArmyWindow view_army_window(creature, 119, 32, !rightClick);
                view_army_window.CenterWindow(-1, -1);
                if (rightClick)
                    view_army_window.QuickView();
                else
                    view_army_window.DoModal();
            }
        }
        break;
    }
}

VA(0x004e8850, 0x369)
DC_ADDRESS(0x0d7458, 0x294)
MAC_ADDRESS(0x10a0c8, 0x32c)  // DoModal address-take
DC_LOC(612, 143)
static int HillFortWindowHandler(message& msg)
{
    DATA(0x0067f184) static int lastIMHoverID = -1;

    bool closeWindow = false;
    PollSound();

    // SoD 0x583765 dispatches key presses straight to the common tail.
    if (msg.id == MESSAGE_KEY_DOWN) {
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            g_hillFortView->HandleClick(msg);
            break;
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_OK) {
                closeWindow = true;
            } else {
                bool refreshWindow = false;
                switch (msg.codeY) {
                case THillFortWindow::UPGRADE_BUTTON_1_ID:
                case THillFortWindow::UPGRADE_BUTTON_2_ID:
                case THillFortWindow::UPGRADE_BUTTON_3_ID:
                case THillFortWindow::UPGRADE_BUTTON_4_ID:
                case THillFortWindow::UPGRADE_BUTTON_5_ID:
                case THillFortWindow::UPGRADE_BUTTON_6_ID:
                case THillFortWindow::UPGRADE_BUTTON_7_ID:
                    g_hillFortView->UpgradeSlot(
                        msg.codeY - THillFortWindow::UPGRADE_BUTTON_1_ID, true);
                    refreshWindow = true;
                    break;

                case THillFortWindow::UPGRADE_ALL_BUTTON_ID:
                    g_hillFortView->UpgradeAll();
                    refreshWindow = true;
                    break;

                default:
                    break;
                }
                if (refreshWindow)
                    UpdateHillFort(false);
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = g_hillFortView->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);

            switch (hoverID) {
            case THillFortWindow::HERO_PORTRAIT_ID:
                sprintf(gText,
                        (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                        gpGame->GetCurrHero()->name, gpGame->GetCurrHero()->get_class_name());
                msg.extra = reinterpret_cast<int>(gText);
                break;

            case THillFortWindow::UPGRADE_ALL_BUTTON_ID:
                msg.extra = reinterpret_cast<int>((*GameText)[GENERAL_TEXT_UPGRADE_ALL_CREATURES]);
                break;

            case THillFortWindow::CREATURE_PORTRAIT_1_ID:
            case THillFortWindow::CREATURE_PORTRAIT_2_ID:
            case THillFortWindow::CREATURE_PORTRAIT_3_ID:
            case THillFortWindow::CREATURE_PORTRAIT_4_ID:
            case THillFortWindow::CREATURE_PORTRAIT_5_ID:
            case THillFortWindow::CREATURE_PORTRAIT_6_ID:
            case THillFortWindow::CREATURE_PORTRAIT_7_ID: {
                TCreatureType creature = g_hillFortView->GetCreatureType(
                    hoverID - THillFortWindow::CREATURE_PORTRAIT_1_ID);
                msg.extra = reinterpret_cast<int>(
                    akCreatureTypeTraits[creature].m_plural_name);
                break;
            }

            case THillFortWindow::UPGRADE_BUTTON_1_ID:
            case THillFortWindow::UPGRADE_BUTTON_2_ID:
            case THillFortWindow::UPGRADE_BUTTON_3_ID:
            case THillFortWindow::UPGRADE_BUTTON_4_ID:
            case THillFortWindow::UPGRADE_BUTTON_5_ID:
            case THillFortWindow::UPGRADE_BUTTON_6_ID:
            case THillFortWindow::UPGRADE_BUTTON_7_ID: {
                TCreatureType creature = g_hillFortView->GetCreatureType(
                    hoverID - THillFortWindow::UPGRADE_BUTTON_1_ID);
                sprintf(gText, (*GameText)[GENERAL_TEXT_UPGRADE_FORMAT],
                        akCreatureTypeTraits[creature].m_plural_name);
                msg.extra = reinterpret_cast<int>(gText);
                break;
            }

            default:
                gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
                msg.extra = reinterpret_cast<int>("");
                break;
            }

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = THillFortWindow::ROLLOVER_ID;
            g_hillFortView->BroadcastMessage(msg);
            g_hillFortView->DrawWindow(true, THillFortWindow::ROLLOVER_ID,
                                         THillFortWindow::ROLLOVER_ID);
        }
    }

    if (closeWindow) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// DC764 branches on bFirstUpdate: 766..773 builds the initial palette message;
// 777..778 recalculates and redraws. These are the constructor's final block
// and the handler's post-upgrade block; it has no retail body.
DC_ADDRESS(0x0d76ec, 0x78)
MAC_ADDRESS(0x10a3f4, 0xb4)
DC_LOC(763, 18)
static void UpdateHillFort(bool bFirstUpdate)
{
    if (bFirstUpdate) {
        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
        msg.codeY = THillFortWindow::BACKGROUND_ID;
        msg.extra = gpGame->GetLocalPlayerGamePos();
        g_hillFortView->BroadcastMessage(msg);
    } else {
        g_hillFortView->Recalculate(true);
        g_hillFortView->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                     heroWindow::MAX_WIDGET_ID);
    }
}
