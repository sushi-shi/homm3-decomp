#ifndef HOMM3_SYSTEMOPTIONSWINDOW_H
#define HOMM3_SYSTEMOPTIONSWINDOW_H

#include <utility>
#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "font.h"

class textButton;
class textWidget;

// Buttons return the same game commands as the keyboard shortcuts.
// DoModal tells the other players when Quick Combat changes.
class TSystemOptionsWindow : public CAdvPopup {
public:
    TSystemOptionsWindow();
    virtual ~TSystemOptionsWindow();
    using CAdvPopup::DoModal;
    void DoModal();
    // The HD edition opens the window from the main and new game menus
    // with F5, without the game's commands (UI.MainMenu.ShowSysMenu).
    static void ShowOutsideGame();
    virtual i32 WindowHandler(message& msg);

    bool bPrefsChanged;

    void UpdateSystemOptions(bool bFirstUpdate);

    // The player chose another language in this window.
    bool LanguageChanged() const { return m_languageChanged; }

private:
    i32 quickCombatSave;

    textWidget* label(i32 x, i32 y, i32 width, i32 height, i32 text,
                      const char* fontName, font::TColor color,
                      u32 justify);
    void ShowLanguage();

    std::vector<std::pair<textWidget*, i32> > m_labels;
    textButton* m_languageButton;
    // The adventure window's help text on its status line when this window
    // opened, or -1.
    i32 m_adventureHelp;
    bool m_languageChanged;

public:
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
        ANIMATE_SPELLBOOK_ID = 242,
        LANGUAGE_ID = 243,
        PREVIOUS_LANGUAGE_ID = 244,
        NEXT_LANGUAGE_ID = 245
    };

    enum { NWIDGETS = 44 };

    // Hero speeds run from walk (1) to jump (4). Computer speeds run
    // from canter (2) to hidden movement (5).
    enum EWalkSpeedSettings {
        HERO_SPEED_BASE_ID = HERO_SPEED_WALK_ID - 1,
        AI_SPEED_BASE_ID = AI_SPEED_CANTER_ID - 2,
        HERO_SPEED_WALK = HERO_SPEED_WALK_ID - HERO_SPEED_BASE_ID,
        HERO_SPEED_CANTER = HERO_SPEED_CANTER_ID - HERO_SPEED_BASE_ID,
        HERO_SPEED_GALLOP = HERO_SPEED_GALLOP_ID - HERO_SPEED_BASE_ID,
        HERO_SPEED_JUMP = HERO_SPEED_JUMP_ID - HERO_SPEED_BASE_ID,
        AI_SPEED_BLACKOUT_VALUE = AI_SPEED_NONE_ID - AI_SPEED_BASE_ID
    };

private:
    i32 convertID2HelpID(i32 id) const;
};

extern THelpText gSystemOptionsHelp[48];

// Rows of gSystemOptionsHelp for the buttons that leave the game, also
// used by the HD edition's combat options.
enum ESystemOptionsHelpRow {
    SYSTEM_HELP_MAIN_MENU = 0,
    SYSTEM_HELP_LOAD_GAME = 1,
    SYSTEM_HELP_RESTART = 3
};

// In the HD edition F5 or a release of the middle button in the main and
// new game menus opens System Options for the preferences
// (TSystemOptionsWindow::ShowOutsideGame); the menu then handles the
// message as before.
void OpenHDSystemOptions(const message& msg);

#endif
