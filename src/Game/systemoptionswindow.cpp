#include "va.h"

#include "systemoptionswindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "exec.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "mainmenu.h"
#include "message.h"
#include "misc.h"
#include "prefs.h"
#include "remote.h"
#include "netmsg.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// The options menu applies changes as the player makes them. DoModal
// writes the preferences when the window closes and sends any change
// to Quick Combat to the other players.
//
// Evidence: DC retains the text subscripts and Mac 0x1ab964 retains the
// nested vector lookup.
VA(0x005b1790, 0x187C)
DC_ADDRESS(0x15f588, 0x10ac)
MAC_ADDRESS(0x1aa2ec, 0x2534)  // sole sysopbck.pcx reference + vtable block
DC_LOC(43, 152)
TSystemOptionsWindow::TSystemOptionsWindow()
    : CAdvPopup(159, 56, 481, 487,
                SAVEBACK | DROP_SHADOW),
      bPrefsChanged(false)
{
    quickCombatSave = gConfig.QuickCombat;
    Widgets.reserve(NWIDGETS);

    int i;
    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 481, 487, BACKGROUND_ID, "SysOpBck.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new button(246, 298, 100, 48,
        TMainMenu::LOAD_GAME_ID, "soload.def", 1, 0, false, KEYCODE_L, widget::BUTTON));
    Widgets.push_back(new button(357, 298, 100, 48,
        TMainMenu::SAVE_GAME_ID, "sosave.def", 1, 0, false, KEYCODE_S, widget::BUTTON));
    Widgets.push_back(new button(246, 357, 100, 48,
        TMainMenu::RESTART_ID, "sorstrt.def", 1, 0, false, KEYCODE_R, widget::BUTTON));
    Widgets.push_back(new button(357, 357, 100, 48,
        TMainMenu::MAIN_MENU_ID, "somain.def", 1, 0, false, KEYCODE_M, widget::BUTTON));
    Widgets.push_back(new button(246, 415, 100, 48,
        TMainMenu::QUIT_ID, "soquit.def", 1, 0, false, KEYCODE_Q, widget::BUTTON));
    Widgets.push_back(new button(357, 415, 100, 48,
        DIALOG_RETURN_OK, "soretrn.def", 1, 0, false, KEYCODE_ESCAPE, widget::BUTTON));

    // Each volume control has ten separate clickable icons.
    for (i = 0; i < 10; i++) {
        Widgets.push_back(new iconWidget(
            29 + i * 19, 359, 18, 36, i + MUSIC_VOLUME_0_ID, "syslb.def",
            0, 0, false, 0, widget::ICON_WIDGET));
    }

    for (i = 0; i < 10; i++) {
        Widgets.push_back(new iconWidget(
            29 + i * 19, 425, 18, 36, i + EFFECTS_VOLUME_0_ID,
            "syslb.def", 0, 0, false, 0, widget::ICON_WIDGET));
    }

    Widgets.push_back(new button(28, 77, 46, 32,
        HERO_SPEED_WALK_ID, "sysopb1.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(76, 77, 46, 32,
        HERO_SPEED_CANTER_ID, "sysopb2.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(124, 77, 46, 32,
        HERO_SPEED_GALLOP_ID, "sysopb3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(172, 77, 46, 32,
        HERO_SPEED_JUMP_ID, "sysopb4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(28, 144, 46, 32,
        AI_SPEED_CANTER_ID, "sysopb5.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(76, 144, 46, 32,
        AI_SPEED_GALLOP_ID, "sysopb6.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(124, 144, 46, 32,
        AI_SPEED_JUMP_ID, "sysopb7.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(172, 144, 46, 32,
        AI_SPEED_NONE_ID, "sysopb8.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(28, 210, 62, 32,
        WINDOW_SCROLL_SLOW, "sysopb9.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(92, 210, 62, 32,
        WINDOW_SCROLL_MEDIUM, "sysob10.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(156, 210, 62, 32,
        WINDOW_SCROLL_FAST, "sysob11.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(28, 276, 94, 32,
        VIDEO_QUALITY_HIGH, "sysob12.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(124, 276, 94, 32,
        VIDEO_QUALITY_LOW, "sysob13.def", 0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new iconWidget(246, 55, 32, 24,
        SHOW_PATH_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(246, 87, 32, 24,
        MOVE_REMINDER_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(246, 119, 32, 24,
        QUICK_COMBAT_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(246, 151, 32, 24,
        VIDEO_SUBTITLES_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(246, 183, 32, 24,
        TOWN_OUTLINES_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(246, 215, 32, 24,
        ANIMATE_SPELLBOOK_ID, "sysopchk.def", 0, 0, false, 0,
        widget::ICON_WIDGET));

    Widgets.push_back(new textWidget(
        26, 19, 432, 28, (*GameText)[GENERAL_TEXT_SYSTEM_OPTIONS], "bigfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 56, 193, 20, (*GameText)[GENERAL_TEXT_HERO_SPEED], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 122, 193, 20, (*GameText)[GENERAL_TEXT_ENEMY_SPEED], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 188, 193, 20, (*GameText)[GENERAL_TEXT_MAP_SCROLL_SPEED], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 254, 193, 20, (*GameText)[GENERAL_TEXT_VIDEO_QUALITY], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 339, 193, 20, (*GameText)[GENERAL_TEXT_MUSIC_VOLUME], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        26, 406, 193, 20, (*GameText)[GENERAL_TEXT_EFFECTS_VOLUME], "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new textWidget(
        282, 55, 182, 24, (*GameText)[GENERAL_TEXT_SHOW_MOVE_PATH], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        282, 87, 182, 24, (*GameText)[GENERAL_TEXT_SHOW_HERO_REMINDER], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        282, 119, 182, 24, (*GameText)[GENERAL_TEXT_QUICK_COMBAT], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        282, 151, 182, 24, (*GameText)[GENERAL_TEXT_VIDEO_SUBTITLES], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        282, 183, 182, 24, (*GameText)[GENERAL_TEXT_TOWN_BUILDING_OUTLINES], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        282, 215, 182, 24, (*GameText)[GENERAL_TEXT_SPELL_BOOK_ANIMATION], "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    // Show one icon in each row, at the selected volume.
    //
    // Evidence: DC 130..136 calls send_message directly.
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
            widget::WIDGET_SET_ICON_FRAME, gConfig.QuickCombat);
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
        widget::WIDGET_SET_ICON_FRAME, gConfig.AnimateSpellBook);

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

VA_COMPGEN(0x005b3010, 0x21, SCALAR_DELETING_DTOR, TSystemOptionsWindow)

VA(0x005b3040, 0x6B)
DC_ADDRESS(0x160634, 0x62)
MAC_ADDRESS(0x1ac820, 0xac)
DC_LOC(198, 3)
TSystemOptionsWindow::~TSystemOptionsWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// The first six Help.txt entries describe the command buttons. Setting
// IDs 201..242 follow in order, starting at entry 6.
DC_ADDRESS(0x160698, 0x68)
MAC_ADDRESS(0x1ac8cc, 0x98)
DC_LOC(205, 22)
int TSystemOptionsWindow::convertID2HelpID(int id) const
{
    if (id < 0)
        return -1;
    if (id >= MUSIC_VOLUME_0_ID && id <= ANIMATE_SPELLBOOK_ID)
        return id - 195;

    int helpID;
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

VA(0x005b30b0, 0x8E)
DC_ADDRESS(0x160700, 0x6e)
MAC_ADDRESS(0x1ac964, 0xcc)
DC_LOC(230, 20)
void TSystemOptionsWindow::DoModal()
{
    bPrefsChanged = false;
    heroWindow::DoModal(false);

    if (bPrefsChanged) {
        if (gbRemoteOn
                && gConfig.QuickCombat != quickCombatSave) {
            gpGame->GetLocalPlayer()->quickCombat =
                gConfig.QuickCombat;
            TransmitRemoteData(&CCombatTypeMsg(gConfig.QuickCombat),
                NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        WritePrefs();
    }
}

// The local prefsChanged requests an immediate redraw. bPrefsChanged
// remembers that something changed during the entire dialog.
VA(0x005b3140, 0x61E)
DC_ADDRESS(0x160770, 0x578)
MAC_ADDRESS(0x1aca30, 0x6a4)  // vtable slot 9 + inlined help switch
DC_LOC(260, 398)
int TSystemOptionsWindow::WindowHandler(message& msg)
{
    // Evidence: DC names this unused static. Windows retains its initial -1.
    DATA(0x00688534) static int lastIMHoverID = -1;
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    int i;
    int save;
    bool exitFlag = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
    {
        if (msg.codeX == widget::WIDGET_SELECT ||
            msg.codeX == widget::WIDGET_RIGHT_SELECT)
        {
            int helpID = convertID2HelpID(msg.codeY);
            if (helpID >= 0)
                NormalDialog(gSystemOptionsHelp[helpID].RightClick,
                    NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
            int id = findWidget(msg.mouseX, msg.mouseY);
            if (id >= SHOW_PATH_ID && id <= ANIMATE_SPELLBOOK_ID &&
                button::click_sample)
            {
                button::click_sample->memSample.memVolume = 0x40;
                button::click_sample->memSample.memLooping = 1;
                button::click_sample->memSample.memCindex = 3;
                gpSoundManager->MemorySample(button::click_sample);
            }
            break;
        }
        case widget::WIDGET_DESELECT:
        {
            if (msg.codeY == TMainMenu::LOAD_GAME_ID
                || msg.codeY == TMainMenu::MAIN_MENU_ID
                || msg.codeY == TMainMenu::QUIT_ID)
            {
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_UNSAVED_GAME_COMMAND_CONFIRM],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    exitFlag = true;
            }
            else if (msg.codeY == TMainMenu::SAVE_GAME_ID
                     || msg.codeY == TMainMenu::RESTART_ID
                     || msg.codeY == DIALOG_RETURN_OK)
                exitFlag = true;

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
                        gConfig.BlackoutComputer = FALSE;
                    else
                        gConfig.BlackoutComputer = TRUE;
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
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                            -1, 0);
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

DC_ADDRESS(0x160ce8, 0xa8)
MAC_ADDRESS(0x1ad0d4, 0x12c)
DC_LOC(667, 32)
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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
