#ifndef HOMM3_COMBATRESULTSWINDOW_H
#define HOMM3_COMBATRESULTSWINDOW_H

#include "fixed_ints.h"
#include "window.h"

class hero;
struct message;

class TCombatResultsWindow : public heroWindow {
public:
    TCombatResultsWindow(const hero* attacker, const hero* defender,
        i32 my_side, i32 winning_side, bool is_siege,
        i32 experience);
    virtual ~TCombatResultsWindow();
    virtual i32 Open(i32 newPriority, bool update);
    virtual void Close(bool update);
    using heroWindow::DoModal;
    void DoModal();

    // Every loss icon and count shares the background ID.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        ATTACKER_NAME_ID = 201,
        ATTACKER_PORTRAIT_ID = 202,
        ATTACKER_STATUS_ID = 203,
        DEFENDER_NAME_ID = 204,
        DEFENDER_PORTRAIT_ID = 205,
        DEFENDER_STATUS_ID = 206,
        RESULTS_ID = 207,
        ATTACKER_LOSSES_0_ID = 208,
        ATTACKER_LOSSES_1_ID = 209,
        ATTACKER_LOSSES_2_ID = 210,
        ATTACKER_LOSSES_3_ID = 211,
        ATTACKER_LOSSES_4_ID = 212,
        ATTACKER_LOSSES_5_ID = 213,
        ATTACKER_LOSSES_6_ID = 214,
        DEFENDER_LOSSES_0_ID = 215,
        DEFENDER_LOSSES_1_ID = 216,
        DEFENDER_LOSSES_2_ID = 217,
        DEFENDER_LOSSES_3_ID = 218,
        DEFENDER_LOSSES_4_ID = 219,
        DEFENDER_LOSSES_5_ID = 220,
        DEFENDER_LOSSES_6_ID = 221,
        // HD+: fight the battle again instead of taking its result.
        REPLAY_BATTLE_ID = 222
    };
    enum {
        NWIDGETS = 21,
        WINDOW_WIDTH = 470,
        WINDOW_HEIGHT = 561
    };
};

// The results window chooses the track and DoVictory plays it. The
// order of the filenames in combatMusicFile differs from the movie order.
enum ECombatMusic {
    COMBAT_MUSIC_WIN_BATTLE,
    COMBAT_MUSIC_LOSE_BATTLE,
    COMBAT_MUSIC_DEFEND_CASTLE,
    COMBAT_MUSIC_RETREAT,
    COMBAT_MUSIC_SURRENDER,
    COMBAT_MUSIC_LOSE_CASTLE,
    NUM_COMBAT_MUSIC_TRACKS
};

extern i32 combatMusic;
extern const char* const combatMusicFile[NUM_COMBAT_MUSIC_TRACKS];

#endif
