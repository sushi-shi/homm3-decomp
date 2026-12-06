#include "includes.h"

#include <stdio.h>
#include <string.h>

#include "combatresultswindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "font.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

static TCombatResultsWindow* g_combatResultsWindow;

#ifdef min
#undef min
#endif

// There is deliberately NO Widgets.reserve(): this constructor grows the
// vector organically.

//   1. The loss run's `rowX` must be DERIVED from the loop counter. Frame
//      exact. (+3.2%)
//   2. Binding the strongest-stack walks' record to a reference
//      (`army& stack = gpCombatManager->armies[side][slot]`) instead of
//      respelling the subscript at each field. (+0.1%)
//   3. Reading monInfoAIValue ONCE into a local. (+0.1%)

TCombatResultsWindow::TCombatResultsWindow(const hero* attacker,
    const hero* defender, int my_side, int winning_side,
    bool is_siege, int experience)
    : heroWindow(165, 19, 470, 561, DROP_SHADOW)
{
    g_combatResultsWindow = this;

    long amount;
    TCreatureType type;
    int iDeadArmyTypes[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    int iDeadArmyNumTroops[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];

    // The hero whose result the window narrates.
    const hero* const my_hero = my_side == 0 ? attacker : defender;

    int iTtlDeadArmies[combatManager::NUM_SIDES];
    char cText[100];
    int firstX;

    Widgets.push_back(new bitmapBorder(
        0, 0, 470, 561, BACKGROUND_ID, "CPResult.pcx", 0x800));
    static_cast<bitmapBorder*>(Widgets.back())->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());

    Widgets.push_back(new textWidget(
        0, 290, 466, 100, (*GameText)[GENERAL_TEXT_BATTLEFIELD_CASUALTIES], "BigFont.fnt",
        font::HEADING_HIGHLIGHT, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        0, 320, 466, 100, (*GameText)[GENERAL_TEXT_ATTACKER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        0, 412, 466, 100, (*GameText)[GENERAL_TEXT_DEFENDER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, 8));

    if (attacker) {
        Widgets.push_back(new textWidget(
            89, 37, 115, 20, attacker->name, "smalfont.fnt", font::WHITE,
            ATTACKER_NAME_ID, font::LEFT_JUSTIFIED, 0, 8));
        Widgets.push_back(new bitmapBorder(
            21, 38, 58, 64, ATTACKER_PORTRAIT_ID,
            akHeroTraits[attacker->portrait].m_large_portrait_name, 0x800));
    } else {
        // No hero on this side: name the side's strongest surviving stack
        // instead, ranked by the embedded traits row's AI value, and say it
        // in the plural as soon as more than one stack is alive. The war
        // machine (0x95) never counts.
        amount = 0;
        type = TCreatureType(0);
        int numMons = 0;
        for (int slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[0][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                int value = stack.sMonInfo.AI_value;
                if (value > amount) {
                    amount = value;
                    type = TCreatureType(slot);
                }
            }
        }
        Widgets.push_back(new textWidget(
            89, 37, 115, 20,
            numMons > 1
                ? gpCombatManager->Armies[0][type].sMonInfo.m_plural_name
                : gpCombatManager->Armies[0][type].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, ATTACKER_NAME_ID, font::LEFT_JUSTIFIED,
            0, 8));
        Widgets.push_back(new iconWidget(
            21, 38, 58, 64, ATTACKER_PORTRAIT_ID, "TwCrPort.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[0][type].armyType + 2);
    }

    Widgets.push_back(new textWidget(
        83, 112, 65, 20, NULL, "smalfont.fnt", font::WHITE,
        ATTACKER_STATUS_ID, font::RIGHT_JUSTIFIED, 0, 8));

    if (defender) {
        Widgets.push_back(new textWidget(
            266, 37, 115, 20, defender->name, "smalfont.fnt", font::WHITE,
            DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED, 0, 8));
        Widgets.push_back(new bitmapBorder(
            392, 38, 58, 64, DEFENDER_PORTRAIT_ID,
            akHeroTraits[defender->portrait].m_large_portrait_name, 0x800));
    } else {
        amount = 0;
        type = TCreatureType(0);
        int numMons = 0;
        for (int slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[1][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                int value = stack.sMonInfo.AI_value;
                if (value > amount) {
                    amount = value;
                    type = TCreatureType(slot);
                }
            }
        }
        Widgets.push_back(new textWidget(
            266, 37, 115, 20,
            numMons > 1
                ? gpCombatManager->Armies[1][type].sMonInfo.m_plural_name
                : gpCombatManager->Armies[1][type].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED,
            0, 8));
        Widgets.push_back(new iconWidget(
            392, 38, 58, 64, DEFENDER_PORTRAIT_ID, "TwCrPort.def",
            0, 0, true, 0, iconWidget::ICON_STYLE_PLAIN));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[1][type].armyType + 2);
    }

    Widgets.push_back(new textWidget(
        266, 38, 115, 20, NULL, "smalfont.fnt", font::WHITE,
        DEFENDER_STATUS_ID, font::LEFT_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(
        17, 116, 84, 20,
        winning_side == 0 ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED,
        0, 8));
    Widgets.push_back(new textWidget(
        367, 116, 84, 20,
        winning_side == 1 ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED,
        0, 8));

    int videoId;
    if (my_side == winning_side) {
        if (gbSurrenderWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ENEMY_SURRENDERED]);
        else if (gbRetreatWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ENEMY_FLED]);
        else
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_VICTORY]);
        if (my_hero) {
            char cTemp[150];
            sprintf(cTemp, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_EXPERIENCE_FORMAT],
                my_hero->name, experience);
            strcat(gText, cTemp);
        }
        if (is_siege && my_hero == defender) {
            videoId = 4;
            combatMusic = 2;
        } else {
            videoId = 0;
            combatMusic = 0;
        }
    } else if (my_hero) {
        if (gbSurrenderWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_SURRENDERED_FORMAT], my_hero->name);
        else if (gbRetreatWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_FLED_FORMAT], my_hero->name);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_DEFEATED_FORMAT], my_hero->name);
        if (is_siege && my_hero == defender) {
            videoId = 1;
            combatMusic = 5;
        } else if (gbSurrenderWin) {
            videoId = 3;
            combatMusic = 4;
        } else if (gbRetreatWin) {
            videoId = 2;
            combatMusic = 3;
        } else {
            videoId = 5;
            combatMusic = 1;
        }
    } else {
        if (gbSurrenderWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_SURRENDERED]);
        else if (gbRetreatWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_FLED]);
        else
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_DEFEATED]);
        if (is_siege) {
            videoId = 1;
            combatMusic = 5;
        } else if (gbSurrenderWin) {
            videoId = 3;
            combatMusic = 4;
        } else if (gbRetreatWin) {
            videoId = 2;
            combatMusic = 3;
        } else {
            videoId = 5;
            combatMusic = 1;
        }
    }

    Widgets.push_back(new textWidget(
        68, 202, 332, 70, gText, "smalfont.fnt", font::WHITE,
        RESULTS_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    // Reuse those typed locals here.
    for (int side = 0; side < combatManager::NUM_SIDES; side++) {
        iTtlDeadArmies[side] = 0;
        for (int slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            type = gpCombatManager->Armies[side][slot].armyType;
            amount = gpCombatManager->Armies[side][slot].origNumTroops
                - gpCombatManager->Armies[side][slot].numTroops;
            if (type != eCreatureNone && amount > 0) {
                int row;
                for (row = 0; row < iTtlDeadArmies[side]; row++)
                    if (iDeadArmyTypes[side][row] == type)
                        break;
                if (row < iTtlDeadArmies[side]) {
                    iDeadArmyNumTroops[side][row] += amount;
                } else {
                    iDeadArmyTypes[side][row] = type;
                    iDeadArmyNumTroops[side][row] = amount;
                    iTtlDeadArmies[side]++;
                }
            }
        }
    }

    for (int lossSide = 0; lossSide < 2; lossSide++) {
        int rowY = lossSide ? 440 : 343;
        if (iTtlDeadArmies[lossSide] <= 0)
            Widgets.push_back(new textWidget(
                42, rowY + 10, 384, 36, (*GameText)[GENERAL_TEXT_NONE],
                "smalfont.fnt", font::PRIMARY, BACKGROUND_ID,
                font::CENTER_JUSTIFIED, 0, 8));
        int iMaxToShow = min(iTtlDeadArmies[lossSide], 7);
        firstX = (468 - 42 * iMaxToShow) / 2 + 11;
        for (int row = 0; row < iMaxToShow; row++) {
            int x = firstX + 42 * row;
            Widgets.push_back(new iconWidget(
                x, rowY, 32, 32, BACKGROUND_ID, "cprsmall.def",
                iDeadArmyTypes[lossSide][row] + 2, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            sprintf(cText, "%d", iDeadArmyNumTroops[lossSide][row]);
            Widgets.push_back(new textWidget(
                x - 5, rowY + 38, 32, 32, cText, "smalfont.fnt",
                font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, 8));
        }
    }

    Widgets.push_back(new bitmapBorder(
        384, 506, 66, 32, BACKGROUND_ID, "Box64x30.pcx", 0x800));

    button* accept = new button(
        385, 507, 64, 30, DIALOG_RETURN_OK, "iOkay.def",
        0, 1, false, 0, 2);
    accept->set_hotkey(KEYCODE_ENTER);
    accept->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(accept);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    VideoOpen(videoId, 272, 89, 0, 0, 1, true, true);
}

TCombatResultsWindow::~TCombatResultsWindow()
{
    g_combatResultsWindow = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

int TCombatResultsWindow::Open(int newPriority, bool update)
{
    int result = heroWindow::Open(newPriority, false);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    VideoDrawCurrentFrame();
    if (update)
        gpWindowManager->UpdateScreen();
    return result;
}

void TCombatResultsWindow::Close(bool update)
{
    VideoClose();
    heroWindow::Close(update);
}

static int CombatResultsWindowHandler(message& msg);

void TCombatResultsWindow::DoModal()
{
    gpWindowManager->DoDialog(this, CombatResultsWindowHandler, 0);
}

static int CombatResultsWindowHandler(message& msg)
{
    static int lastIMHoverID = -1;
    bool exitFlag = false;

    PollSound();

    if (msg.id != MESSAGE_KEY_DOWN) {
        if (msg.id == MESSAGE_WIDGET
            && msg.codeX == widget::WIDGET_DESELECT
            && msg.codeY == DIALOG_RETURN_OK)
            exitFlag = true;
    }

    unsigned long deadline = giDialogTimeout;
    if (deadline > 0
        && GameTime::IsPast(deadline)) {
        msg.codeY = DIALOG_RETURN_OK;
        exitFlag = true;
    }

    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        giDialogTimeout = 0;
        return MESSAGE_DISPATCH_FORWARD;
    }

    return MESSAGE_DISPATCH_CONSUME;
}
