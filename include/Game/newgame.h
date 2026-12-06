#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign brief's TCampaignBrief::RESTART_ID
// (111) reply and latches the main loop's TMainMenu::RESTART_ID (107) into
// gGameCommand (global.h).

long get_alignment_count(int legal_alignments);
TTownType pick_alignment(int legal_alignments,
                         bool getFirstAvail);

TTownType pick_prev_alignment(int legal_alignments, TTownType type);

TTownType pick_next_alignment(int legal_alignments, TTownType type);

#endif
