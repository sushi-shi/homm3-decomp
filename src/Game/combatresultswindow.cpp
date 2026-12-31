#include "includes.h"
#include "era.h"

#include <stdio.h>
#include <string.h>

#include "combatresultswindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "font.h"
#include "game.h"
#include "hdtext.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "era_rematch.h"

// A side without a hero uses the portrait of the stack with the largest
// AI value. Casualties are combined by creature type for each side.
TCombatResultsWindow::TCombatResultsWindow(const hero* attacker,
    const hero* defender, i32 my_side, i32 winning_side,
    bool is_siege, i32 experience)
    : heroWindow(gScreen.originX + (LAYOUT_WIDTH - WINDOW_WIDTH) / 2,
                 gScreen.originY + (LAYOUT_HEIGHT - WINDOW_HEIGHT) / 2,
                 WINDOW_WIDTH, WINDOW_HEIGHT,
                 DROP_SHADOW)
{
    const hero* const my_hero = my_side == COMBAT_ATTACKER ? attacker : defender;

    Widgets.push_back(new bitmapBorder(
        0, 0, 470, 561, BACKGROUND_ID, "CPResult.pcx", widget::BITMAP_BORDER));
    static_cast<bitmapBorder*>(Widgets.back())->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());

    Widgets.push_back(new textWidget(
        0, 290, 466, 100, (*GameText)[GENERAL_TEXT_BATTLEFIELD_CASUALTIES], "BigFont.fnt",
        font::HEADING_HIGHLIGHT, BACKGROUND_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        0, 320, 466, 100, (*GameText)[GENERAL_TEXT_ATTACKER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        0, 412, 466, 100, (*GameText)[GENERAL_TEXT_DEFENDER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED));

    if (attacker) {
        Widgets.push_back(new textWidget(
            89, 37, 115, 20, attacker->get_name(), "smalfont.fnt", font::WHITE,
            ATTACKER_NAME_ID, font::LEFT_JUSTIFIED));
        Widgets.push_back(new bitmapBorder(
            21, 38, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, ATTACKER_PORTRAIT_ID,
            akHeroTraits[attacker->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    } else {
        // Count occupied slots except the arrow tower. The plural name
        // depends on the number of stacks, regardless of troop counts.
        i32 bestSlot = 0;
        i32 bestValue = 0;
        i32 value;
        i32 slot;
        i32 numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[COMBAT_ATTACKER][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                value = stack.sMonInfo.AI_value;
                if (value > bestValue) {
                    bestValue = value;
                    bestSlot = slot;
                }
            }
        }
        Widgets.push_back(new textWidget(
            89, 37, 115, 20,
            numMons > 1
                ? gpCombatManager->Armies[COMBAT_ATTACKER][bestSlot].sMonInfo.m_plural_name
                : gpCombatManager->Armies[COMBAT_ATTACKER][bestSlot].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, ATTACKER_NAME_ID, font::LEFT_JUSTIFIED));
        Widgets.push_back(new iconWidget(
            21, 38, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, ATTACKER_PORTRAIT_ID,
            "TwCrPort.def"));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[COMBAT_ATTACKER][bestSlot].armyType
                + CREATURE_PORTRAIT_FIRST_FRAME);
    }

    Widgets.push_back(new textWidget(
        83, 112, 65, 20, NULL, "smalfont.fnt", font::WHITE,
        ATTACKER_STATUS_ID, font::RIGHT_JUSTIFIED));

    if (defender) {
        Widgets.push_back(new textWidget(
            266, 37, 115, 20, defender->get_name(), "smalfont.fnt", font::WHITE,
            DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new bitmapBorder(
            392, 38, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, DEFENDER_PORTRAIT_ID,
            akHeroTraits[defender->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    } else {
        i32 bestSlot = 0;
        i32 bestValue = 0;
        i32 value;
        i32 slot;
        i32 numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[COMBAT_DEFENDER][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                value = stack.sMonInfo.AI_value;
                if (value > bestValue) {
                    bestValue = value;
                    bestSlot = slot;
                }
            }
        }
        Widgets.push_back(new textWidget(
            266, 37, 115, 20,
            numMons > 1
                ? gpCombatManager->Armies[COMBAT_DEFENDER][bestSlot].sMonInfo.m_plural_name
                : gpCombatManager->Armies[COMBAT_DEFENDER][bestSlot].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED));
        Widgets.push_back(new iconWidget(
            392, 38, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, DEFENDER_PORTRAIT_ID,
            "TwCrPort.def",
            0, 0, true));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[COMBAT_DEFENDER][bestSlot].armyType
                + CREATURE_PORTRAIT_FIRST_FRAME);
    }

    // The empty status label starts one pixel below the defender's name.
    Widgets.push_back(new textWidget(
        266, 38, 115, 20, NULL, "smalfont.fnt", font::WHITE,
        DEFENDER_STATUS_ID, font::LEFT_JUSTIFIED));

    Widgets.push_back(new textWidget(
        17, 116, 84, 20,
        winning_side == COMBAT_WINNER_LEFT ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        367, 116, 84, 20,
        winning_side == COMBAT_WINNER_RIGHT ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED));

    i32 videoId;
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
                my_hero->get_name(), experience);
            strcat(gText, cTemp);
        }
        if (is_siege && my_hero == defender) {
            videoId = VIDEO_ID_DEFEND_CASTLE;
            combatMusic = COMBAT_MUSIC_DEFEND_CASTLE;
        } else {
            videoId = VIDEO_ID_WIN_BATTLE;
            combatMusic = COMBAT_MUSIC_WIN_BATTLE;
        }
    } else if (my_hero) {
        if (gbSurrenderWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_SURRENDERED_FORMAT], my_hero->get_name());
        else if (gbRetreatWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_FLED_FORMAT], my_hero->get_name());
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_DEFEATED_FORMAT], my_hero->get_name());
        if (is_siege && my_hero == defender) {
            videoId = VIDEO_ID_LOSE_CASTLE;
            combatMusic = COMBAT_MUSIC_LOSE_CASTLE;
        } else if (gbSurrenderWin) {
            videoId = VIDEO_ID_SURRENDER;
            combatMusic = COMBAT_MUSIC_SURRENDER;
        } else if (gbRetreatWin) {
            videoId = VIDEO_ID_RETREAT;
            combatMusic = COMBAT_MUSIC_RETREAT;
        } else {
            videoId = VIDEO_ID_LOSE_BATTLE;
            combatMusic = COMBAT_MUSIC_LOSE_BATTLE;
        }
    } else {
        if (gbSurrenderWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_SURRENDERED]);
        else if (gbRetreatWin)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_FLED]);
        else
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_ARMY_DEFEATED]);
        if (is_siege) {
            videoId = VIDEO_ID_LOSE_CASTLE;
            combatMusic = COMBAT_MUSIC_LOSE_CASTLE;
        } else if (gbSurrenderWin) {
            videoId = VIDEO_ID_SURRENDER;
            combatMusic = COMBAT_MUSIC_SURRENDER;
        } else if (gbRetreatWin) {
            videoId = VIDEO_ID_RETREAT;
            combatMusic = COMBAT_MUSIC_RETREAT;
        } else {
            videoId = VIDEO_ID_LOSE_BATTLE;
            combatMusic = COMBAT_MUSIC_LOSE_BATTLE;
        }
    }

    Widgets.push_back(new textWidget(
        68, 202, 332, 70, gText, "smalfont.fnt", font::WHITE,
        RESULTS_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    // The display has room for seven types even if more took losses.
    i32 iTtlDeadArmies[combatManager::NUM_SIDES];
    i32 iDeadArmyTypes[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    i32 iDeadArmyNumTroops[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    i32 side;
    i32 slot;
    i32 row;
    TCreatureType type;
    i32 amount;
    i32 rowY;
    i32 firstX;
    i32 spacing;
    char cText[100];
    const i16 lossRowWidth = 468;
    const i16 lossTextHeight = 36;

    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        iTtlDeadArmies[side] = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            type = gpCombatManager->Armies[side][slot].armyType;
            amount = gpCombatManager->Armies[side][slot].origNumTroops
                - gpCombatManager->Armies[side][slot].numTroops;
            // ERA does not list lost clones.
            if (Era::plugins() && gpCombatManager->Armies[side][slot].Is(creatureClone))
                continue;
            if (type != eCreatureNone && amount > 0) {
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

    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        rowY = side ? 440 : 343;
        if (iTtlDeadArmies[side] <= 0)
            Widgets.push_back(new textWidget(
                42, rowY + 10, 384, lossTextHeight, (*GameText)[GENERAL_TEXT_NONE],
                "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED));
        i32 iMaxToShow = min(iTtlDeadArmies[side], 7);
        spacing = 42;
        firstX = (lossRowWidth - spacing * iMaxToShow) / 2 + 11;
        for (slot = 0; slot < iMaxToShow; slot++) {
            i32 x = firstX + slot * spacing;
            Widgets.push_back(new iconWidget(
                x, rowY, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                BACKGROUND_ID, "cprsmall.def",
                iDeadArmyTypes[side][slot] + CREATURE_PORTRAIT_FIRST_FRAME));
            sprintf(cText, "%d", iDeadArmyNumTroops[side][slot]);
            Widgets.push_back(new textWidget(
                x - 5, rowY + 38, 32, 32, cText, "smalfont.fnt",
                font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED));
        }
    }

    Widgets.push_back(new bitmapBorder(
        384, 506, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
        BACKGROUND_ID, "Box64x30.pcx", widget::BITMAP_BORDER));

    button* accept = new button(
        385, 507, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK, "iOkay.def");
    accept->set_hotkey(KEYCODE_ENTER);
    accept->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(accept);

    // HD+ asks whether the result stands. The cancel button at the left
    // fights the battle again; Escape then belongs to it, the widget added
    // last. Without HD+ a rule can offer the button alone.
    if (gpCombatManager->m_replayOffered || Era::rematchOffered()) {
        const i32 replayX = 21;
        const i32 replayY = 507;
        if (gpCombatManager->m_replayOffered)
            Widgets.push_back(new textWidget(
                92, replayY - 1, 286, BUTTON_BOX_HEIGHT,
                HDText("ApplyQBattleResult", "Apply battle result"),
                "medfont.fnt", font::PRIMARY, BACKGROUND_ID,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Widgets.push_back(new bitmapBorder(
            replayX - 1, replayY - 1, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
            BACKGROUND_ID, "Box64x30.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new button(
            replayX, replayY, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, REPLAY_BATTLE_ID,
            "iCancel.def", button::eButtonNormal, button::eButtonSelected, false,
            KEYCODE_ESCAPE));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    VideoOpen(videoId, 272, 89, 0, 0, 1, true, true);
}

TCombatResultsWindow::~TCombatResultsWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

i32 TCombatResultsWindow::Open(i32 newPriority, bool update)
{
    i32 result = heroWindow::Open(newPriority, false);
    DrawWindow(false);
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

static i32 CombatResultsWindowHandler(message& msg);

void TCombatResultsWindow::DoModal()
{
    gpWindowManager->DoDialog(this, CombatResultsWindowHandler);
}

static i32 CombatResultsWindowHandler(message& msg)
{
    bool exitFlag = false;

    PollSound();

    if (msg.id == MESSAGE_KEY_DOWN) {
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_OK:
            case TCombatResultsWindow::REPLAY_BATTLE_ID:
                exitFlag = true;
                break;
            }
            break;
        }
    }

    if (giDialogTimeout > 0
        && GameTime::IsPast(giDialogTimeout)) {
        exitFlag = true;
        msg.codeY = DIALOG_RETURN_OK;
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
