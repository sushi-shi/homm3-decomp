#ifndef HOMM3_TOWNMGR_GLOBALS_H
#define HOMM3_TOWNMGR_GLOBALS_H

// This narrow owner interface keeps consumers from importing townmgr.h's UI
// closure merely to name one byte.
extern bool townCheat;

// The thieves'-guild ranking pair is also consumed by game.cpp's special
// rumor builder.
void GetCategoryStats(int whichCat, long* value, signed char* index);
void SortStats(long* value, signed char* index);

#endif
