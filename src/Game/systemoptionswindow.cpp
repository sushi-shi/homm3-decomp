#include "systemoptionswindow.h"

#include <string.h>

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "exec.h"
#include "game.h"
#include "gamefolders.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "iconwdgt.h"
#include "kb.h"
#include "language.h"
#include "mainmenu.h"
#include "message.h"
#include "misc.h"
#include "prefs.h"
#include "remote.h"
#include "netmsg.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "Platform/Folder.h"

static const i32 OPTIONS_WIDTH = 481;
static const i32 OPTIONS_HEIGHT = 487;

// When this window opens, the adventure screen's status line shows a copy
// of one of the adventure window's help texts, the hint of the button that
// opened it. Find which, so that it can be shown in another language.
static i32 shownAdventureHelp()
{
    if (!gpAdvManager || !gpAdvManager->advWindow
            || !gpAdvManager->advWindow->RolloverWidget)
        return -1;
    const char* shown = gpAdvManager->advWindow->RolloverWidget->GetText();
    for (i32 i = 0; i <= TAdventureMapWindow::HELP_ROLLOVER; i++) {
        const char* text = gAdventureWindowHelp[i].Rollover;
        if (text && strcmp(shown, text) == 0)
            return i;
    }
    return -1;
}

// The options menu applies changes as the player makes them. DoModal
// writes the preferences when the window closes and sends any change
// to Quick Combat to the other players.
// With HD+ the quick combat box is the HD edition's own setting
// (HD.QuickCombat), which every battle copies into the game's; changing
// it tells no other player.
static bool HDQuickCombatSetting()
{
    return gHDOptions.active && gHDOptions.hdPlus;
}

static i32 QuickCombatShown()
{
    return HDQuickCombatSetting() ? gHDOptions.quickCombat : gConfig.QuickCombat;
}

TSystemOptionsWindow::TSystemOptionsWindow()
    : CAdvPopup(gScreen.originX + (LAYOUT_WIDTH - OPTIONS_WIDTH) / 2,
                gScreen.originY + (LAYOUT_HEIGHT - OPTIONS_HEIGHT) / 2,
                OPTIONS_WIDTH, OPTIONS_HEIGHT,
                SAVEBACK | DROP_SHADOW),
      bPrefsChanged(false),
      m_adventureHelp(shownAdventureHelp()),
      m_languageChanged(false)
{
    quickCombatSave = gConfig.QuickCombat;
    Widgets.reserve(NWIDGETS);

    i32 i;
    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 481, 487, BACKGROUND_ID, "SysOpBck.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    // These two-frame buttons show frame 1 at rest and frame 0 when pressed.
    Widgets.push_back(new button(246, 298, 100, 48,
        TMainMenu::LOAD_GAME_ID, "soload.def", 1, 0, false, KEYCODE_L));
    Widgets.push_back(new button(357, 298, 100, 48,
        TMainMenu::SAVE_GAME_ID, "sosave.def", 1, 0, false, KEYCODE_S));
    Widgets.push_back(new button(246, 357, 100, 48,
        TMainMenu::RESTART_ID, "sorstrt.def", 1, 0, false, KEYCODE_R));
    Widgets.push_back(new button(357, 357, 100, 48,
        TMainMenu::MAIN_MENU_ID, "somain.def", 1, 0, false, KEYCODE_M));
    Widgets.push_back(new button(246, 415, 100, 48,
        TMainMenu::QUIT_ID, "soquit.def", 1, 0, false, KEYCODE_Q));
    Widgets.push_back(new button(357, 415, 100, 48,
        DIALOG_RETURN_OK, "soretrn.def", 1, 0, false, KEYCODE_ESCAPE));

    // Each volume control has ten separate clickable icons.
    for (i = 0; i < VOLUME_STEPS; i++) {
        Widgets.push_back(new iconWidget(
            29 + i * (VOLUME_STEP_WIDTH + 1), 359,
            VOLUME_STEP_WIDTH, VOLUME_STEP_HEIGHT,
            i + MUSIC_VOLUME_0_ID, "syslb.def"));
    }

    for (i = 0; i < VOLUME_STEPS; i++) {
        Widgets.push_back(new iconWidget(
            29 + i * (VOLUME_STEP_WIDTH + 1), 425,
            VOLUME_STEP_WIDTH, VOLUME_STEP_HEIGHT,
            i + EFFECTS_VOLUME_0_ID, "syslb.def"));
    }

    Widgets.push_back(new button(28, 77, 46, 32,
        HERO_SPEED_WALK_ID, "sysopb1.def"));
    Widgets.push_back(new button(76, 77, 46, 32,
        HERO_SPEED_CANTER_ID, "sysopb2.def"));
    Widgets.push_back(new button(124, 77, 46, 32,
        HERO_SPEED_GALLOP_ID, "sysopb3.def"));
    Widgets.push_back(new button(172, 77, 46, 32,
        HERO_SPEED_JUMP_ID, "sysopb4.def"));
    Widgets.push_back(new button(28, 144, 46, 32,
        AI_SPEED_CANTER_ID, "sysopb5.def"));
    Widgets.push_back(new button(76, 144, 46, 32,
        AI_SPEED_GALLOP_ID, "sysopb6.def"));
    Widgets.push_back(new button(124, 144, 46, 32,
        AI_SPEED_JUMP_ID, "sysopb7.def"));
    Widgets.push_back(new button(172, 144, 46, 32,
        AI_SPEED_NONE_ID, "sysopb8.def"));
    Widgets.push_back(new button(28, 210, 62, 32,
        WINDOW_SCROLL_SLOW, "sysopb9.def"));
    Widgets.push_back(new button(92, 210, 62, 32,
        WINDOW_SCROLL_MEDIUM, "sysob10.def"));
    Widgets.push_back(new button(156, 210, 62, 32,
        WINDOW_SCROLL_FAST, "sysob11.def"));
    Widgets.push_back(new button(28, 276, 94, 32,
        VIDEO_QUALITY_HIGH, "sysob12.def"));
    Widgets.push_back(new button(124, 276, 94, 32,
        VIDEO_QUALITY_LOW, "sysob13.def"));

    Widgets.push_back(new iconWidget(
        246, 55, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        SHOW_PATH_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 87, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        MOVE_REMINDER_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 119, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        QUICK_COMBAT_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 151, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        VIDEO_SUBTITLES_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 183, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        TOWN_OUTLINES_ID, "sysopchk.def"));
    Widgets.push_back(new iconWidget(
        246, 215, OPTION_CHECK_WIDTH, OPTION_CHECK_HEIGHT,
        ANIMATE_SPELLBOOK_ID, "sysopchk.def"));

    Widgets.push_back(label(
        26, 19, 432, 28, GENERAL_TEXT_SYSTEM_OPTIONS, "bigfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 56, 193, 20, GENERAL_TEXT_HERO_SPEED, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 122, 193, 20, GENERAL_TEXT_ENEMY_SPEED, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 188, 193, 20, GENERAL_TEXT_MAP_SCROLL_SPEED, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 254, 193, 20, GENERAL_TEXT_VIDEO_QUALITY, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 339, 193, 20, GENERAL_TEXT_MUSIC_VOLUME, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        26, 406, 193, 20, GENERAL_TEXT_EFFECTS_VOLUME, "medfont.fnt",
        font::HEADING, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    Widgets.push_back(label(
        282, 55, 182, 24, GENERAL_TEXT_SHOW_MOVE_PATH, "medfont.fnt",
        font::PRIMARY, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        282, 87, 182, 24, GENERAL_TEXT_SHOW_HERO_REMINDER, "medfont.fnt",
        font::PRIMARY, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        282, 119, 182, 24, GENERAL_TEXT_QUICK_COMBAT, "medfont.fnt",
        font::PRIMARY, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        282, 151, 182, 24, GENERAL_TEXT_VIDEO_SUBTITLES, "medfont.fnt",
        font::PRIMARY, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(label(
        282, 183, 182, 24, GENERAL_TEXT_TOWN_BUILDING_OUTLINES, "medfont.fnt",
        font::PRIMARY, font::VERT_CENTER_JUSTIFIED));
    // The HD edition puts "Show object messages" in the place of the spell
    // book animation (UI.AdvMgr.SkipMapMsgs, read by the adventure map).
    if (gHDOptions.active)
        Widgets.push_back(new textWidget(
            282, 215, 182, 24, HDText("ShowMapMsgs", "Show object messages"),
            "medfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::VERT_CENTER_JUSTIFIED));
    else
        Widgets.push_back(label(
            282, 215, 182, 24, GENERAL_TEXT_SPELL_BOOK_ANIMATION, "medfont.fnt",
            font::PRIMARY, font::VERT_CENTER_JUSTIFIED));

    // The port's language switch, below the check boxes: the name of the
    // selected language on a plain leather button, between the arrows of
    // the scenario's advanced options.
    //
    //   < [ English ] >
    //
    // The left arrow selects the previous language, the right arrow and
    // the button the next one.
    m_languageButton = NULL;
    if (language::Count() > 1) {
        m_languageButton = new textButton(
            301, 245, 108, 16, LANGUAGE_ID, "ovbutn3.def",
            language::Name(language::Current()), "smalfont.fnt",
            0, 1, false, 0, widget::BUTTON, font::PRIMARY);
        Widgets.push_back(m_languageButton);
        Widgets.push_back(new button(
            284, 241, 11, 24, PREVIOUS_LANGUAGE_ID, "adoplfa.def"));
        Widgets.push_back(new button(
            415, 241, 11, 24, NEXT_LANGUAGE_ID, "adoprta.def"));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    // Show one icon in each row, at the selected volume.
    for (i = MUSIC_VOLUME_0_ID; i <= MUSIC_VOLUME_9_ID; ++i)
        GetWidget(i)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);

    for (i = EFFECTS_VOLUME_0_ID; i <= EFFECTS_VOLUME_9_ID;
         ++i)
        GetWidget(i)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);

    for (i = HERO_SPEED_WALK_ID; i <= HERO_SPEED_JUMP_ID; ++i)
        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.walkSpeed[1] + HERO_SPEED_BASE_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);

    for (i = AI_SPEED_CANTER_ID; i <= AI_SPEED_NONE_ID; ++i)
        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.walkSpeed[0]
            + AI_SPEED_BASE_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);

    GetWidget(SHOW_PATH_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.ShowRoute);

    if (!gpGame->is_tutorial) {
        GetWidget(MOVE_REMINDER_ID)->send_message(
            widget::WIDGET_SET_ICON_FRAME, gConfig.MoveReminder);
        GetWidget(QUICK_COMBAT_ID)->send_message(
            widget::WIDGET_SET_ICON_FRAME, QuickCombatShown());
    } else {
        GetWidget(MOVE_REMINDER_ID)->send_message(
            widget::WIDGET_SET_ICON_FRAME, 0);
        GetWidget(MOVE_REMINDER_ID)->send_message(
            widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);
        GetWidget(MOVE_REMINDER_ID)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_ACTIVE);
        GetWidget(QUICK_COMBAT_ID)->send_message(
            widget::WIDGET_SET_ICON_FRAME, 0);
        GetWidget(QUICK_COMBAT_ID)->send_message(
            widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);
        GetWidget(QUICK_COMBAT_ID)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_ACTIVE);
    }

    GetWidget(VIDEO_SUBTITLES_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.VideoSubtitles);
    GetWidget(TOWN_OUTLINES_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.TownOutlines);
    GetWidget(ANIMATE_SPELLBOOK_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME,
        gHDOptions.active ? !gHDOptions.skipMapMessages : gConfig.AnimateSpellBook);

    for (i = WINDOW_SCROLL_SLOW; i <= WINDOW_SCROLL_FAST;
         ++i)
        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.WindowScrollSpeed
            + WINDOW_SCROLL_SLOW)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);

    for (i = VIDEO_QUALITY_LOW; i <= VIDEO_QUALITY_HIGH; ++i)
        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.PreferBink + VIDEO_QUALITY_LOW)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);

    UpdateSystemOptions(true);
}

// A text label of the window, kept to show another language.
textWidget* TSystemOptionsWindow::label(i32 x, i32 y, i32 width, i32 height,
                                        i32 text, const char* fontName,
                                        font::TColor color, u32 justify)
{
    textWidget* result = new textWidget(
        x, y, width, height, (*GameText)[text], fontName,
        color, NO_WIDGET_ID, justify);
    m_labels.push_back(std::make_pair(result, text));
    return result;
}

// The language switch has reloaded the pictures in place. Draw the
// adventure screen around the window again, with its status line in the
// new language, then give the labels their new text and draw the window.
void TSystemOptionsWindow::ShowLanguage()
{
    if (gpAdvManager && gpAdvManager->advWindow) {
        // The status line still has its text in the language before. A text
        // about something on the map returns when the pointer moves there.
        textWidget* rollover = gpAdvManager->advWindow->RolloverWidget;
        const char* help = m_adventureHelp >= 0
            ? gAdventureWindowHelp[m_adventureHelp].Rollover : "";
        if (rollover)
            rollover->SetText(help);
        // The adventure window sleeps while this window is open, and a
        // sleeping widget takes no message, not even to draw itself.
        gpAdvManager->advWindow->Sleep(false);
        gpAdvManager->RedrawAdvScreen(false);
        gpAdvManager->advWindow->Sleep(true);
        // The redraw paints the line's background over the text.
        if (rollover) {
            rollover->SetText(help);
            rollover->Draw();
        }
    }
    // The switch loaded the background again, in the file's own colors.
    GetWidget(BACKGROUND_ID)->send_message(widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
                                           gpGame->GetLocalPlayerGamePos());
    for (std::vector<std::pair<textWidget*, i32> >::iterator it = m_labels.begin();
         it != m_labels.end(); ++it)
        it->first->SetText((*GameText)[it->second]);
    if (m_languageButton)
        m_languageButton->SetText(language::Name(language::Current()));
    ReplaceBackground();
    DrawWindow(false);
    gpWindowManager->UpdateScreen();
}

TSystemOptionsWindow::~TSystemOptionsWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// The first six Help.txt entries describe the command buttons.
i32 TSystemOptionsWindow::convertID2HelpID(i32 id) const
{
    if (id < 0)
        return -1;
    if (id >= MUSIC_VOLUME_0_ID && id <= ANIMATE_SPELLBOOK_ID)
        return id - 195;

    i32 helpID;
    switch (id) {
    case TMainMenu::MAIN_MENU_ID: helpID = 0; break;
    case TMainMenu::LOAD_GAME_ID: helpID = 1; break;
    case TMainMenu::SAVE_GAME_ID: helpID = 2; break;
    case TMainMenu::RESTART_ID: helpID = 3; break;
    case TMainMenu::QUIT_ID: helpID = 4; break;
    case DIALOG_RETURN_OK: helpID = 5; break;
    default: helpID = -1; break;
    }
    return helpID;
}

void TSystemOptionsWindow::DoModal()
{
    bPrefsChanged = false;
    heroWindow::DoModal(false);

    if (bPrefsChanged) {
        if (gbRemoteOn
                && gConfig.QuickCombat != quickCombatSave) {
            gpGame->GetLocalPlayer()->quickCombat =
                gConfig.QuickCombat;
            CCombatTypeMsg combatType(gConfig.QuickCombat);
            TransmitRemoteData(&combatType, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        WritePrefs();
    }
}

// The HD edition refuses a restart outside campaigns when the map's file
// is gone (the game would end the running game and then fail to read the
// map), and keeps the window open.
static bool RestartMapMissing()
{
    if (!gHDOptions.active || !kHDMiscChecks || gbInCampaign)
        return false;
    const std::string map = FolderPath(gpGame->sSetup.m_path, gpGame->sSetup.cFilename);
    return !platform::fileExists(map.c_str());
}

// The local prefsChanged requests an immediate redraw. bPrefsChanged
// remembers that something changed during the entire dialog.
i32 TSystemOptionsWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    i32 i;
    i32 save;
    bool exitFlag = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
    {
        if (msg.codeX == widget::WIDGET_SELECT ||
            msg.codeX == widget::WIDGET_RIGHT_SELECT)
        {
            i32 helpID = convertID2HelpID(msg.codeY);
            if (msg.codeY == ANIMATE_SPELLBOOK_ID && gHDOptions.active)
                NormalDialog(HDText("ShowMapMsgs", "Show object messages"),
                             NORMAL_DIALOG_POPUP);
            else if (helpID >= 0)
                NormalDialog(gSystemOptionsHelp[helpID].RightClick, NORMAL_DIALOG_POPUP);
        }
    }
    else if (msg.id == MESSAGE_KEY_DOWN)
    {
    }
    else if (msg.id == MESSAGE_WIDGET)
    {
        switch (msg.codeX)
        {
        case widget::WIDGET_SELECT:
        {
            i32 id = findWidget(msg.mouseX, msg.mouseY);
            if (id >= SHOW_PATH_ID && id <= ANIMATE_SPELLBOOK_ID &&
                button::click_sample)
            {
                button::click_sample->memSample.memVolume = BUTTON_CLICK_VOLUME;
                button::click_sample->memSample.memLooping = MILES_PLAY_ONCE;
                button::click_sample->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
                gpSoundManager->MemorySample(button::click_sample);
            }
            break;
        }
        case widget::WIDGET_DESELECT:
        {
            if (msg.codeY == TMainMenu::RESTART_ID && RestartMapMissing())
            {
                NormalDialog(HDText("NoRestart", "Map file not found.\nCannot restart!"),
                             NORMAL_DIALOG_DEFAULT);
            }
            else if (msg.codeY == TMainMenu::LOAD_GAME_ID
                || msg.codeY == TMainMenu::MAIN_MENU_ID
                || msg.codeY == TMainMenu::QUIT_ID)
            {
                NormalDialog((*GameText)[GENERAL_TEXT_UNSAVED_GAME_COMMAND_CONFIRM],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    exitFlag = true;
            }
            else if (msg.codeY == TMainMenu::SAVE_GAME_ID
                     || msg.codeY == TMainMenu::RESTART_ID
                     || msg.codeY == DIALOG_RETURN_OK)
                exitFlag = true;

            else if (msg.codeY == LANGUAGE_ID
                     || msg.codeY == PREVIOUS_LANGUAGE_ID
                     || msg.codeY == NEXT_LANGUAGE_ID)
            {
                i32 step = msg.codeY == PREVIOUS_LANGUAGE_ID
                    ? language::Count() - 1 : 1;
                if (language::Select((language::Current() + step) % language::Count()))
                {
                    m_languageChanged = true;
                    ShowLanguage();
                }
            }

            else
            {
                bool prefsChanged = false;
                switch (msg.codeY)
                {
                case VIDEO_QUALITY_LOW:
                case VIDEO_QUALITY_HIGH:
                {
                    gConfig.PreferBink = msg.codeY - VIDEO_QUALITY_LOW;
                    for (i = VIDEO_QUALITY_LOW; i <= VIDEO_QUALITY_HIGH; ++i)
                        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
                                                  widget::WIDGET_DIMMED);
                    GetWidget(gConfig.PreferBink + VIDEO_QUALITY_LOW)
                        ->send_message(widget::WIDGET_SET_STATUS,
                                      widget::WIDGET_DIMMED);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case WINDOW_SCROLL_SLOW:
                case WINDOW_SCROLL_MEDIUM:
                case WINDOW_SCROLL_FAST:
                {
                    gConfig.WindowScrollSpeed = msg.codeY - WINDOW_SCROLL_SLOW;
                    for (i = WINDOW_SCROLL_SLOW; i <= WINDOW_SCROLL_FAST; ++i)
                        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
                                                  widget::WIDGET_DIMMED);
                    GetWidget(gConfig.WindowScrollSpeed +
                              WINDOW_SCROLL_SLOW)
                        ->send_message(widget::WIDGET_SET_STATUS,
                                      widget::WIDGET_DIMMED);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case HERO_SPEED_WALK_ID:
                case HERO_SPEED_CANTER_ID:
                case HERO_SPEED_GALLOP_ID:
                case HERO_SPEED_JUMP_ID:
                {
                    gConfig.walkSpeed[1] = msg.codeY - HERO_SPEED_BASE_ID;
                    for (i = HERO_SPEED_WALK_ID; i <= HERO_SPEED_JUMP_ID; ++i)
                        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
                                                  widget::WIDGET_DIMMED);
                    GetWidget(gConfig.walkSpeed[1]
                              + HERO_SPEED_BASE_ID)
                        ->send_message(widget::WIDGET_SET_STATUS,
                                      widget::WIDGET_DIMMED);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case AI_SPEED_CANTER_ID:
                case AI_SPEED_GALLOP_ID:
                case AI_SPEED_JUMP_ID:
                case AI_SPEED_NONE_ID:
                {
                    gConfig.walkSpeed[0] = msg.codeY - AI_SPEED_BASE_ID;
                    if (gConfig.walkSpeed[0] != AI_SPEED_BLACKOUT_VALUE)
                        gConfig.BlackoutComputer = 0;
                    else
                        gConfig.BlackoutComputer = 1;
                    for (i = AI_SPEED_CANTER_ID; i <= AI_SPEED_NONE_ID; ++i)
                        GetWidget(i)->send_message(widget::WIDGET_CLEAR_STATUS,
                                                  widget::WIDGET_DIMMED);
                    GetWidget(gConfig.walkSpeed[0] +
                              AI_SPEED_BASE_ID)
                        ->send_message(widget::WIDGET_SET_STATUS,
                                      widget::WIDGET_DIMMED);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case MUSIC_VOLUME_0_ID:
                case MUSIC_VOLUME_1_ID:
                case MUSIC_VOLUME_2_ID:
                case MUSIC_VOLUME_3_ID:
                case MUSIC_VOLUME_4_ID:
                case MUSIC_VOLUME_5_ID:
                case MUSIC_VOLUME_6_ID:
                case MUSIC_VOLUME_7_ID:
                case MUSIC_VOLUME_8_ID:
                case MUSIC_VOLUME_9_ID:
                {
                    if (!gConfig.musicOn && !gpSoundManager->ds)
                    {
                        NormalDialog(
                            (*GameText)[GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE],
                            NORMAL_DIALOG_DEFAULT);
                        break;
                    }
                    gConfig.musicOn = msg.codeY - MUSIC_VOLUME_0_ID;
                    for (i = MUSIC_VOLUME_0_ID; i <= MUSIC_VOLUME_9_ID; ++i)
                        GetWidget(i)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)
                        ->send_message(
                            widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);
                    save = gpSoundManager->m_playSounds;
                    gpSoundManager->m_playSounds = 1;
                    gpSoundManager->AdjustMusicVolumes();
                    gpSoundManager->m_playSounds = save;
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case EFFECTS_VOLUME_0_ID:
                case EFFECTS_VOLUME_1_ID:
                case EFFECTS_VOLUME_2_ID:
                case EFFECTS_VOLUME_3_ID:
                case EFFECTS_VOLUME_4_ID:
                case EFFECTS_VOLUME_5_ID:
                case EFFECTS_VOLUME_6_ID:
                case EFFECTS_VOLUME_7_ID:
                case EFFECTS_VOLUME_8_ID:
                case EFFECTS_VOLUME_9_ID:
                {
                    if (!gConfig.soundOn && !gpSoundManager->ds)
                    {
                        NormalDialog(
                            (*GameText)[GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE],
                            NORMAL_DIALOG_DEFAULT);
                        break;
                    }
                    gConfig.soundOn = msg.codeY - EFFECTS_VOLUME_0_ID;
                    gConfig.lastSoundVolume = gConfig.soundOn;
                    for (i = EFFECTS_VOLUME_0_ID; i <= EFFECTS_VOLUME_9_ID; ++i)
                        GetWidget(i)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)
                        ->send_message(
                            widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);
                    save = gpSoundManager->m_playSounds;
                    gpSoundManager->m_playSounds = 1;
                    gpSoundManager->AdjustSoundVolumes();
                    gpSoundManager->m_playSounds = save;
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                }

                case SHOW_PATH_ID:
                    gConfig.ShowRoute ^= 1;
                    GetWidget(SHOW_PATH_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.ShowRoute);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                case MOVE_REMINDER_ID:
                    gConfig.MoveReminder ^= 1;
                    GetWidget(MOVE_REMINDER_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.MoveReminder);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                case QUICK_COMBAT_ID:
                    if (HDQuickCombatSetting()) {
                        gHDOptions.SetQuickCombat(!gHDOptions.quickCombat);
                        GetWidget(QUICK_COMBAT_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                          gHDOptions.quickCombat);
                        break;
                    }
                    gConfig.QuickCombat ^= 1;
                    GetWidget(QUICK_COMBAT_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.QuickCombat);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                case TOWN_OUTLINES_ID:
                    gConfig.TownOutlines ^= 1;
                    GetWidget(TOWN_OUTLINES_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.TownOutlines);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                case VIDEO_SUBTITLES_ID:
                    gConfig.VideoSubtitles ^= 1;
                    GetWidget(VIDEO_SUBTITLES_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.VideoSubtitles);
                    prefsChanged = true;
                    bPrefsChanged = true;
                    break;
                case ANIMATE_SPELLBOOK_ID:
                    if (gHDOptions.active) {
                        gHDOptions.SetSkipMapMessages(!gHDOptions.skipMapMessages);
                        GetWidget(ANIMATE_SPELLBOOK_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                          !gHDOptions.skipMapMessages);
                        break;
                    }
                    gConfig.AnimateSpellBook ^= 1;
                    GetWidget(ANIMATE_SPELLBOOK_ID)
                        ->send_message(widget::WIDGET_SET_ICON_FRAME,
                                      gConfig.AnimateSpellBook);
                    prefsChanged = true;
                    bPrefsChanged = true;
                }

                if (prefsChanged)
                {
                    UpdateSystemOptions(false);
                }
            }
            break;
        }
        }
    }
    if (exitFlag)
    {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

void TSystemOptionsWindow::UpdateSystemOptions(bool bFirstUpdate)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    if (bFirstUpdate && gbRemoteOn) {
        GetWidget(TMainMenu::RESTART_ID)->enable(false);
        // The first broadcast still addresses widget zero. This window
        // has no such widget. The next two broadcasts target Load Game.
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
        msg.codeY = TMainMenu::LOAD_GAME_ID;
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DIMMED_NODRAW;
        BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_ACTIVE;
        BroadcastMessage(msg);
    }
    if (!bFirstUpdate)
        DrawWindow(true);
}

// Load, Save, Restart, Main Menu and Quit are taken out and their place
// covered by the dialog texture, so only the preferences remain. The
// language switch goes too: it draws the adventure screen in the new
// language, not the menus. The network message of a changed quick combat
// is not sent (no game runs); the preferences are written and the menu's
// music comes back.
void TSystemOptionsWindow::ShowOutsideGame()
{
    VideoPause();
    {
        TSystemOptionsWindow window;
        static const i32 commands[] = {
            TMainMenu::LOAD_GAME_ID, TMainMenu::SAVE_GAME_ID, TMainMenu::RESTART_ID,
            TMainMenu::MAIN_MENU_ID, TMainMenu::QUIT_ID,
            LANGUAGE_ID, PREVIOUS_LANGUAGE_ID, NEXT_LANGUAGE_ID
        };
        for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
            widget* command = window.GetWidget(commands[i]);
            if (command)
                window.RemoveWidget(command);
        }
        bitmapBorder* cover = new bitmapBorder(235, 269, 231, 202, NO_WIDGET_ID,
                                               "DiBoxBck.pcx", widget::BITMAP_BORDER);
        window.Widgets.push_back(cover);
        window.AddWidget(cover, window.headWidget ? window.headWidget->priority : 0);
        window.heroWindow::DoModal(false);
    }
    WritePrefs();
    VideoResume();
    gpSoundManager->StartMP3("MainMenu");
}

void OpenHDSystemOptions(const message& msg)
{
    if (!gHDOptions.active || !kHDMainMenuSystemMenu)
        return;
    if ((msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_F5)
            || msg.id == MESSAGE_MIDDLE_BUTTON_UP)
        TSystemOptionsWindow::ShowOutsideGame();
}
