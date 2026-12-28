#ifndef HOMM3_HERODEFS_H
#define HOMM3_HERODEFS_H

#include "sskilltraits.h"

bool InitializeHeroTraitsTable();
bool InitializeHeroClassTraitsTable();
bool InitializeSSkillTraitsTable();
// Take the names of the selected language; keep the numbers.
void RefreshHeroTraitsText();
void RefreshHeroClassTraitsText();
void RefreshSSkillTraitsText();

#endif
