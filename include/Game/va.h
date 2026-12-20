// va.h - intentionally empty.
//
// The decomp branch keeps its address annotations here. Visual C++ 6.0
// numbers every header it opens, and the numbers steer its register
// allocation: without this header two functions (TCampaignBrief's
// constructor, Victor's victorClearBits) compile differently from the
// original game, so every file that included it still does.
#ifndef HOMM3_VA_H
#define HOMM3_VA_H
#endif
