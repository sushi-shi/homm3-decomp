#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "fixed_ints.h"
#include "includes.h"

#include <string>
#include <vector>

i32 SafeRandom(i32 min, i32 max);
i32 DisplayRandom(i32 min, i32 max);
i32 Random(i32 min, i32 max);
void SRand(i32 iSeed);
i32 SRandom(i32 iLower, i32 iUpper);
void CheckConfigFile();
void SetGameDefaults();
void SetDefaultCombatOptions();
void ReadPrefs();
void WritePrefsToRegistry();
void WritePrefs();
std::string format_string(const char* format, ...);
u32 get_available_disk_space();

// Installed games use the archives in DATA. The CD build also searches
// removable media for the original movie and sound archives.
#ifndef HOMM3_CHECK_GAME_DISC
#define HOMM3_CHECK_GAME_DISC 0
#endif

i32 SetupCDDrive();

// Both builds check the installation directory. Only CD_ROM_READY asks
// EarlySetup to identify the disc edition by its movies. The installed
// build returns CD_ROM_NOT_REQUIRED on success, as in GOG Complete.
enum ECDRomSetupResult {
    CD_ROM_READY = 0,
    CD_ROM_DRIVE_UNAVAILABLE = 1,
    CD_ROM_DISC_MISSING = 2,
    CD_ROM_GAME_DIRECTORY_MISSING = 3,
    CD_ROM_DATA_FILES_MISSING = 4,
    CD_ROM_RESTORATION_OF_ERATHIA_DISC = 5,
    CD_ROM_ARMAGEDDONS_BLADE_DISC = 6,
    CD_ROM_NOT_REQUIRED = 7
};

// The registry stores both paths. The current directory buffer has
// room for one more byte.
extern char gcRegAppPath[351];
extern char gcRegCDRomPath[350];
extern i32 giShowIntro;

i32 FileSize(char* filename);

#endif
