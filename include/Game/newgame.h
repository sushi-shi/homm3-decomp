#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// The ninth town needs one more bit in the alignment mask.
long get_alignment_count(int legal_alignments);
TTownType pick_alignment(int legal_alignments, bool getFirstAvail);

TTownType pick_prev_alignment(unsigned legal_alignments, TTownType type);
TTownType pick_next_alignment(unsigned legal_alignments, TTownType type);

#endif
