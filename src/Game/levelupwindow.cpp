#include "text.h"
#include "va.h"

#include <stdio.h>

#include "levelupwindow.h"

#include "border.h"
#include "button.h"
#include "exec.h"
#include "game.h"
#include "advmgr.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "recruit.h"
#include "remote.h"
#include "soundmgr.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

DATA(0x00699634) static TLevelUpWindow* g_levelUpDlg;

VA(0x004f8880, 0xE7E)
DC_ADDRESS(0x0e8344, 0x8e8)
MAC_ADDRESS(0x119b74, 0x1280)
DC_LOC(48, 108)
TLevelUpWindow::TLevelUpWindow(hero* thisHero, int gained_skill,
                               int first_choice, int second_choice)
    : CAdvPopup(205, 65, 385, 470,
                SAVEBACK | DROP_SHADOW),
      left_skill(first_choice), right_skill(second_choice), Selected(0)
{
    Widgets.reserve(NWIDGETS);

    g_levelUpDlg = this;
    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman())
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    bitmapBorder* bb = new bitmapBorder(
        0, 0, 385, 470, BACKGROUND_ID, "lvlupbkg.pcx", widget::BITMAP_BORDER);
    bb->SetPlayerPaletteColors(thisHero->playerOwner);
    Widgets.push_back(bb);

    Widgets.push_back(new bitmapBorder(
        171, 66, 58, 64, PORTRAIT_ID,
        akHeroTraits[thisHero->portrait].m_large_portrait_name, widget::BITMAP_BORDER));

    sprintf(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_TITLE_FORMAT],
            thisHero->name);
    Widgets.push_back(new textWidget(
        23, 22, 339, 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT1_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    sprintf(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_HERO_FORMAT],
            thisHero->name, thisHero->Level, thisHero->get_class_name());
    Widgets.push_back(new textWidget(
        23, 151, 339, 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT2_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    sprintf(gText, "%s +1", gStatNames[gained_skill]);
    Widgets.push_back(new textWidget(
        23, 242, 339, 23, gText, "medfont.fnt", font::PRIMARY,
        TEXT3_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new iconWidget(
        174, 190, 42, 42, PRISKILL_ID, "pskil42.def", gained_skill,
        0, false, 0, widget::ICON_WIDGET));

    if (second_choice != -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_CHOICE_FORMAT],
                gSecondarySkillLevels[first_choice % kNumMasteries],
                akSSkillTraits[first_choice / kNumMasteries - 1].m_name,
                gSecondarySkillLevels[second_choice % kNumMasteries],
                akSSkillTraits[second_choice / kNumMasteries - 1].m_name);
        Widgets.push_back(new textWidget(
            23, 270, 339, 52, gText, "medfont.fnt", font::PRIMARY,
            TEXT4_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(
            169, 325, 50, 46,
            (*GameText)[GENERAL_TEXT_OR],
            "medfont.fnt", font::PRIMARY, TEXT5_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

        Widgets.push_back(new coloredBorderFrame(
            122, 325, 47, 46, SKILLBORDER_1_ID,
            gGamePalette->Palette[45], widget::COLORED_BORDER));
        Widgets.back()->set_visible(false);

        Widgets.push_back(new coloredBorderFrame(
            220, 325, 47, 46, SKILLBORDER_2_ID,
            gGamePalette->Palette[45], widget::COLORED_BORDER));
        Widgets.back()->set_visible(false);

        Widgets.push_back(new iconWidget(
            124, 326, 44, 44, SKILLICON_1_ID, "secskill.def",
            first_choice, 0, false, 0, widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            222, 326, 44, 44, SKILLICON_2_ID, "secskill.def",
            second_choice, 0, false, 0, widget::ICON_WIDGET));

        sprintf(gText, "%s\n%s",
                gSecondarySkillLevels[first_choice % kNumMasteries],
                akSSkillTraits[first_choice / kNumMasteries - 1].m_name);
        Widgets.push_back(new textWidget(
            102, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT6_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        sprintf(gText, "%s\n%s",
                gSecondarySkillLevels[second_choice % kNumMasteries],
                akSSkillTraits[second_choice / kNumMasteries - 1].m_name);
        Widgets.push_back(new textWidget(
            200, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT7_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    } else if (first_choice != -1) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_LEVEL_UP_SINGLE_CHOICE_FORMAT],
                gSecondarySkillLevels[first_choice % kNumMasteries],
                akSSkillTraits[first_choice / kNumMasteries - 1].m_name);
        Widgets.push_back(new textWidget(
            23, 270, 339, 52, gText, "medfont.fnt", font::PRIMARY,
            TEXT4_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new coloredBorderFrame(
            169, 325, 47, 46, SKILLBORDER_1_ID,
            gGamePalette->Palette[45], widget::COLORED_BORDER));
        Widgets.push_back(new iconWidget(
            170, 326, 44, 44, SKILLICON_1_ID, "secskill.def",
            first_choice, 0, false, 0, widget::ICON_WIDGET));
        sprintf(gText, "%s\n%s",
                gSecondarySkillLevels[first_choice % kNumMasteries],
                akSSkillTraits[first_choice / kNumMasteries - 1].m_name);
        Widgets.push_back(new textWidget(
            149, 375, 87, 40, gText, "smalfont.fnt", font::PRIMARY,
            TEXT6_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Selected = SKILLICON_1_ID;
    }

    button* accept = new button(
        296, 413, 64, 30, DIALOG_RETURN_OK, "iokay.def",
        0, 1, false, 0, widget::BUTTON);
    accept->set_hotkey(KEYCODE_ESCAPE);
    accept->set_hotkey(KEYCODE_ENTER);
    accept->enable(first_choice == -1 || second_choice == -1);
    Widgets.push_back(accept);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }

    if (g_turnDuration.IsOn()
            && g_turnDuration.IsClose(DIALOG_TIMEOUT_MS))
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT_MS;
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + SOLO_DIALOG_TIMEOUT_MS;
}

VA_COMPGEN(0x004f9700, 0x21, SCALAR_DELETING_DTOR, TLevelUpWindow)

VA(0x004f9730, 0x4E)
DC_ADDRESS(0x0e8c2c, 0x38)
MAC_ADDRESS(0x11adf4, 0x68)
OD_ADDRESS(0x59c110, 0x59)
DC_LOC(159, 3)
TLevelUpWindow::~TLevelUpWindow()
{
    delete_widgets();
}

VA(0x004f9780, 0x440)
DC_ADDRESS(0x0e8c64, 0x3f4)
MAC_ADDRESS(0x11ae5c, 0x57c)
DC_LOC(170, 154)
int TLevelUpWindow::WindowHandler(message& msg)
{
    // Dead in retail (never read; confirmed in Complete): Mouse movement
    // updates a separate lastIMHoverID.
    DATA(0x0067fa30) static int lastIMHoverID = -1;

    if (!giDialogTimeout) {
        int result = CAdvPopup::WindowHandler(msg);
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
            if (g_levelUpDlg->left_skill != -1) {
                g_levelUpDlg->GetWidget(SKILLBORDER_1_ID)->set_visible(true);
                if (g_levelUpDlg->right_skill != -1)
                    g_levelUpDlg->GetWidget(SKILLBORDER_2_ID)->set_visible(false);
                g_levelUpDlg->Selected = SKILLICON_1_ID;
                g_levelUpDlg->GetWidget(DIALOG_RETURN_OK)->enable(true);
                g_levelUpDlg->DrawWindow(true,
                    heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;

        case KEYCODE_2:
            if (g_levelUpDlg->right_skill != -1) {
                g_levelUpDlg->GetWidget(SKILLBORDER_1_ID)->set_visible(false);
                g_levelUpDlg->GetWidget(SKILLBORDER_2_ID)->set_visible(true);
                g_levelUpDlg->Selected = SKILLICON_2_ID;
                g_levelUpDlg->GetWidget(DIALOG_RETURN_OK)->enable(true);
                g_levelUpDlg->DrawWindow(true,
                    heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        DATA(0x0067fa34) static int lastIMHoverID = -1;
        int hoverID = g_levelUpDlg->findWidget(msg.mouseX, msg.mouseY);
        if (hoverID != lastIMHoverID) {
            lastIMHoverID = hoverID;
            if (hoverID != -1)
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            switch (msg.codeY) {
            case SKILLICON_1_ID:
            case SKILLBORDER_1_ID:
                NormalDialog(
                    akSSkillTraits[g_levelUpDlg->left_skill / kNumMasteries - 1]
                        .m_levelDescriptions[g_levelUpDlg->left_skill % kNumMasteries],
                    NORMAL_DIALOG_POPUP);
                break;
            case SKILLICON_2_ID:
            case SKILLBORDER_2_ID:
                NormalDialog(
                    akSSkillTraits[g_levelUpDlg->right_skill / kNumMasteries - 1]
                        .m_levelDescriptions[g_levelUpDlg->right_skill % kNumMasteries],
                    NORMAL_DIALOG_POPUP);
                break;
            }
            // The right-click arm shares the selection tail below.
        case widget::WIDGET_DESELECT:
            if (!(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
                switch (msg.codeY) {
                case DIALOG_RETURN_OK:
                    msg.id = MESSAGE_WIDGET;
                    gpWindowManager->dialogReturn = g_levelUpDlg->Selected;
                    msg.codeY = widget::WIDGET_END_DIALOG;
                    msg.codeX = widget::WIDGET_END_DIALOG;
                    return MESSAGE_DISPATCH_FORWARD;

                case SKILLICON_1_ID:
                case SKILLBORDER_1_ID: {
                    widget* rightBorder =
                        g_levelUpDlg->GetWidget(SKILLBORDER_2_ID);
                    g_levelUpDlg->GetWidget(SKILLBORDER_1_ID)->set_visible(true);
                    if (rightBorder)
                        rightBorder->set_visible(false);
                    g_levelUpDlg->Selected = SKILLICON_1_ID;
                    g_levelUpDlg->GetWidget(DIALOG_RETURN_OK)->enable(true);
                    g_levelUpDlg->DrawWindow(true,
                        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                    return MESSAGE_DISPATCH_CONSUME;
                }

                case SKILLICON_2_ID:
                case SKILLBORDER_2_ID:
                    g_levelUpDlg->GetWidget(SKILLBORDER_1_ID)->set_visible(false);
                    g_levelUpDlg->GetWidget(SKILLBORDER_2_ID)->set_visible(true);
                    g_levelUpDlg->Selected = SKILLICON_2_ID;
                    g_levelUpDlg->GetWidget(DIALOG_RETURN_OK)->enable(true);
                    g_levelUpDlg->DrawWindow(true,
                        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                    return MESSAGE_DISPATCH_CONSUME;
                }
            }
            break;
        }
    }

    return 0;
}
