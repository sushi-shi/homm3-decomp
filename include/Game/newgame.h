#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign brief's TCampaignBrief::RESTART_ID
// (111) reply and latches the main loop's TMainMenu::RESTART_ID (107) into
// gGameCommand (global.h).

// Dreamcast passes legalAlignments as unsigned char (?get_alignment_count@@YAJE@Z,
// ?pick_alignment@@YA?AW4TTownType@@E_N@Z and both pick_*_alignment). With
// that type get_alignment_count falls to 88.57%, pick_alignment to 85.87% and
// OnWidgetDeselect to 98.57%: Complete passes an int.
long get_alignment_count(int legal_alignments);
TTownType pick_alignment(int legal_alignments,
                         bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pick_prev_alignment(unsigned legal_alignments, TTownType type);

TTownType pick_next_alignment(unsigned legal_alignments, TTownType type);

#endif  /* HOMM3_NEWGAME_H */
