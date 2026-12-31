#include "era.h"
#include "text.h"

#include <stdio.h>

#include "levelupwindow.h"

#include "border.h"
#include "button.h"
#include "exec.h"
#include "game.h"
#include "advmgr.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "netgame.h"
#include "recruit.h"
#include "remote.h"
#include "soundmgr.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "messages.h"
#include "screengeometry.h"
#include "era_career.h"
#include "era_levels.h"
#include "bridge.h"


// The rank above the name. The script of Advanced Classes has two spaces before the name (35516).
static const char* skillFormat()
{
    return Era::classMedia() ? "%s\n  %s" : "%s\n%s";
}

TLevelUpWindow::TLevelUpWindow(hero* thisHero, i32 gained_skill, const char* lesson,
                               i32 first_choice, i32 second_choice)
    : CAdvPopup(gScreen.originX + 205, gScreen.originY + 65, 385, 470,
                SAVEBACK | DROP_SHADOW),
      left_skill(first_choice), right_skill(second_choice), Selected(0),
      m_hero(thisHero), m_clicks(thisHero)
{
    Widgets.reserve(NWIDGETS);

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman())
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    bitmapBorder* bb = new bitmapBorder(
        0, 0, 385, 470, BACKGROUND_ID, "lvlupbkg.pcx", widget::BITMAP_BORDER);
    bb->SetPlayerPaletteColors(thisHero->playerOwner);
    Widgets.push_back(bb);

    Widgets.push_back(new bitmapBorder(
        Era::plugins() ? 170 : 171, 66, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, PORTRAIT_ID,
        akHeroTraits[thisHero->portrait].m_large_portrait_name, widget::BITMAP_BORDER));

    sprintf(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
            thisHero->get_name());
    Widgets.push_back(new textWidget(
        23, 22, 339, 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT1_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    language::FormatText(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_HERO_FORMAT],
            thisHero->get_name(), thisHero->Level, thisHero->get_class_name());
    Widgets.push_back(new textWidget(
        23, 151, 339, 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT2_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    const i32 choices[2] = {first_choice, second_choice};
    Era::SkillCard cards[2];
    Era::offerCards(choices, hero::LEVEL_UP_SKILL_CHOICES, cards);
    const char* skillArt = first_choice >= 0 ? Era::skillSheet("secskill.def") : NULL;
    const bool banked = gained_skill == NO_SKILL_CHOICE;
    // Without a primary skill the lesson has a rule's words for it.
    gText[0] = 0;
    if (!banked)
        sprintf(gText, lesson[0] ? "%s +1  " : "%s +1", gStatNames[gained_skill]);
    strcat(gText, lesson);
    Widgets.push_back(new textWidget(
        23, banked ? 190 : 242, 339, banked ? 75 : 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT3_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    if (!banked) {
        // Retail bug: Knowledge is skill 3, but frame 3 in PSkil42.def
        // shows spell points. The hero screen uses frame 5 for Knowledge.
        Widgets.push_back(new iconWidget(
            174, 190, PRIMARY_SKILL_ICON_SIZE, PRIMARY_SKILL_ICON_SIZE,
            PRISKILL_ID, "pskil42.def", gained_skill));
    }

    if (second_choice != NO_SKILL_CHOICE) {
        sprintf(gText, Era::classMedia() ? "\nYour hero may learn either %s %s or %s %s."
                        : (*GameText)[GENERAL_TEXT_LEVEL_UP_CHOICE_FORMAT],
                cards[0].rankText(),
                cards[0].name(),
                cards[1].rankText(),
                cards[1].name());
        Widgets.push_back(new textWidget(
            23, 270, 339, 52, gText, "medfont.fnt", font::PRIMARY,
            TEXT4_ID, font::CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(
            169, 325, 50, 46,
            (*GameText)[GENERAL_TEXT_OR],
            "medfont.fnt", font::PRIMARY, TEXT5_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

        Widgets.push_back(new coloredBorderFrame(
            122, 325, 47, 46, SKILLBORDER_1_ID,
            gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR],
            widget::COLORED_BORDER));
        Widgets.back()->set_visible(false);

        Widgets.push_back(new coloredBorderFrame(
            220, 325, 47, 46, SKILLBORDER_2_ID,
            gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR],
            widget::COLORED_BORDER));
        Widgets.back()->set_visible(false);

        Widgets.push_back(new iconWidget(
            124, 326, SECONDARY_SKILL_ICON_SIZE, SECONDARY_SKILL_ICON_SIZE,
            SKILLICON_1_ID, skillArt, Era::offeredFrame(cards[0].picture())));
        Widgets.push_back(new iconWidget(
            222, 326, SECONDARY_SKILL_ICON_SIZE, SECONDARY_SKILL_ICON_SIZE,
            SKILLICON_2_ID, skillArt, Era::offeredFrame(cards[1].picture())));

        sprintf(gText, skillFormat(),
                cards[0].rankText(),
                cards[0].name());
        Widgets.push_back(new textWidget(
            102, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT6_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        sprintf(gText, skillFormat(),
                cards[1].rankText(),
                cards[1].name());
        Widgets.push_back(new textWidget(
            200, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT7_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    } else if (first_choice != NO_SKILL_CHOICE) {
        sprintf(gText, Era::classMedia() ? "\nYour hero has learned %s %s."
                        : (*GameText)[GENERAL_TEXT_LEVEL_UP_SINGLE_CHOICE_FORMAT],
                cards[0].rankText(),
                cards[0].name());
        Widgets.push_back(new textWidget(
            23, 270, 339, 52, gText, "medfont.fnt", font::PRIMARY,
            TEXT4_ID, font::CENTER_JUSTIFIED));
        Widgets.push_back(new coloredBorderFrame(
            169, 325, 47, 46, SKILLBORDER_1_ID,
            gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR],
            widget::COLORED_BORDER));
        Widgets.push_back(new iconWidget(
            170, 326, SECONDARY_SKILL_ICON_SIZE, SECONDARY_SKILL_ICON_SIZE,
            SKILLICON_1_ID, skillArt, Era::offeredFrame(cards[0].picture())));
        sprintf(gText, skillFormat(),
                cards[0].rankText(),
                cards[0].name());
        Widgets.push_back(new textWidget(
            149, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT6_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Selected = SKILLICON_1_ID;
    }

    button* accept = new button(
        296, 413, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK, "iokay.def");
    accept->set_hotkey(KEYCODE_ESCAPE);
    accept->set_hotkey(KEYCODE_ENTER);
    accept->enable(first_choice == NO_SKILL_CHOICE
                   || second_choice == NO_SKILL_CHOICE);
    Widgets.push_back(accept);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
    Era::openLevel(*this, thisHero);

    if (g_turnDuration.IsOn()
            && g_turnDuration.IsClose(DIALOG_TIMEOUT_MS))
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + SOLO_DIALOG_TIMEOUT_MS;
}

TLevelUpWindow::~TLevelUpWindow()
{
    delete_widgets();
}

// The full hero screen, or its quick view, without Dismiss. In a hot-seat
// game the hero may belong to another player than the one whose turn it
// is, a defender who won for instance, so the hero's owner is the current
// player while the screen is open.
void TLevelUpWindow::ShowHero(bool quickView)
{
    const i32 turn = giCurPlayer;
    playerData* const turnPlayer = gpCurPlayer;
    if (iMPNetProtocol == MP_HOTSEAT && m_hero->playerOwner >= 0) {
        giCurPlayer = m_hero->playerOwner;
        gpCurPlayer = &gpGame->player[giCurPlayer];
    }
    SetHeroScreenFromLevelUp(true);
    HeroView(m_hero->id, true, true, quickView);
    SetHeroScreenFromLevelUp(false);
    giCurPlayer = turn;
    gpCurPlayer = turnPlayer;
}

// Two presses on a skill within SKILL_DOUBLE_CLICK_MS, with none on the
// other between them, accept the window's choice (HD edition).
const u32 SKILL_DOUBLE_CLICK_MS = 300;

struct TSkillPress {
    bool m_pending;
    u32 m_time;

    bool IsSecond();
};

static TSkillPress g_leftSkillPress;
static TSkillPress g_rightSkillPress;

bool TSkillPress::IsSecond()
{
    const u32 now = GameTime::Get();
    if (m_pending && now - m_time < SKILL_DOUBLE_CLICK_MS) {
        m_pending = false;
        return true;
    }
    m_pending = true;
    m_time = now;
    return false;
}

i32 TLevelUpWindow::WindowHandler(message& msg)
{
    if (i32 answer = m_clicks.input(Selected, msg))
        return answer;

    if (gHDOptions.active && kHDLevelUpExtensions && msg.id == MESSAGE_WIDGET) {
        if (msg.codeY == PORTRAIT_ID
            && (msg.codeX == widget::WIDGET_SELECT
                || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
            ShowHero(msg.codeX == widget::WIDGET_RIGHT_SELECT);
        } else if (msg.codeX == widget::WIDGET_SELECT) {
            bool accept = false;
            switch (msg.codeY) {
            case SKILLICON_1_ID:
            case SKILLBORDER_1_ID:
                accept = g_leftSkillPress.IsSecond();
                g_rightSkillPress.m_pending = false;
                break;
            case SKILLICON_2_ID:
            case SKILLBORDER_2_ID:
                accept = g_rightSkillPress.IsSecond();
                g_leftSkillPress.m_pending = false;
                break;
            }
            // As the release of OK.
            if (accept) {
                msg.codeX = widget::WIDGET_DESELECT;
                msg.codeY = DIALOG_RETURN_OK;
                msg.qualifier = 0;
            }
        }
    }

    if (!giDialogTimeout) {
        i32 result = CAdvPopup::WindowHandler(msg);
        if (result) {
            if (g_turnDuration.IsExpired())
                gpWindowManager->dialogReturn = DIALOG_RETURN_TIMEOUT;
            return result;
        }
    }

    PollSound();

    if (giDialogTimeout && GameTime::IsPast(giDialogTimeout)) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = DIALOG_RETURN_TIMEOUT;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        giDialogTimeout = 0;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_1:
            if (left_skill != NO_SKILL_CHOICE) {
                GetWidget(SKILLBORDER_1_ID)->set_visible(true);
                if (right_skill != NO_SKILL_CHOICE)
                    GetWidget(SKILLBORDER_2_ID)->set_visible(false);
                Selected = SKILLICON_1_ID;
                GetWidget(DIALOG_RETURN_OK)->enable(true);
                DrawWindow(true);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case KEYCODE_2:
            if (right_skill != NO_SKILL_CHOICE) {
                GetWidget(SKILLBORDER_1_ID)->set_visible(false);
                GetWidget(SKILLBORDER_2_ID)->set_visible(true);
                Selected = SKILLICON_2_ID;
                GetWidget(DIALOG_RETURN_OK)->enable(true);
                DrawWindow(true);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        static i32 lastIMHoverID = NO_WIDGET_ID;
        i32 hoverID = findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            if (hoverID != NO_WIDGET_ID)
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case SKILLICON_1_ID:
            case SKILLBORDER_1_ID:
                NormalDialog(
                    Era::offerText(left_skill),
                    NORMAL_DIALOG_POPUP);
                break;
            case SKILLICON_2_ID:
            case SKILLBORDER_2_ID:
                NormalDialog(
                    Era::offerText(right_skill),
                    NORMAL_DIALOG_POPUP);
                break;
            }
            // fall through: the right-click arm shares the selection
            // tail below.
        case widget::WIDGET_DESELECT:
            if (!(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
                switch (msg.codeY) {
                case DIALOG_RETURN_OK:
                    msg.id = MESSAGE_WIDGET;
                    gpWindowManager->dialogReturn = Selected;
                    msg.codeY = widget::WIDGET_END_DIALOG;
                    msg.codeX = widget::WIDGET_END_DIALOG;
                    return MESSAGE_DISPATCH_FORWARD;

                case SKILLICON_1_ID:
                case SKILLBORDER_1_ID: {
                    widget* rightBorder =
                        GetWidget(SKILLBORDER_2_ID);
                    GetWidget(SKILLBORDER_1_ID)->set_visible(true);
                    if (rightBorder)
                        rightBorder->set_visible(false);
                    Selected = SKILLICON_1_ID;
                    GetWidget(DIALOG_RETURN_OK)->enable(true);
                    DrawWindow(true);
                    return MESSAGE_DISPATCH_CONSUME;
                }

                case SKILLICON_2_ID:
                case SKILLBORDER_2_ID:
                    GetWidget(SKILLBORDER_1_ID)->set_visible(false);
                    GetWidget(SKILLBORDER_2_ID)->set_visible(true);
                    Selected = SKILLICON_2_ID;
                    GetWidget(DIALOG_RETURN_OK)->enable(true);
                    DrawWindow(true);
                    return MESSAGE_DISPATCH_CONSUME;
                }
            }
            break;
        }
    }

    return 0;
}
