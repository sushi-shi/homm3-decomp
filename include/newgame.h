#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign brief's TCampaignBrief::RESTART_ID
// (111) reply and latches the main loop's TMainMenu::RESTART_ID (107) into
// gGameCommand (global.h).

long get_alignment_count(int legalAlignments);
TTownType pick_alignment(int legalAlignments,
                         bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pick_prev_alignment(int legalAlignments, TTownType type);

TTownType pick_next_alignment(int legalAlignments, TTownType type);

#endif  /* HOMM3_NEWGAME_H */
