#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "fixed_ints.h"
#include "includes.h"

#include "Platform/Utf8.h"
#include <vector>

i32 SafeRandom(i32 min, i32 max);
i32 Random(i32 min, i32 max);
void SRand(i32 iSeed);
i32 SRandom(i32 iLower, i32 iUpper);
void CheckConfigFile();
void SetGameDefaults();
void SetDefaultCombatOptions();
void ReadPrefs();
void WritePrefsToRegistry();
void WritePrefs();
u32 get_available_disk_space();

extern i32 giShowIntro;

i32 FileSize(utf8::View filename);

#endif
