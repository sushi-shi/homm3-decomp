#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "fixed_ints.h"
#include "includes.h"
#include "Platform/Settings.h"

#include <string>
#include <vector>

// On ERA, what only this machine shows (DisplayRandom), combat AI choices
// and track selection have their own sequences. The ordinary game uses its
// usual random calls.
i32 CombatChoiceRandom(i32 low, i32 high);
i32 CombatTrackRandom(i32 low, i32 high);
void SeedBattleRandom(i32 seed);
i32 GameRand();
void GameSrand(u32 seed);
i32 SafeRandom(i32 min, i32 max);
i32 DisplayRandom(i32 min, i32 max);
i32 Random(i32 min, i32 max);
void SRand(i32 iSeed);
i32 lastSeed();                     // what SRand got the last time
i32 SRandom(i32 iLower, i32 iUpper);
void CheckConfigFile();
void SetGameDefaults();
void SetDefaultCombatOptions();
void ReadPrefs();
void WritePrefsToRegistry();
void WritePrefs();
// The registry key of the preferences, for the settings that the mods add.
bool openPreferences(platform::Settings* key, bool create = false);
std::string format_string(const char* format, ...);
u32 get_available_disk_space();

// The game directory and DATA\H3BITMAP.LOD must be there. EarlySetup looks
// for them, and oldmain reports what is missing once the window is open.
enum EInstallation {
    INSTALLATION_FOUND,
    INSTALLATION_DIRECTORY_MISSING,
    INSTALLATION_DATA_MISSING
};
EInstallation FindInstallation();

// The settings keep 350 bytes of the game directory. The current directory
// buffer has room for one more byte.
extern char gcRegAppPath[351];
extern i32 giShowIntro;

i32 FileSize(char* filename);

#endif
