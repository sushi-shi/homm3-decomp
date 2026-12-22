#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "includes.h"

#include <string>
#include <vector>

int SafeRandom(int min, int max);
int DisplayRandom(int min, int max);
int Random(int min, int max);
void SRand(int iSeed);
int SRandom(int iLower, int iUpper);
void CheckConfigFile();
void SetGameDefaults();
void SetDefaultCombatOptions();
void ReadPrefs();
void WritePrefsToRegistry();
void WritePrefs();
std::string format_string(const char* format, ...);
unsigned long get_available_disk_space();

// Installed games use the archives in DATA. The CD build also searches
// removable media for the original movie and sound archives.
#ifndef HOMM3_CHECK_GAME_DISC
#define HOMM3_CHECK_GAME_DISC 0
#endif

int SetupCDDrive();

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
extern int giShowIntro;

long FileSize(char* filename);

#endif
