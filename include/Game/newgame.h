#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// The ninth town needs one more bit in the alignment mask.
//
// Evidence: Dreamcast uses a byte. Chinese SoD jumps support int
// for the count and random pick (0x5c50e0 and 0x5c5150), and unsigned
// int for the cycling functions (0x67d010 and 0x67d060).
long get_alignment_count(int legal_alignments);
TTownType pick_alignment(int legal_alignments, bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pick_prev_alignment(unsigned legal_alignments, TTownType type);
TTownType pick_next_alignment(unsigned legal_alignments, TTownType type);

#endif  /* HOMM3_NEWGAME_H */
