#include "va.h"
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

// Dead in retail (never read; confirmed in Complete): the constructor
// saves the current window here and the destructor clears it.
DATA(0x00694fbc) static TCombatResultsWindow* g_combatResultsWnd;

#ifdef min
#undef min
#endif

// A side without a hero uses the portrait of the stack with the largest
// AI value. Casualties are combined by creature type for each side.
//
// Dreamcast names numMons in both portrait loops. Its type and amount
// at sp+0x38 and sp+0x3c hold the creature and loss count at 0x68df2
// and 0x68dfa. SoD 3.1 gives each portrait search a separate slot and
// AI value at 0x4c7821 and 0x4c7bd0.
//
// Evidence: Sharing the three pairs changes VC6 stack slots. With independent
// pairs my_hero reuses the attacker parameter at 0x47032a. Incrementing
// x each iteration instead of computing it from slot adds a stack word.
// Dreamcast retains all eighteen subscript calls and both set_hotkey calls.
VA(0x004702d0, 0x176D)
DC_ADDRESS(0x068364, 0xe34)
MAC_ADDRESS(0x07df80, 0x1aec)  // CPResult.pcx + vtable/global stores
DC_LOC(72, 263)
TCombatResultsWindow::TCombatResultsWindow(const hero* attacker,
    const hero* defender, int my_side, int winning_side,
    bool is_siege, int experience)
    : heroWindow(165, 19, 470, 561, DROP_SHADOW)
{
    g_combatResultsWnd = this;

    const hero* const my_hero = my_side == 0 ? attacker : defender;

    Widgets.push_back(new bitmapBorder(
        0, 0, 470, 561, BACKGROUND_ID, "CPResult.pcx", widget::BITMAP_BORDER));
    static_cast<bitmapBorder*>(Widgets.back())->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());

    Widgets.push_back(new textWidget(
        0, 290, 466, 100, (*GameText)[GENERAL_TEXT_BATTLEFIELD_CASUALTIES], "BigFont.fnt",
        font::HEADING_HIGHLIGHT, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        0, 320, 466, 100, (*GameText)[GENERAL_TEXT_ATTACKER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        0, 412, 466, 100, (*GameText)[GENERAL_TEXT_DEFENDER], "BigFont.fnt",
        font::WHITE, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    if (attacker) {
        Widgets.push_back(new textWidget(
            89, 37, 115, 20, attacker->name, "smalfont.fnt", font::WHITE,
            ATTACKER_NAME_ID, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new bitmapBorder(
            21, 38, 58, 64, ATTACKER_PORTRAIT_ID,
            akHeroTraits[attacker->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    } else {
        // Count occupied slots except the arrow tower. The plural name
        // depends on the number of stacks, regardless of troop counts.
        int bestSlot = 0;
        int bestValue = 0;
        int value;
        int slot;
        int numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[0][slot];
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
                ? gpCombatManager->Armies[0][bestSlot].sMonInfo.m_plural_name
                : gpCombatManager->Armies[0][bestSlot].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, ATTACKER_NAME_ID, font::LEFT_JUSTIFIED,
            0, widget::TEXT_WIDGET));
        Widgets.push_back(new iconWidget(
            21, 38, 58, 64, ATTACKER_PORTRAIT_ID, "TwCrPort.def",
            0, 0, false, 0, widget::ICON_WIDGET));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[0][bestSlot].armyType + 2);
    }

    Widgets.push_back(new textWidget(
        83, 112, 65, 20, NULL, "smalfont.fnt", font::WHITE,
        ATTACKER_STATUS_ID, font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    if (defender) {
        Widgets.push_back(new textWidget(
            266, 37, 115, 20, defender->name, "smalfont.fnt", font::WHITE,
            DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new bitmapBorder(
            392, 38, 58, 64, DEFENDER_PORTRAIT_ID,
            akHeroTraits[defender->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    } else {
        int bestSlot = 0;
        int bestValue = 0;
        int value;
        int slot;
        int numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[1][slot];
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
                ? gpCombatManager->Armies[1][bestSlot].sMonInfo.m_plural_name
                : gpCombatManager->Armies[1][bestSlot].sMonInfo.m_name,
            "smalfont.fnt", font::WHITE, DEFENDER_NAME_ID, font::RIGHT_JUSTIFIED,
            0, widget::TEXT_WIDGET));
        Widgets.push_back(new iconWidget(
            392, 38, 58, 64, DEFENDER_PORTRAIT_ID, "TwCrPort.def",
            0, 0, true, 0, widget::ICON_WIDGET));
        static_cast<iconWidget*>(Widgets.back())->SetIconFrame(
            gpCombatManager->Armies[1][bestSlot].armyType + 2);
    }

    // The empty status label starts one pixel below the defender's name.
    Widgets.push_back(new textWidget(
        266, 38, 115, 20, NULL, "smalfont.fnt", font::WHITE,
        DEFENDER_STATUS_ID, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new textWidget(
        17, 116, 84, 20,
        winning_side == COMBAT_WINNER_LEFT ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED,
        0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        367, 116, 84, 20,
        winning_side == COMBAT_WINNER_RIGHT ? (*GameText)[GENERAL_TEXT_VICTORIOUS]
                          : (*GameText)[GENERAL_TEXT_DEFEATED],
        "smalfont.fnt", font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED,
        0, widget::TEXT_WIDGET));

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
            videoId = VIDEO_ID_DEFEND_CASTLE;
            combatMusic = COMBAT_MUSIC_DEFEND_CASTLE;
        } else {
            videoId = VIDEO_ID_WIN_BATTLE;
            combatMusic = COMBAT_MUSIC_WIN_BATTLE;
        }
    } else if (my_hero) {
        if (gbSurrenderWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_SURRENDERED_FORMAT], my_hero->name);
        else if (gbRetreatWin)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_FLED_FORMAT], my_hero->name);
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESULT_HERO_DEFEATED_FORMAT], my_hero->name);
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
        RESULTS_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // The display has room for seven types even if more took losses.
    //
    // SoD 3.1 stores both short constants at 0x4c835a and uses a separate
    // horizontal spacing at 0x4c868e and 0x4c86e5.
    int iTtlDeadArmies[combatManager::NUM_SIDES];
    int iDeadArmyTypes[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    int iDeadArmyNumTroops[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    int side;
    int slot;
    int row;
    TCreatureType type;
    long amount;
    int rowY;
    int firstX;
    int spacing;
    char cText[100];
    const short lossRowWidth = 468;
    const short lossTextHeight = 36;

    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        iTtlDeadArmies[side] = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            type = gpCombatManager->Armies[side][slot].armyType;
            amount = gpCombatManager->Armies[side][slot].origNumTroops
                - gpCombatManager->Armies[side][slot].numTroops;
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
                "smalfont.fnt", font::PRIMARY, BACKGROUND_ID,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        int iMaxToShow = min(iTtlDeadArmies[side], 7);
        spacing = 42;
        firstX = (lossRowWidth - spacing * iMaxToShow) / 2 + 11;
        for (slot = 0; slot < iMaxToShow; slot++) {
            int x = firstX + slot * spacing;
            Widgets.push_back(new iconWidget(
                x, rowY, 32, 32, BACKGROUND_ID, "cprsmall.def",
                iDeadArmyTypes[side][slot] + 2, 0, false, 0,
                widget::ICON_WIDGET));
            sprintf(cText, "%d", iDeadArmyNumTroops[side][slot]);
            Widgets.push_back(new textWidget(
                x - 5, rowY + 38, 32, 32, cText, "smalfont.fnt",
                font::PRIMARY, BACKGROUND_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        }
    }

    Widgets.push_back(new bitmapBorder(
        384, 506, 66, 32, BACKGROUND_ID, "Box64x30.pcx", widget::BITMAP_BORDER));

    button* accept = new button(
        385, 507, 64, 30, DIALOG_RETURN_OK, "iOkay.def",
        0, 1, false, 0, widget::BUTTON);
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

VA_COMPGEN(0x00471a40, 0x21, SCALAR_DELETING_DTOR, TCombatResultsWindow)

VA(0x00471a70, 0x75)
DC_ADDRESS(0x069198, 0x68)
MAC_ADDRESS(0x07fa6c, 0xb4)
OD_ADDRESS(0x4c9020, 0xb2)
DC_LOC(347, 5)
TCombatResultsWindow::~TCombatResultsWindow()
{
    g_combatResultsWnd = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

VA(0x00471af0, 0x54)
DC_ADDRESS(0x069200, 0x44)
MAC_ADDRESS(0x07fb20, 0x98)
OD_ADDRESS(0x4c9100, 0x6a)
DC_LOC(361, 9)
int TCombatResultsWindow::Open(int newPriority, bool update)
{
    int result = heroWindow::Open(newPriority, false);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    VideoDrawCurrentFrame();
    if (update)
        gpWindowManager->UpdateScreen();
    return result;
}

VA(0x00471b50, 0x1B)
DC_ADDRESS(0x069244, 0x24)
MAC_ADDRESS(0x07fbb8, 0x44)
DC_LOC(379, 5)
void TCombatResultsWindow::Close(bool update)
{
    VideoClose();
    heroWindow::Close(update);
}

static int CombatResultsWindowHandler(message& msg);

VA(0x00471b70, 0x14)
DC_ADDRESS(0x069268, 0x64)
MAC_ADDRESS(0x07fbfc, 0x34)
OD_ADDRESS(0x4c91c0, 0x29)
DC_LOC(392, 11)
void TCombatResultsWindow::DoModal()
{
    gpWindowManager->DoDialog(this, CombatResultsWindowHandler, 0);
}

VA(0x00471b90, 0x84)
DC_ADDRESS(0x0692cc, 0xd8)
MAC_ADDRESS(0x07fc30, 0x104)
OD_ADDRESS(0x4c9200, 0xd4)
DC_LOC(417, 44)
static int CombatResultsWindowHandler(message& msg)
{
    // Dead in retail (never read; confirmed in Complete): the last hover ID remains at -1.
    DATA(0x0067015c) static int lastIMHoverID = -1;
    bool exitFlag = false;

    PollSound();

    if (msg.id == MESSAGE_KEY_DOWN) {
        // SoD 3.1 at 0x4c9215 skips directly to the timeout check.
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_OK:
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
