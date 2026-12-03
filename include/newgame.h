#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign brief's 111 reply
// (TCampaignBrief::RESTART_ID) and latches the main loop's restart command
// (TMainMenu::RESTART_ID, 107) into gGameCommand (global.h). The tree used
// to call these EXIT and QUIT: our naming error. A copy of those two
// domains, kept while ShowScenInfo is below its MAX.
enum ENewGameDialogCommand {
    NEWGAME_CAMPAIGN_BRIEF_RESTART = 111,
    NEWGAME_COMMAND_RESTART = 107
};

long get_alignment_count(int legalAlignments);
TTownType pick_alignment(int legalAlignments,
                         bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pick_prev_alignment(int legalAlignments, TTownType type);

TTownType pick_next_alignment(int legalAlignments, TTownType type);

#endif  /* HOMM3_NEWGAME_H */
