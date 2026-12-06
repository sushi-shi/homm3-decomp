#include "text.h"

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

static void UpdateHillFort(bool bFirstUpdate);

static THillFortWindow* g_hillFortWindow;

// Snapshot the creature type before reading the map version.

// The float row is bounded exactly.
static const char* const g_upgradeIconNames[3] = {
    "aphlf1y.def", "aphlf1g.def", "aphlf1r.def"
};

static const char* const g_upgradeAllIconNames[3] = {
    "aphlf4y.def", "aphlf4g.def", "aphlf4r.def"
};

const float hill_fort_discount[7] = {
    0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 1.0f
};

THillFortWindow::THillFortWindow()
    : heroWindow(50, 50, 652, 348, SAVEBACK)
{
    g_hillFortWindow = this;
    hero* currentHero = gpGame->GetCurrHero();

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(
        0, 0, 652, 348, BACKGROUND_ID,
        "APhlftBk.pcx",
        0x800));
    Widgets.push_back(new textWidget(
        0, 20, 652, 348, gQuickViewText[HILL_FORT],
        "bigfont.fnt",
        font::HEADING, TITLE_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new bitmapBorder(
        30, 60, 58, 64, HERO_PORTRAIT_ID,
        akHeroTraits[currentHero->portrait].m_large_portrait_name, 0x800));
    Widgets.push_back(new bitmapBackedTextWidget(
        7, 0x142, 0x27d, 0x13, NULL,
        "smalfont.fnt",
        "APhlftrt.pcx",
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 8));
    RolloverWidget = Widgets.back();

    Widgets.push_back(new bitmapBorder(
        293, 274, 66, 32, BACKGROUND_ID,
        "Box64x30.pcx",
        0x800));

    button* okay = new button(
        294, 275, 64, 30, DIALOG_RETURN_OK,
        "iOkay.def",
        0, 1, false, 0, 2);
    okay->set_hotkey(KEYCODE_ESCAPE);
    okay->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(okay);

    int i;
    int slotX = 0x68;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; slotX += 0x4c, ++i) {
        int id = CREATURE_PORTRAIT_1_ID + i;
        int num_id = CREATURE_NUM_1_ID + i;
        int gold_icon_id = GOLD_ICON_1_ID + i;
        int gold_cost_id = GOLD_COST_1_ID + i;
        int res_icon_id = RES_ICON_1_ID + i;
        int resCostId = RES_COST_1_ID + i;
        int numY = 0x7c - caligFont->fs.height;

        Widgets.push_back(new iconWidget(
            slotX + 3, 60, 58, 64, id,
            "twcrport.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            slotX + 3, numY, 58, 64, "",
            "Verd10B.fnt",
            font::PRIMARY, num_id, font::RIGHT_JUSTIFIED, 0, 8));
        Widgets.push_back(new iconWidget(
            slotX, 128, 62, 18, gold_icon_id,
            "smalres.def",
            6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            slotX, 128, 62, 18, "",
            "smalfont.fnt",
            font::PRIMARY, gold_cost_id, font::RIGHT_JUSTIFIED, 0, 8));
        Widgets.push_back(new iconWidget(
            slotX, 148, 62, 18, res_icon_id,
            "smalres.def",
            6, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            slotX, 148, 62, 18, "",
            "smalfont.fnt",
            font::PRIMARY, resCostId, font::RIGHT_JUSTIFIED, 0, 8));
    }

    slotX = 0x68;
    for (i = 0; i < NUM_RESOURCES; slotX += 0x4c, ++i) {
        Widgets.push_back(new iconWidget(
            slotX, 237, 62, 20, TOTAL_RES_ICON_1_ID + i,
            "smalres.def",
            i, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new textWidget(
            slotX, 237, 62, 20, "",
            "smalfont.fnt",
            font::PRIMARY, TOTAL_RES_COST_1_ID + i,
            font::RIGHT_JUSTIFIED, 0, 8));
    }

    slotX = 0x6b;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; slotX += 0x4c, ++i) {
        button* upgrade = new button(
            slotX, 171, 58, 29, UPGRADE_BUTTON_1_ID + i,
            g_upgradeIconNames[UPGRADE_STATE_TOO_EXPENSIVE], 0, 1, false, 0, 2);
        upgrade->set_hotkey(i + 2);
        Widgets.push_back(upgrade);
    }

    button* upgradeAll = new button(
        30, 232, 58, 29, UPGRADE_ALL_BUTTON_ID,
        "aphlf4y.def",
        0, 1, false, 0, 2);
    upgradeAll->set_hotkey(KEYCODE_A);
    Widgets.push_back(upgradeAll);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    UpdateHillFort(true);
}

THillFortWindow::~THillFortWindow()
{
    g_hillFortWindow = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

int THillFortWindow::convertID2HelpID(int id) const
{
    if (id < BACKGROUND_ID || id > UPGRADE_BUTTON_7_ID)
        return -1;
    return id - BACKGROUND_ID;
}

void THillFortWindow::DoModal()
{
    Recalculate(false);
    gpWindowManager->DoDialog(this, HillFortWindowHandler, 0);
}

inline bool CanAfford(const long* cost, const long* playerRes)
{
    for (int i = 0; i < NUM_RESOURCES; i++) {
        if (cost[i] > playerRes[i])
            return false;
    }
    return true;
}

// The clear order at entry is szGoldCost, szResourceCost, resourceIndex,
// szCount. The resourceIndex == -1 arm comes first. The affordability verdict
// is two constant stores on the loop's two exits (hence the goto), not a
// ternary.
void THillFortWindow::Recalculate(bool DrawDimmedButtons)
{
    message msg;
    msg.id = 0;
    msg.codeX = 0;
    msg.codeY = 0;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.extra = 0;
    msg.window = NULL;

    hero* currHero = gpGame->GetCurrHero();

    bool upgrade_all_valid = false;
    bool all_upgraded = true;
    ZeroMemory(totalCost, sizeof totalCost);

    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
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

        TCreatureType creatureType = s.m_type;
        if (gpGame->isBaseCreature(creatureType)) {
            upgrade_all_valid = true;
            all_upgraded = false;
            if (s.m_level == 0) {
                strcpy(s.m_goldCost, (*GameText)[GENERAL_TEXT_FREE]);
                strcpy(s.m_resourceCost, "");
            } else {
                TCreatureType upgraded;
                TCreatureType baseType = s.m_type;
                upgraded = gpGame->upgradedCreatureType(baseType);
                get_upgrade_cost(s.m_type, upgraded, s.m_count, s.m_cost);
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

            msg.id = MESSAGE_WIDGET;
            if (s.m_resourceIndex == -1) {
                msg.codeX = widget::WIDGET_CLEAR_STATUS;
                msg.codeY = res_icon_id;
                msg.extra = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
                BroadcastMessage(msg);
            } else {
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

            TCreatureType stateType = s.m_type;
            if (!gpGame->isBaseCreature(stateType)) {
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

    char totalCostText[10];
    for (int t = 0; t < NUM_RESOURCES; t++) {
        int totalID = TOTAL_RES_COST_1_ID + t;
        if (totalCost[t] > 0) {
            sprintf(totalCostText, "%d", totalCost[t]);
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
            msg.codeY = totalID - (TOTAL_RES_COST_1_ID - TOTAL_RES_ICON_1_ID);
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

void THillFortWindow::UpgradeSlot(int which, bool show_message)
{
    switch (slot[which].m_state) {
    case UPGRADE_STATE_NONE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_ALREADY_UPGRADED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;

    case UPGRADE_STATE_AFFORDABLE:
        if (slot[which].m_type != eCreatureNone && slot[which].m_count > 0) {
            TCreatureType creatureType = slot[which].m_type;
            if (gpGame->isBaseCreature(creatureType)) {
                TCreatureType upgraded;
                TCreatureType baseType = slot[which].m_type;
                upgraded = gpGame->upgradedCreatureType(baseType);

                gpGame->GetCurrHero()->heroArmy.armies[which] = upgraded;
                for (int i = 0; i < NUM_RESOURCES; i++)
                    gpCurPlayer->resources[i] -= slot[which].m_cost[i];
            }
        }
        break;

    case UPGRADE_STATE_TOO_EXPENSIVE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_CANNOT_AFFORD_ONE],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    }
}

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

void THillFortWindow::HandleClick(message& msg)
{
    unsigned char rightClick =
        (static_cast<unsigned int>(msg.qualifier) >> 9) & 1;

    switch (msg.codeY) {
    case HERO_PORTRAIT_ID:
        sprintf(gText,
                GameText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
                gpGame->GetCurrHero()->name, gpGame->GetCurrHero()->getClassName());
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
        msg.codeY -= CREATURE_NUM_1_ID - CREATURE_PORTRAIT_1_ID;
        // fall through: the count row shares the portrait row's popup
    case CREATURE_PORTRAIT_1_ID:
    case CREATURE_PORTRAIT_2_ID:
    case CREATURE_PORTRAIT_3_ID:
    case CREATURE_PORTRAIT_4_ID:
    case CREATURE_PORTRAIT_5_ID:
    case CREATURE_PORTRAIT_6_ID:
    case CREATURE_PORTRAIT_7_ID:
        {
            int creature =
                g_hillFortWindow->GetCreatureType(msg.codeY - CREATURE_PORTRAIT_1_ID);
            if (creature == eCreatureNone)
                break;
            TViewArmyWindow view_army_window(creature, 119, 32, !rightClick);
            view_army_window.CenterWindow(-1, -1);
            if (rightClick)
                view_army_window.QuickView();
            else
                view_army_window.DoModal();
        }
        break;
    }
}

static int HillFortWindowHandler(message& msg)
{
    static int lastIMHoverID = -1;

    PollSound();
    bool closeWindow = false;

    if (msg.id == MESSAGE_KEY_DOWN) {
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            g_hillFortWindow->HandleClick(msg);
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
                    g_hillFortWindow->UpgradeSlot(
                        msg.codeY - THillFortWindow::UPGRADE_BUTTON_1_ID, true);
                    refreshWindow = true;
                    break;

                case THillFortWindow::UPGRADE_ALL_BUTTON_ID:
                    g_hillFortWindow->UpgradeAll();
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
        int hoverID = g_hillFortWindow->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID == lastIMHoverID)
            return MESSAGE_DISPATCH_CONSUME;

        lastIMHoverID = hoverID;
        gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);

        switch (hoverID) {
        case THillFortWindow::HERO_PORTRAIT_ID:
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                    gpGame->GetCurrHero()->name, gpGame->GetCurrHero()->getClassName());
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
        case THillFortWindow::CREATURE_PORTRAIT_7_ID:
            msg.extra = reinterpret_cast<int>(akCreatureTypeTraits[
                g_hillFortWindow->GetCreatureType(
                    hoverID - THillFortWindow::CREATURE_PORTRAIT_1_ID)].m_plural_name);
            break;

        case THillFortWindow::UPGRADE_BUTTON_1_ID:
        case THillFortWindow::UPGRADE_BUTTON_2_ID:
        case THillFortWindow::UPGRADE_BUTTON_3_ID:
        case THillFortWindow::UPGRADE_BUTTON_4_ID:
        case THillFortWindow::UPGRADE_BUTTON_5_ID:
        case THillFortWindow::UPGRADE_BUTTON_6_ID:
        case THillFortWindow::UPGRADE_BUTTON_7_ID:
            sprintf(gText, (*GameText)[GENERAL_TEXT_UPGRADE_FORMAT],
                    akCreatureTypeTraits[
                        g_hillFortWindow->GetCreatureType(
                            hoverID - THillFortWindow::UPGRADE_BUTTON_1_ID)].m_plural_name);
            msg.extra = reinterpret_cast<int>(gText);
            break;

        default:
            gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            msg.extra = reinterpret_cast<int>("");
            break;
        }

        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = THillFortWindow::ROLLOVER_ID;
        g_hillFortWindow->BroadcastMessage(msg);
        g_hillFortWindow->DrawWindow(true, THillFortWindow::ROLLOVER_ID,
                                     THillFortWindow::ROLLOVER_ID);
        return MESSAGE_DISPATCH_CONSUME;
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

// These are the constructor's final block and the handler's post-upgrade
// block.
static void UpdateHillFort(bool bFirstUpdate)
{
    if (bFirstUpdate) {
        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
        msg.codeY = THillFortWindow::BACKGROUND_ID;
        msg.extra = gpGame->GetLocalPlayerGamePos();
        g_hillFortWindow->BroadcastMessage(msg);
    } else {
        g_hillFortWindow->Recalculate(true);
        g_hillFortWindow->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                     heroWindow::MAX_WIDGET_ID);
    }
}
