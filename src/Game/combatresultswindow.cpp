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

// Source-private in the Dreamcast compiland. Retail's destructor is the only
// body in this admitted subset that touches the active-window slot.
// Name fits retail's .bss order; no native spelling.
DATA(0x00694fbc) static TCombatResultsWindow* g_combatResultsWnd;

#ifdef min
#undef min
#endif

// E:\gamedcs\combatresultswindow.cpp:72

// Retail reuses five of the six parameter slots as locals once their
// incoming values are dead - `our_hero` lands in the attacker slot and the
// video id in the is_siege slot - so the frame reads as six parameters and
// no named locals at all. That is homing, not aliasing; the source below is
// the plain spelling.

// There is deliberately NO Widgets.reserve(): this constructor grows the
// vector organically, which is why several vector<widget*>::insert
// expansions sit inline in the body while the rest stay out of line.

// Three source facts closed 92.77% -> 96.23%, all of them the same lesson -
// VC6's induction-variable machinery reads the SPELLING, not the value:

//   1. The loss run's `rowX` must be DERIVED from the loop counter, not
//      loop-carried. `rowX += 42` at the bottom of the body makes rowX a
//      BASIC induction variable, and `rowX - 5` is then a first-level
//      derived IV, which VC6 strength-reduces into a slot of its own - the
//      ninth scalar temp, `sub esp,0x1d0` against retail's 0x1cc, and the
//      whole [ebp-]/[ebp+] cascade under it. Writing `int rowX = rowLeft +
//      42 * row` inside the body makes rowX itself the derived IV, VC6 does
//      not chain a second level, and `rowX - 5` comes back as retail's `add
//      ecx,-5`. Frame exact. (+3.2%)
//   2. Binding the strongest-stack walks' record to a reference
//      (`army& stack = gpCombatManager->armies[side][slot]`) instead of
//      respelling the subscript at each field. (+0.1%)
//   3. Reading monInfoAIValue ONCE into a local. VC6 biases the walk's
//      strength-reduced pointer to ONE of the accessed fields, and with the
//      value read twice it biased to monInfoAIValue (+0xb4 in the record,
//      `lea ecx,[gpCombatManager+0x5580]` and a negative displacement for
//      creatureType); with creatureType the more-referenced field it biases
//      to creatureType instead, which is retail's +0x5500 base. (+0.1%)

// Dreamcast records numMons separately in each portrait loop. At
// 0x6864c and 0x6864e it saves the best AI value and the slot in r4 and
// r13. The chosen slot corresponds to ESI in Complete. The only recorded
// type and amount belong to the outer scope. Their stack slots at sp+0x38
// and sp+0x3c hold the creature type and loss count at 0x68df2 and 0x68dfa.
// The portrait loops may have reused that pair. The PC loop names and the
// enum type of the selected slot are inferred.
// Chinese SoD /Od 0x4c7410 compares the AI value with [ebp-0x1c] for the
// attacker and [ebp-0x34] for the defender. The casualty loop uses a third
// pair. Dreamcast also retains all eighteen TTextResource::operator[] sites,
// two calls to header-inline button::set_hotkey, and twenty-two Widgets.push_back
// calls. Keep those Dreamcast facts explicit while checking the resulting
// candidate only against retail. This
// TU's independently proved push_back arm lets both hotkey wrappers lower to
// retail's vector paths without flattening the named calls.
// Restoring all eighteen named subscripts is byte-flat for VC6 at 99.86%.
// The Mac O3 shape keeps 172/172 direct calls; its aligned-instruction count
// moves from 1357 with getText, to 1406 for the first subscript alone, then
// 1285 for all eighteen as CodeWarrior changes its stack frame. Neither Mac
// shape score is an exact verdict or contradicts the positive DC calls.

// The compiland's DC roster carries no helper members beyond the six
// already landed, re-checked 2026-08-14: no HighlightX-style extraction is
// available here.

// /Ob2 TWO-AXIS RE-TEST (2026-08-14), 96.2269 -> 96.3788. The verdict
// recorded for this constructor in mainmenu.cpp was "k>=1 strictly worse (it
// has NO reserve)" - true, but that is the DIVISOR axis alone, and the
// caller's own cb had never been swept here. It is live: at k=0, one to
// three byte-inert pad statements at the head of the body are worth 96.3793,
// and naming the accept box before pushing it reaches 96.3788, the same
// plateau to within a byte. Dreamcast line 319 later disproved that split as
// shared source, so it is retained here only as a negative result. Full grid,
// pad statements ahead of
// `gpCombatResultsWindow = this` x xx_nop sites past the last push_back:
//     M\k        0         1         2         3
//     0     96.2269   90.1925   90.8916   84.5239
//     1..3  96.3793   90.1925   90.8916   84.5239
//     4      95.3358   90.8534   90.8916   84.5239
//     8      95.4906   89.9013   90.8916   84.5239
//     16     95.6792   95.8863   89.1713   84.5239
// so the site axis really is dead here (no k>=1 cell beats k=0), but the
// mass axis has a three-statement window, and naming more widgets overshoots
// it (M=20 is 95.5336, M=24 96.1640). What is left is the frame-slot
// permutation described above, not the inliner.
// The former 99.86% residual was one home swap: retail keeps my_hero in attacker's
// dead parameter slot [ebp+8] (it even stores attacker back there at
// 0x47032a) and the push_back temporary at [ebp-0x14]; this compile does
// the reverse. Byte-flat: a non-const pointer, `!my_side`, a parenthesised
// test. `my_side ? defender : attacker` and `my_side != 0 ? ...` give 99.73%.
// 2026-12-06, also byte-flat: an if/else assignment, an inline side
// selector, a reference or pointer bound to my_hero, a named background
// widget (99.856). Initialised from one hero and overwritten 99.52..99.75;
// a two-hero array 98.28.
// 2026-12-10 state oracle (`vc6 states --knob bins`): the swap is stack-bin
// membership. AssignStackBins lists same-size values by reference weight;
// my_hero and amount both weigh 6 and amount, reaching it first, picks
// first. With my_hero ahead of amount it takes attacker's parameter bin, as
// retail's [ebp+8] does (99.99%). The source fact is the walks' own
// amount and type, as the SoD /Od frame has them: each then weighs 3, and
// my_hero goes first (99.86 -> 100%).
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

    // The hero whose result the window narrates.
    const hero* const my_hero = my_side == 0 ? attacker : defender;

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
        // in the plural as soon as more than one stack is alive. The Arrow
        // Tower (0x95) never counts. Here type holds the slot index
        // used to look up the chosen stack's name and portrait.
        //
        // Evidence: SoD frame order type, amount, value, slot, numMons,
        // stack at [ebp-0x18] to [ebp-0x2c], with value and slot left
        // uninitialised until the loop (0x4c7821).
        TCreatureType type = TCreatureType(0);
        long amount = 0;
        int value;
        int slot;
        int numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[0][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                value = stack.sMonInfo.AI_value;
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
        TCreatureType type = TCreatureType(0);
        long amount = 0;
        int value;
        int slot;
        int numMons = 0;
        for (slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
            army& stack = gpCombatManager->Armies[1][slot];
            if (stack.armyType != eCreatureNone &&
                    stack.armyType != eCreatureArrowTower) {
                numMons++;
                value = stack.sMonInfo.AI_value;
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

    // Retail's defender status text repeats the defender NAME rectangle
    // rather than mirroring the attacker's (83, 112, 65, 20) - a retail
    // quirk, transcribed as the bytes have it.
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

    // The loss tables, their counters and the row geometry are declared
    // together ahead of the two loops, which share `side` and `slot`.
    //
    // Evidence: the SoD frame (0x4c7410) orders them [ebp-0xe8] to
    // [ebp-0x2b4] with iMaxToShow and x after them, stores the two short
    // constants at 0x4c835a before the first loop and reads the spacing
    // from [ebp-0x248] at 0x4c868e and 0x4c86e5. Dreamcast's older body
    // declares amount, type and the tables at the head of the function.
    // Losses, aggregated per side into (creature, count) rows: the display
    // is data-driven, so every icon and every count text it emits carries
    // BACKGROUND_ID rather than one of the Dreamcast-only LOSS ids.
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

    for (side = 0; side < 2; side++) {
        rowY = side ? 440 : 343;
        if (iTtlDeadArmies[side] <= 0)
            Widgets.push_back(new textWidget(
                42, rowY + 10, 384, lossTextHeight, (*GameText)[GENERAL_TEXT_NONE],
                "smalfont.fnt", font::PRIMARY, BACKGROUND_ID,
                font::CENTER_JUSTIFIED, 0, 8));
        int iMaxToShow = min(iTtlDeadArmies[side], 7);
        spacing = 42;
        firstX = (lossRowWidth - spacing * iMaxToShow) / 2 + 11;
        for (slot = 0; slot < iMaxToShow; slot++) {
            int x = firstX + slot * spacing;
            Widgets.push_back(new iconWidget(
                x, rowY, 32, 32, BACKGROUND_ID, "cprsmall.def",
                iDeadArmyTypes[side][slot] + 2, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));
            sprintf(cText, "%d", iDeadArmyNumTroops[side][slot]);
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

// DC CombatResultsWindowHandler is a (static) procedure of this file.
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
    // Dreamcast's local static; neither build reads it. Retail keeps its -1
    // cell directly ahead of this unit's literals (iOkay.def .. CPResult.pcx).
    DATA(0x0067015c) static int lastIMHoverID = -1;
    bool exitFlag = false;

    PollSound();

    if (msg.id == MESSAGE_KEY_DOWN) {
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

    // DC445 calls IsPast, with its ElapsedSince delegation.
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
