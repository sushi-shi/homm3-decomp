#ifndef HOMM3_SYSTEMOPTIONSWINDOW_H
#define HOMM3_SYSTEMOPTIONSWINDOW_H

#include "advmgr_popup.h"

// Retail's DoModal/handler use a byte at +0x60 and a dword at +0x64 after
// the byte-proven 0x60 CAdvPopup base. Dreamcast CodeView names both members;
// retail DoModal independently proves their preference/Quick Combat roles.
// The dialogReturn command band the window's buttons post (codeY) and
// advManager::DoSystemOptions dispatches; processKeyPress latches the same
// values into gGameCommand (0x6976d8) for its N, L and Escape keys. They
// are Dreamcast CodeView's TMainMenu::EGameCommandIDs (NEW_GAME_ID 101 ..
// MAIN_MENU_ID 108), the main loop's command domain: kb.cpp's dispatch
// switches on gGameCommand with those names. This enum is a copy of that
// domain, kept under its own names because its consumers (processKeyPress,
// processDeSelect, doSystemOptions) are below their MAX, which blocks the
// qualified TMainMenu:: spelling for now. 106 saves in place; 107 runs the
// restart confirm (general text 68, GENERAL_TEXT_RESTART_GAME_PROMPT)
// first. The tree used to call 107 SYSOPT_QUIT: our naming error, not the
// original game's (Dreamcast's QUIT_ID is 105).
enum ESystemOptionsCommand {
    SYSOPT_NEW_GAME = 101,
    SYSOPT_LOAD_GAME = 102,
    SYSOPT_HIGH_SCORE = 103,
    SYSOPT_CREDITS = 104,
    SYSOPT_QUIT = 105,
    SYSOPT_SAVE_GAME = 106,
    SYSOPT_RESTART = 107,
    SYSOPT_MAIN_MENU = 108,
    // 111 is TCampaignBrief::RESTART_ID (Dreamcast CodeView): the campaign
    // brief that game::showScenInfo shows replies with it, and both
    // advManager::ProcessKeyPress (after showScenInfo) and ProcessDeSelect
    // (after the adventure options' View Scenario) answer it with the
    // restart confirm, latching SYSOPT_RESTART on accept.
    SYSOPT_CAMPAIGN_BRIEF_RESTART = 111
};

// Existing declarations follow the recorded class order (DC type 0x1e87).
class TSystemOptionsWindow : public CAdvPopup {
public:
    TSystemOptionsWindow();
    virtual ~TSystemOptionsWindow();
    void doModal();
    virtual int windowHandler(message& msg);

    unsigned char m_prefsChanged;   // +0x60

    void updateSystemOptions(bool firstUpdate);

private:
    int m_quickCombatSave;           // +0x64

public:
    // Dreamcast EOtherWidgetIDs, verbatim; retail's handler independently
    // proves every range and preference mapping.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        MUSIC_VOLUME_0_ID = 201,
        MUSIC_VOLUME_1_ID = 202,
        MUSIC_VOLUME_2_ID = 203,
        MUSIC_VOLUME_3_ID = 204,
        MUSIC_VOLUME_4_ID = 205,
        MUSIC_VOLUME_5_ID = 206,
        MUSIC_VOLUME_6_ID = 207,
        MUSIC_VOLUME_7_ID = 208,
        MUSIC_VOLUME_8_ID = 209,
        MUSIC_VOLUME_9_ID = 210,
        EFFECTS_VOLUME_0_ID = 211,
        EFFECTS_VOLUME_1_ID = 212,
        EFFECTS_VOLUME_2_ID = 213,
        EFFECTS_VOLUME_3_ID = 214,
        EFFECTS_VOLUME_4_ID = 215,
        EFFECTS_VOLUME_5_ID = 216,
        EFFECTS_VOLUME_6_ID = 217,
        EFFECTS_VOLUME_7_ID = 218,
        EFFECTS_VOLUME_8_ID = 219,
        EFFECTS_VOLUME_9_ID = 220,
        MUSIC_TYPE_NONE_ID = 221,
        MUSIC_TYPE_CD_ID = 222,
        MUSIC_TYPE_MIDI_ID = 223,
        HERO_SPEED_WALK_ID = 224,
        HERO_SPEED_CANTER_ID = 225,
        HERO_SPEED_GALLOP_ID = 226,
        HERO_SPEED_JUMP_ID = 227,
        AI_SPEED_CANTER_ID = 228,
        AI_SPEED_GALLOP_ID = 229,
        AI_SPEED_JUMP_ID = 230,
        AI_SPEED_NONE_ID = 231,
        AI_SPEED_BLACKOUT_VALUE =
            AI_SPEED_NONE_ID - (AI_SPEED_CANTER_ID - 2),
        WINDOW_SCROLL_SLOW = 232,
        WINDOW_SCROLL_MEDIUM = 233,
        WINDOW_SCROLL_FAST = 234,
        SHOW_PATH_ID = 235,
        MOVE_REMINDER_ID = 236,
        QUICK_COMBAT_ID = 237,
        VIDEO_SUBTITLES_ID = 238,
        VIDEO_QUALITY_LOW = 239,
        VIDEO_QUALITY_HIGH = 240,
        TOWN_OUTLINES_ID = 241,
        ANIMATE_SPELLBOOK_ID = 242
    };

    enum { NWIDGETS = 44 };

    // The configuration's walk-speed ordinals are offsets from these bases:
    // walk 1 .. jump 4 for heroes and canter 2 .. none 5 for the computer.
    // Names invented; the handler and constructor are the only consumers.
    enum EWalkSpeedBases {
        HERO_SPEED_BASE_ID = HERO_SPEED_WALK_ID - 1,
        AI_SPEED_BASE_ID = AI_SPEED_CANTER_ID - 2
    };

private:
    int convertID2HelpID(int id) const;
};
SIZE(TSystemOptionsWindow, 0x68);

extern THelpText g_systemOptionsHelp[48];

#endif  /* HOMM3_SYSTEMOPTIONSWINDOW_H */
