#include "era.h"
#include "era_troops.h"
#include "era_balance.h"
#include "era_shop.h"
#include "text.h"

#include <stdio.h>
#include <string.h>

#include "hillfortwindow.h"

#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "recruit.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "viewarmywindow.h"
#include "widget.h"
#include "winmgr.h"
#include "era_repairs.h"

static THillFortWindow* g_hillFortView;

// Slot and group button images are indexed by EUpgradeState.
static const char* const g_upgradeIconNames[THillFortWindow::UPGRADE_STATE_COUNT] = {
    "aphlf1y.def", "aphlf1g.def", "aphlf1r.def"
};

static const char* const g_upgradeAllIconNames[THillFortWindow::UPGRADE_STATE_COUNT] = {
    "aphlf4y.def", "aphlf4g.def", "aphlf4r.def"
};

// The share of an upgrade's gold cost the Hill Fort charges, by creature
// level 0 to 7 (levels 1 to 8): level / 4, never above 1. The window and
// the AI scale only the gold; other resources cost the full amount.
const float hill_fort_discount[kNumCreatureLevels + 1] = {
    0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f
};

// In the HD edition the window casts the usual drop shadow and its
// background is drawn in the player's colour, like the other dialogs. The
// original has neither.
THillFortWindow::THillFortWindow(const Era::UpgradeVisit* visit)
    : heroWindow(gScreen.originX + 50, gScreen.originY + 50, 652, 348,
                 gHDOptions.active ? SAVEBACK | DROP_SHADOW : SAVEBACK),
      m_visit(visit)
{
    g_hillFortView = this;
    hero* currentHero = gpGame->GetCurrHero();

    Widgets.reserve(NWIDGETS);

    bitmapBorder* background = new bitmapBorder(
        0, 0, 652, 348, BACKGROUND_ID,
        "APhlftBk.pcx",
        widget::BITMAP_BORDER);
    if (gHDOptions.active)
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);
    Widgets.push_back(new textWidget(
        0, 20, 652, 348, m_visit ? m_visit->title : gQuickViewText[HILL_FORT],
        "bigfont.fnt",
        font::HEADING, TITLE_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new bitmapBorder(
        30, 60, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, HERO_PORTRAIT_ID,
        akHeroTraits[currentHero->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBackedTextWidget(
        7, 0x142, 0x27d, 0x13, NULL,
        "smalfont.fnt",
        "APhlftrt.pcx",
        font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, widget::TEXT_WIDGET));
    RolloverWidget = Widgets.back();

    Widgets.push_back(new bitmapBorder(
        293, 274, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, BACKGROUND_ID,
        "Box64x30.pcx",
        widget::BITMAP_BORDER));

    button* newButton = new button(
        294, 275, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOkay.def");
    newButton->set_hotkey(KEYCODE_ESCAPE);
    newButton->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(newButton);

    i32 xStep;
    i32 x;
    i32 y;
    i32 width;
    i32 height;
    i32 i;

    x = 0x6b;
    y = 60;
    width = STACK_ICON_WIDTH;
    height = STACK_ICON_HEIGHT;
    xStep = 0x4c;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        i32 id = CREATURE_PORTRAIT_1_ID + i;
        i32 num_id = CREATURE_NUM_1_ID + i;
        i32 gold_icon_id = GOLD_ICON_1_ID + i;
        i32 gold_cost_id = GOLD_COST_1_ID + i;
        i32 res_icon_id = RES_ICON_1_ID + i;
        i32 resCostId = RES_COST_1_ID + i;
        i32 numY = y + height - caligFont->fs.height;

        Widgets.push_back(new iconWidget(
            x, y, width, height, id,
            "twcrport.def"));
        Widgets.push_back(new textWidget(
            x, numY, width, height, "",
            "Verd10B.fnt",
            font::PRIMARY, num_id, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new iconWidget(
            x - 3, y + 68, 62, 18, gold_icon_id,
            "smalres.def", GOLD));
        Widgets.push_back(new textWidget(
            x - 3, y + 68, 62, 18, "",
            "smalfont.fnt",
            font::PRIMARY, gold_cost_id, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new iconWidget(
            x - 3, y + 88, 62, 18, res_icon_id,
            "smalres.def", GOLD));
        Widgets.push_back(new textWidget(
            x - 3, y + 88, 62, 18, "",
            "smalfont.fnt",
            font::PRIMARY, resCostId, font::RIGHT_JUSTIFIED));
        x += xStep;
    }

    x = 0x68;
    y = 237;
    width = 62;
    height = 20;
    xStep = 0x4c;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        i32 iconId = TOTAL_RES_ICON_1_ID + i;
        i32 costId = TOTAL_RES_COST_1_ID + i;
        Widgets.push_back(new iconWidget(
            x, y, width, height, iconId,
            "smalres.def", i));
        Widgets.push_back(new textWidget(
            x, y, width, height, "",
            "smalfont.fnt",
            font::PRIMARY, costId, font::RIGHT_JUSTIFIED));
        x += xStep;
    }

    x = 0x6b;
    y = 171;
    width = 58;
    height = 29;
    xStep = 0x4c;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        i32 buttonId = UPGRADE_BUTTON_1_ID + i;
        newButton = new button(
            x, y, width, height, buttonId,
            g_upgradeIconNames[UPGRADE_STATE_TOO_EXPENSIVE]);
        newButton->set_hotkey(i + KEYCODE_1);
        Widgets.push_back(newButton);
        x += xStep;
    }

    newButton = new button(
        30, 232, 58, 29, UPGRADE_ALL_BUTTON_ID,
        "aphlf4y.def");
    newButton->set_hotkey(KEYCODE_A);
    Widgets.push_back(newButton);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    UpdateHillFort(true);
}

THillFortWindow::~THillFortWindow()
{
    g_hillFortView = NULL;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Never called.
// The handler switches on widget IDs directly.
i32 THillFortWindow::convertID2HelpID(i32 id) const
{
    if (id < BACKGROUND_ID || id > UPGRADE_BUTTON_7_ID)
        return -1;
    return id - BACKGROUND_ID;
}

void THillFortWindow::DoModal()
{
    Recalculate(false);
    gpWindowManager->DoDialog(this, HillFortWindowHandler);
}

bool CanAfford(const i32 cost[], const i32 playerRes[])
{
    for (i32 i = 0; i < NUM_RESOURCES; i++) {
        if (cost[i] > playerRes[i])
            return false;
    }
    return true;
}

void THillFortWindow::Recalculate(bool DrawDimmedButtons)
{
    message msg;
    i32 i;
    hero* currHero = gpGame->GetCurrHero();

    i32 targets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    const i32 percent = m_visit ? m_visit->quote(currHero, targets) : 100;
    bool upgrade_all_valid = false;
    bool all_upgraded = true;
    memset(totalCost, 0, sizeof totalCost);

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TUpgradeSlot& s = slot[i];
        s.m_countText[0] = 0;
        s.m_goldCost[0] = 0;
        s.m_resourceCost[0] = 0;
        s.m_resourceIndex = -1;
        s.m_type = currHero->heroArmy.armies[i];
        s.m_count = currHero->heroArmy.numTroops[i];
        s.m_upgrade = TCreatureType(m_visit ? targets[i] : Era::hillFort(s.m_type));
        // ERA charges by the level of the upgraded creature.
        const TCreatureType priced = Era::plugins() && !m_visit && s.m_upgrade != eCreatureNone
            ? s.m_upgrade : s.m_type;
        s.m_level = s.m_type == eCreatureNone ? 0 : akCreatureTypeTraits[priced].level;
        Era::countText(s.m_countText, s.m_count);
        memset(s.m_cost, 0, sizeof s.m_cost);

        if (s.m_upgrade != eCreatureNone) {
            upgrade_all_valid = true;
            all_upgraded = false;
            if (m_visit == NULL && (s.m_level == 0 || Era::freePromotion(s.m_type))) {
                strcpy(s.m_goldCost, (*GameText)[GENERAL_TEXT_FREE]);
                strcpy(s.m_resourceCost, "");
            } else {
                get_upgrade_cost(s.m_type,
                                 s.m_upgrade,
                                 s.m_count, s.m_cost);
                float rate = m_visit ? percent / 100.0f : Era::hillRate(currHero, s.m_level);
                s.m_cost[GOLD] = static_cast<i32>(s.m_cost[GOLD] * rate);
                totalCost[GOLD] += s.m_cost[GOLD];
                for (i32 r = 0; r < GOLD; r++) {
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

        i32 portraitId = CREATURE_PORTRAIT_1_ID + i;
        i32 num_id = CREATURE_NUM_1_ID + i;
        i32 gold_icon_id = GOLD_ICON_1_ID + i;
        i32 gold_cost_id = GOLD_COST_1_ID + i;
        i32 res_icon_id = RES_ICON_1_ID + i;
        i32 res_cost_id = RES_COST_1_ID + i;
        i32 button_id = UPGRADE_BUTTON_1_ID + i;

        if (s.m_type != eCreatureNone && s.m_count > 0) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.codeY = portraitId;
            msg.extra = s.m_type + CREATURE_PORTRAIT_FIRST_FRAME;
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = num_id;
            msg.extra = reinterpret_cast<intptr_t>(s.m_countText);
            BroadcastMessage(msg);

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = gold_cost_id;
            msg.extra = reinterpret_cast<intptr_t>(s.m_goldCost);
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
                msg.extra = reinterpret_cast<intptr_t>(s.m_resourceCost);
                BroadcastMessage(msg);
            }

            if (s.m_upgrade == eCreatureNone) {
                s.m_state = UPGRADE_STATE_NONE;
            } else if (CanAfford(s.m_cost, gpCurPlayer->resources)) {
                s.m_state = UPGRADE_STATE_AFFORDABLE;
            } else {
                s.m_state = UPGRADE_STATE_TOO_EXPENSIVE;
            }

            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_ICON_NAME;
            msg.codeY = button_id;
            msg.extra = reinterpret_cast<intptr_t>(g_upgradeIconNames[s.m_state]);
            BroadcastMessage(msg);
        } else {
#if HOMM3_FIX_BUGS
            // Upgrade All visits every slot, including the hidden ones.
            s.m_state = UPGRADE_STATE_NONE;
#endif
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
        i32 iconID = TOTAL_RES_ICON_1_ID + i;
        i32 totalID = TOTAL_RES_COST_1_ID + i;
        char totalCostText[10];
        if (totalCost[i] > 0) {
            sprintf(totalCostText, "%d", totalCost[i]);
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = totalID;
            msg.extra = reinterpret_cast<intptr_t>(totalCostText);
            BroadcastMessage(msg);
        } else {
            strcpy(totalCostText, "");
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = totalID;
            msg.extra = reinterpret_cast<intptr_t>(totalCostText);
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
    msg.extra = reinterpret_cast<intptr_t>(g_upgradeAllIconNames[UpgradeAllButtonState]);
    BroadcastMessage(msg);
}

void THillFortWindow::UpgradeSlot(i32 which, bool show_message)
{
    switch (slot[which].m_state) {
    case UPGRADE_STATE_NONE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_ALREADY_UPGRADED],
                         NORMAL_DIALOG_DEFAULT);
        break;

    case UPGRADE_STATE_TOO_EXPENSIVE:
        if (show_message)
            NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_CANNOT_AFFORD_ONE],
                         NORMAL_DIALOG_DEFAULT);
        break;

    case UPGRADE_STATE_AFFORDABLE:
        if (slot[which].m_type != eCreatureNone && slot[which].m_count > 0
            && slot[which].m_upgrade != eCreatureNone) {
            TCreatureType upgraded =
                slot[which].m_upgrade;
            Era::Troops::train(gpGame->GetCurrHero()->heroArmy, which, upgraded);
            gpGame->GetCurrHero()->heroArmy.armies[which] = upgraded;
            for (i32 i = 0; i < NUM_RESOURCES; i++)
                gpCurPlayer->resources[i] -= slot[which].m_cost[i];
        }
        break;
    }
}

void THillFortWindow::UpgradeAll()
{
    switch (UpgradeAllButtonState) {
    case UPGRADE_STATE_NONE:
        NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_ALL_UPGRADED],
                     NORMAL_DIALOG_DEFAULT);
        break;
    case UPGRADE_STATE_TOO_EXPENSIVE:
        NormalDialog((*GameText)[GENERAL_TEXT_HILL_FORT_CANNOT_AFFORD_ALL],
                     NORMAL_DIALOG_DEFAULT);
        break;
    case UPGRADE_STATE_AFFORDABLE:
        for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            UpgradeSlot(i, false);
        break;
    }
}

void THillFortWindow::HandleClick(message& msg)
{
    bool rightClick =
        (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0;

    switch (msg.codeY) {
    case HERO_PORTRAIT_ID:
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                gpGame->GetCurrHero()->get_name(), gpGame->GetCurrHero()->get_class_name());
        if (rightClick)
            NormalDialog(gText, NORMAL_DIALOG_POPUP);
        else
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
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
        // fall through: the count row shares the portrait row's popup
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
                TViewArmyWindow view_army_window(
                    creature, VIEW_ARMY_X, VIEW_CREATURE_Y, !rightClick);
                view_army_window.CenterWindow();
                if (rightClick)
                    view_army_window.QuickView();
                else
                    view_army_window.DoModal();
            }
        }
        break;
    }
}

i32 THillFortWindow::HillFortWindowHandler(message& msg)
{
    static i32 lastIMHoverID = NO_WIDGET_ID;

    bool closeWindow = false;
    PollSound();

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
                    g_hillFortView->UpdateHillFort(false);
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        i32 hoverID = g_hillFortView->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_HOVER_POINTER, mouseManager::DEFAULT_SET);

            switch (hoverID) {
            case THillFortWindow::HERO_PORTRAIT_ID:
                sprintf(gText,
                        (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
                        gpGame->GetCurrHero()->get_name(), gpGame->GetCurrHero()->get_class_name());
                msg.extra = reinterpret_cast<intptr_t>(gText);
                break;

            case THillFortWindow::UPGRADE_ALL_BUTTON_ID:
                msg.extra = reinterpret_cast<intptr_t>((*GameText)[GENERAL_TEXT_UPGRADE_ALL_CREATURES]);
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
                msg.extra = reinterpret_cast<intptr_t>(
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
                msg.extra = reinterpret_cast<intptr_t>(gText);
                break;
            }

            default:
                gpMouseManager->SetPointer(
                    mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
                msg.extra = reinterpret_cast<intptr_t>("");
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

void THillFortWindow::UpdateHillFort(bool bFirstUpdate)
{
    if (bFirstUpdate) {
        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
        msg.codeY = THillFortWindow::BACKGROUND_ID;
        msg.extra = gpGame->GetLocalPlayerGamePos();
        BroadcastMessage(msg);
    } else {
        Recalculate(true);
        DrawWindow(true);
    }
}
