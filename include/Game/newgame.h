#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "fixed_ints.h"
#include "town.h"

// The ninth town needs one more bit in the alignment mask.
i32 get_alignment_count(i32 legal_alignments);
TTownType pick_alignment(i32 legal_alignments, bool getFirstAvail);

TTownType pick_prev_alignment(u32 legal_alignments, TTownType type);
TTownType pick_next_alignment(u32 legal_alignments, TTownType type);

#endif
