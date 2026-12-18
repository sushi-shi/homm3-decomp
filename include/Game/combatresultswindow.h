#ifndef HOMM3_COMBATRESULTSWINDOW_H
#define HOMM3_COMBATRESULTSWINDOW_H

#include "window.h"

class hero;
struct message;

// Retail's constructor initializes heroWindow directly, installs vtable
// 0x63d46c, and adds no derived storage. The nine slots reproduce the
// heroWindow roster, with this class overriding dtor/Open/Close only.
class TCombatResultsWindow : public heroWindow {
public:
    TCombatResultsWindow(const hero* attacker, const hero* defender,
        int my_side, int winning_side, bool is_siege,
        int experience);
    virtual ~TCombatResultsWindow();
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);
    void DoModal();

    // Dreamcast TCombatResultsWindow::EOtherWidgetIDs.

    // Retail reaches only 200..207 and confirms BACKGROUND_ID..RESULTS_ID one for one - the
    // CPResult background, the attacker/defender name texts (201/204), the
    // TwCrPort portrait pair (202/205), the two status texts (203/206) and
    // the results text (207) are pushed with exactly those ids. The
    // fourteen ATTACKER_LOSSES_*/DEFENDER_LOSSES_* rows are NOT: every
    // per-creature loss icon and count text the loss loop emits carries
    // BACKGROUND_ID, because Complete builds them from a data-driven
    // aggregation loop rather than from fourteen fixed slots. The 208..221
    // half of this roster is Dreamcast-only and does not name a retail widget.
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
        DEFENDER_LOSSES_6_ID = 221
    };
    // Dreamcast CodeView 22136 keeps this count separate from the
    // widget IDs in 22134.
    enum { NWIDGETS = 21 };
};
SIZE(TCombatResultsWindow, 0x4c);

// Retail .bss 0x695014, defined in combatresultswindow.cpp: the constructor
// writes it eight times, always paired with the video id it hands VideoOpen,
// and the only other site in the image that touches it is command.obj's
// DoVictory (0x477470), which reads it.
extern int combatMusic;
// Retail .data 0x6701a8, the six MP3 names the index above selects,
// READ FROM THE IMAGE in order: "win battle", "losecombat",
// "defend castle", "retreat battle", "surrender battle", "losecastle" -
// which is exactly the 0..5 domain this file's own body assigns. The
// only proven reader is command.obj's DoVictory (0x477470), which loads
// `[4*combatMusic + 0x6701a8]` straight into
// soundManager::StartMP3; declared here beside its index rather than in
// command.h because the two are one datum. Defined in
// combatresultswindow.cpp.
extern const char* combatMusicFile[6];

#endif  /* HOMM3_COMBATRESULTSWINDOW_H */
