#include "combatoptionswindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "iconwdgt.h"
#include "kb.h"
#include "mainmenu.h"
#include "misc.h"
#include "mousemgr.h"
#include "platform.h"
#include "prefs.h"
#include "sample.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// The callback uses this pointer only while the dialog is open.
static TCombatOptionsWindow* g_combatOptionsScreen;

namespace {
// The HD edition's combat options are taller: a row of buttons at the
// foot leaves the battle for the load screen, a restart or the main menu.
//
//      24        135        246        357
//  359                                [Default]
//  418 [Load]    [Restart]  [Main]     [OK]
const i32 OPTIONS_WIDTH = 481;
const i32 OPTIONS_HEIGHT = 431;
const i32 LEAVE_OPTIONS_HEIGHT = 491;
const i32 LEAVE_BUTTONS_Y = 418;
const i32 OPTIONS_BUTTONS_Y = 359;
const i32 LOAD_BUTTON_X = 24;
const i32 RESTART_BUTTON_X = 135;
const i32 MAIN_MENU_BUTTON_X = 246;
const i32 RETURN_BUTTON_X = 357;
const i32 OPTIONS_BUTTON_WIDTH = 100;
const i32 OPTIONS_BUTTON_HEIGHT = 48;
// The pressed frame comes first in the images of these buttons.
const i32 PRESSED_FRAME = 0;
const i32 RELEASED_FRAME = 1;

// convertID2HelpID's answer for a widget without a help text.
const i32 NO_HELP_ROW = -1;

bool HasLeaveButtons()
{
    return gHDOptions.active && kHDCombatOptionsExtensions;
}

i32 OptionsHeight()
{
    return HasLeaveButtons() ? LEAVE_OPTIONS_HEIGHT : OPTIONS_HEIGHT;
}

// Restarting needs the scenario's file, unless the game is a campaign's.
bool CanRestartScenario()
{
    if (gbRemoteOn)
        return false;
    if (gbInCampaign)
        return true;
    std::string path = gpGame->sSetup.m_path;
    path += '\\';
    path += gpGame->sSetup.cFilename;
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}
}

TCombatOptionsWindow::TCombatOptionsWindow()
    : heroWindow(gScreen.originX + (LAYOUT_WIDTH - OPTIONS_WIDTH) / 2,
                 gScreen.originY + (LAYOUT_HEIGHT - OptionsHeight()) / 2,
                 OPTIONS_WIDTH, OptionsHeight(),
                 SAVEBACK | DROP_SHADOW),
      bPrefsChanged(false),
      m_queueSwitch(gpCombatManager->mainWindow
                    && gpCombatManager->mainWindow->CanShowBattleQueue()),
      m_queueShown(gHDOptions.battleQueue)
{
    g_combatOptionsScreen = this;
    Widgets.reserve(NWIDGETS);

    const bool leaveButtons = HasLeaveButtons();
    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, OPTIONS_WIDTH, OptionsHeight(), BACKGROUND_ID,
        leaveButtons ? "ComOpB2.pcx" : "comopbck.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(
        gpCombatManager->iPlayer[gpCombatManager->currControl]);
    Widgets.push_back(backgroundBorder);

    // As in System Options, the pressed frame comes first in both images.
    Widgets.push_back(new button(
        leaveButtons ? RETURN_BUTTON_X : MAIN_MENU_BUTTON_X, OPTIONS_BUTTONS_Y,
        OPTIONS_BUTTON_WIDTH, OPTIONS_BUTTON_HEIGHT, DEFAULT_ID, "codefaul.def",
        RELEASED_FRAME, PRESSED_FRAME));

    button* accept = new button(
        RETURN_BUTTON_X, leaveButtons ? LEAVE_BUTTONS_Y : OPTIONS_BUTTONS_Y,
        OPTIONS_BUTTON_WIDTH, OPTIONS_BUTTON_HEIGHT, DIALOG_RETURN_OK, "soretrn.def",
        1, 0, false, KEYCODE_ENTER);
    accept->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(accept);

    if (leaveButtons) {
        Widgets.push_back(new button(LOAD_BUTTON_X, LEAVE_BUTTONS_Y, OPTIONS_BUTTON_WIDTH,
                                     OPTIONS_BUTTON_HEIGHT, TMainMenu::LOAD_GAME_ID,
                                     "soload.def", RELEASED_FRAME, PRESSED_FRAME, false,
                                     KEYCODE_L));
        Widgets.push_back(new button(RESTART_BUTTON_X, LEAVE_BUTTONS_Y, OPTIONS_BUTTON_WIDTH,
                                     OPTIONS_BUTTON_HEIGHT, TMainMenu::RESTART_ID,
                                     "sorstrt.def", RELEASED_FRAME, PRESSED_FRAME, false,
                                     KEYCODE_R));
        Widgets.push_back(new button(MAIN_MENU_BUTTON_X, LEAVE_BUTTONS_Y, OPTIONS_BUTTON_WIDTH,
                                     OPTIONS_BUTTON_HEIGHT, TMainMenu::MAIN_MENU_ID,
                                     "somain.def", RELEASED_FRAME, PRESSED_FRAME, false,
                                     KEYCODE_M));
    }

    i32 i;
    for (i = 0; i < VOLUME_STEPS; ++i)
        Widgets.push_back(new iconWidget(
            29 + i * (VOLUME_STEP_WIDTH + 1), 303,
            VOLUME_STEP_WIDTH, VOLUME_STEP_HEIGHT,
            i + MUSIC_VOLUME_0_ID, "syslb.def"));

    for (i = 0; i < VOLUME_STEPS; ++i)
        Widgets.push_back(new iconWidget(
            29 + i * (VOLUME_STEP_WIDTH + 1), 369,
            VOLUME_STEP_WIDTH, VOLUME_STEP_HEIGHT,
            i + EFFECTS_VOLUME_0_ID, "syslb.def"));

    Widgets.push_back(new button(
        28, 225, 62, 32, ANIMATION_SPEED_0_ID, "sysopb9.def"));
    Widgets.push_back(new button(
        92, 225, 62, 32, ANIMATION_SPEED_1_ID, "sysob10.def"));
    Widgets.push_back(new button(
        156, 225, 62, 32, ANIMATION_SPEED_2_ID, "sysob11.def"));

    Widgets.push_back(new iconWidget(
        246, 84, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        AUTO_CREATURES_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 114, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        AUTO_SPELLS_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 144, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        AUTO_CATAPULT_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 174, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        AUTO_BALLISTA_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 204, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        AUTO_FIRST_AID_TENT_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 283, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        CREATURE_INFO_STATS_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 313, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        CREATURE_INFO_SPELLS_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        24, 55, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        VIEW_HEX_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        24, 88, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        MOVEMENT_SHADOW_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        24, 122, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        SHADOW_CURSOR_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        24, 154, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        ANIMATE_SPELLBOOK_ID, "sysopchk.def"));

    Widgets.push_back(new textWidget(
        26, 19, 432, 28, (*GameText)[GENERAL_TEXT_COMBAT_OPTIONS], "bigfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        26, 204, 193, 20, (*GameText)[GENERAL_TEXT_ANIMATION_SPEED], "medfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        26, 283, 193, 20, (*GameText)[GENERAL_TEXT_MUSIC_VOLUME], "medfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        26, 349, 193, 20, (*GameText)[GENERAL_TEXT_EFFECTS_VOLUME], "medfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        248, 56, 211, 20, (*GameText)[GENERAL_TEXT_AUTO_COMBAT_OPTIONS], "medfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        248, 255, 211, 20, (*GameText)[GENERAL_TEXT_CREATURE_INFO], "medfont.fnt",
        font::HEADING, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(
        283, 84, 182, 24, (*GameText)[GENERAL_TEXT_CREATURES], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 114, 182, 24, (*GameText)[GENERAL_TEXT_SPELLS], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 144, 182, 24, (*GameText)[GENERAL_TEXT_CATAPULT], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 174, 182, 24, (*GameText)[GENERAL_TEXT_COMBAT_BALLISTA_OPTION], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 204, 182, 24, (*GameText)[GENERAL_TEXT_FIRST_AID_TENT], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 283, 182, 24, (*GameText)[GENERAL_TEXT_ALL_STATISTICS], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        283, 313, 182, 24, (*GameText)[GENERAL_TEXT_SPELLS_ONLY], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(new textWidget(
        61, 55, 168, 24, (*GameText)[GENERAL_TEXT_VIEW_HEX_GRID], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        61, 88, 168, 24, (*GameText)[GENERAL_TEXT_MOVEMENT_SHADOW], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        61, 122, 168, 24, (*GameText)[GENERAL_TEXT_CURSOR_SHADOW], "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        61, 154, 168, 24,
        m_queueSwitch ? HDText("BQ_bq", "Creatures queue")
                      : (*GameText)[GENERAL_TEXT_SPELL_BOOK_ANIMATION],
        "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    // Network games cannot be loaded or restarted from here.
    if (leaveButtons && gbRemoteOn)
        GetWidget(TMainMenu::LOAD_GAME_ID)->enable(false);
    if (leaveButtons && !CanRestartScenario())
        GetWidget(TMainMenu::RESTART_ID)->enable(false);

    // The volume sliders send status messages directly, as in System Options.
    for (i = MUSIC_VOLUME_0_ID; i <= MUSIC_VOLUME_9_ID; ++i)
        GetWidget(i)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);

    for (i = EFFECTS_VOLUME_0_ID; i <= EFFECTS_VOLUME_9_ID; ++i)
        GetWidget(i)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);

    HighlightCombatSpeed();
    HighlightGrid();
    HighlightMovementShadow();
    HighlightMouseShadow();
    GetWidget(AUTO_CREATURES_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoCreatures);
    GetWidget(AUTO_SPELLS_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoSpells);
    GetWidget(AUTO_CATAPULT_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoCatapult);
    GetWidget(AUTO_BALLISTA_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoBallista);
    GetWidget(AUTO_FIRST_AID_TENT_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.AutoFirstAidTent);
    GetWidget(CREATURE_INFO_STATS_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatViewArmy == CREATURE_INFO_LEVEL_VERBOSE);
    GetWidget(CREATURE_INFO_SPELLS_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatViewArmy == CREATURE_INFO_LEVEL_COMPACT);
    GetWidget(ANIMATE_SPELLBOOK_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, SpellBookCheckFrame());

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
}

TCombatOptionsWindow::~TCombatOptionsWindow()
{
    g_combatOptionsScreen = NULL;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

i32 TCombatOptionsWindow::convertID2HelpID(i32 id) const
{
    if (id < 0)
        return -1;
    if (id == DIALOG_RETURN_OK)
        return 0;
    if (id >= DEFAULT_ID && id <= ANIMATE_SPELLBOOK_ID)
        return id - BACKGROUND_ID;
    return -1;
}

static void UpdateCombatOptions(i32 bFirstUpdate);

void TCombatOptionsWindow::DoModal()
{
    bPrefsChanged = false;
    UpdateCombatOptions(1);
    gpWindowManager->DoDialog(this, CombatOptionsWindowHandler);
    if (bPrefsChanged)
        WritePrefs();
}

void TCombatOptionsWindow::HighlightCombatSpeed()
{
    for (i32 speed = ANIMATION_SPEED_0_ID; speed <= ANIMATION_SPEED_2_ID; ++speed)
        GetWidget(speed)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.iCombatSpeed + ANIMATION_SPEED_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);
}

void TCombatOptionsWindow::HighlightGrid()
{
    GetWidget(VIEW_HEX_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.bCombatShowEntireGrid);
}

void TCombatOptionsWindow::HighlightMovementShadow()
{
    GetWidget(MOVEMENT_SHADOW_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatGridLevel);
}

void TCombatOptionsWindow::HighlightMouseShadow()
{
    GetWidget(SHADOW_CURSOR_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.bCombatShowMouseHex);
}

// Each change updates the controls immediately. DoModal writes preferences
// once, on closing the dialog.
i32 TCombatOptionsWindow::CombatOptionsWindowHandler(message& msg)
{
    i32 i;
    bool exitFlag = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
                || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            i32 helpID = g_combatOptionsScreen->convertID2HelpID(msg.codeY);
            // The leaving buttons have the help of the system options'.
            if (msg.codeY == TMainMenu::MAIN_MENU_ID)
                NormalDialog(gSystemOptionsHelp[SYSTEM_HELP_MAIN_MENU].RightClick,
                             NORMAL_DIALOG_POPUP);
            else if (msg.codeY == TMainMenu::LOAD_GAME_ID)
                NormalDialog(gSystemOptionsHelp[SYSTEM_HELP_LOAD_GAME].RightClick,
                             NORMAL_DIALOG_POPUP);
            else if (msg.codeY == TMainMenu::RESTART_ID)
                NormalDialog(gSystemOptionsHelp[SYSTEM_HELP_RESTART].RightClick,
                             NORMAL_DIALOG_POPUP);
            if (msg.codeY == TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID
                && g_combatOptionsScreen->m_queueSwitch) {
                NormalDialog(HDText("BQ_bq_descr",
                                    "{Creatures Queue}\n\nAdds a queue of stacks awaiting their turn"
                                    " to the combat interface."),
                             NORMAL_DIALOG_POPUP);
                helpID = NO_HELP_ROW;
            }
            if (helpID >= 0)
                NormalDialog(gCombatOptionsHelp[helpID].RightClick, NORMAL_DIALOG_POPUP);
        }
    } else if (msg.id == MESSAGE_KEY_DOWN) {
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT: {
            i32 id = g_combatOptionsScreen->findWidget(msg.mouseX, msg.mouseY);
            if (id >= TCombatOptionsWindow::AUTO_CREATURES_ID
                    && id <= TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID
                    && button::click_sample) {
                button::click_sample->memSample.memVolume = BUTTON_CLICK_VOLUME;
                button::click_sample->memSample.memLooping = MILES_PLAY_ONCE;
                button::click_sample->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
                gpSoundManager->MemorySample(button::click_sample);
            }
            break;
        }
        case widget::WIDGET_DESELECT: {
            if (msg.codeY == TMainMenu::LOAD_GAME_ID || msg.codeY == TMainMenu::RESTART_ID
                || msg.codeY == TMainMenu::MAIN_MENU_ID) {
                NormalDialog((*GameText)[GENERAL_TEXT_UNSAVED_GAME_COMMAND_CONFIRM],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    exitFlag = true;
            } else if (msg.codeY == DIALOG_RETURN_OK) {
                exitFlag = true;
            } else {
                bool prefsChanged = false;
                switch (msg.codeY) {
                case TCombatOptionsWindow::DEFAULT_ID: {
                    SetDefaultCombatOptions();
                    g_combatOptionsScreen->HighlightCombatSpeed();
                    g_combatOptionsScreen->HighlightGrid();
                    g_combatOptionsScreen->HighlightMovementShadow();
                    g_combatOptionsScreen->HighlightMouseShadow();
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CREATURES_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCreatures);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoSpells);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CATAPULT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCatapult);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_BALLISTA_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoBallista);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoFirstAidTent);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_STATS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        g_combatOptionsScreen->SpellBookCheckFrame());
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::MUSIC_VOLUME_0_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_1_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_2_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_3_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_4_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_5_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_6_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_7_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_8_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_9_ID: {
                    if (!gConfig.musicOn && !gpSoundManager->ds) {
                        NormalDialog(
                            (*GameText)[
                                GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE],
                            NORMAL_DIALOG_DEFAULT);
                        break;
                    }
                    gConfig.musicOn = msg.codeY - TCombatOptionsWindow::MUSIC_VOLUME_0_ID;
                    for (i = TCombatOptionsWindow::MUSIC_VOLUME_0_ID;
                         i <= TCombatOptionsWindow::MUSIC_VOLUME_9_ID; ++i)
                        g_combatOptionsScreen->GetWidget(i)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.musicOn
                            + TCombatOptionsWindow::MUSIC_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.musicOn
                            + TCombatOptionsWindow::MUSIC_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);
                    gpSoundManager->AdjustMusicVolumes();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::EFFECTS_VOLUME_0_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_1_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_2_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_3_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_4_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_5_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_6_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_7_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_8_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_9_ID: {
                    if (!gConfig.soundOn && !gpSoundManager->ds) {
                        NormalDialog(
                            (*GameText)[
                                GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE],
                            NORMAL_DIALOG_DEFAULT);
                        break;
                    }
                    gConfig.soundOn = msg.codeY - TCombatOptionsWindow::EFFECTS_VOLUME_0_ID;
                    gConfig.lastSoundVolume = gConfig.soundOn;
                    for (i = TCombatOptionsWindow::EFFECTS_VOLUME_0_ID;
                         i <= TCombatOptionsWindow::EFFECTS_VOLUME_9_ID; ++i)
                        g_combatOptionsScreen->GetWidget(i)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.soundOn
                            + TCombatOptionsWindow::EFFECTS_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.soundOn
                            + TCombatOptionsWindow::EFFECTS_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);
                    gpSoundManager->AdjustSoundVolumes();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID:
                    if (g_combatOptionsScreen->m_queueSwitch) {
                        g_combatOptionsScreen->m_queueShown = !g_combatOptionsScreen->m_queueShown;
                    } else {
                        gConfig.AnimateSpellBook ^= 1;
                        prefsChanged = true;
                        g_combatOptionsScreen->bPrefsChanged = true;
                    }
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        g_combatOptionsScreen->SpellBookCheckFrame());
                    break;

                case TCombatOptionsWindow::AUTO_CREATURES_ID:
                    gConfig.AutoCreatures ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CREATURES_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCreatures);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_SPELLS_ID:
                    gConfig.AutoSpells ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoSpells);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_CATAPULT_ID:
                    gConfig.AutoCatapult ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CATAPULT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCatapult);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_BALLISTA_ID:
                    gConfig.AutoBallista ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_BALLISTA_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoBallista);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID:
                    gConfig.AutoFirstAidTent ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoFirstAidTent);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::ANIMATION_SPEED_0_ID:
                case TCombatOptionsWindow::ANIMATION_SPEED_1_ID:
                case TCombatOptionsWindow::ANIMATION_SPEED_2_ID: {
                    gConfig.iCombatSpeed =
                        msg.codeY - TCombatOptionsWindow::ANIMATION_SPEED_0_ID;
                    g_combatOptionsScreen->HighlightCombatSpeed();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::CREATURE_INFO_STATS_ID:
                    if (gConfig.iCombatViewArmy
                            != TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE) {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE;
                        g_combatOptionsScreen->GetWidget(
                            TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME, 0);
                    } else {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE;
                    }
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_STATS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID:
                    if (gConfig.iCombatViewArmy
                            != TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT) {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT;
                        g_combatOptionsScreen->GetWidget(
                            TCombatOptionsWindow::CREATURE_INFO_STATS_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME, 0);
                    } else {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE;
                    }
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::VIEW_HEX_ID:
                    gConfig.bCombatShowEntireGrid ^= 1;
                    g_combatOptionsScreen->HighlightGrid();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::MOVEMENT_SHADOW_ID:
                    gConfig.iCombatGridLevel ^= 1;
                    g_combatOptionsScreen->HighlightMovementShadow();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::SHADOW_CURSOR_ID:
                    gConfig.bCombatShowMouseHex ^= 1;
                    g_combatOptionsScreen->HighlightMouseShadow();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                default:
                    break;
                }
                if (prefsChanged)
                    UpdateCombatOptions(0);
            }
        }
        break;
        }
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

static void UpdateCombatOptions(i32 bFirstUpdate)
{
    if (!bFirstUpdate) {
        g_combatOptionsScreen->DrawWindow(true);
    }
}

i32 TCombatOptionsWindow::SpellBookCheckFrame() const
{
    return m_queueSwitch ? m_queueShown : gConfig.AnimateSpellBook;
}
