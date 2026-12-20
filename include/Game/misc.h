#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "includes.h"

#include <string>
#include <vector>

int SafeRandom(int min, int max);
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

int SetupCDDrive();

// SetupCDDrive checks the disc and the installation directory. The
// startup code still handles an unavailable drive, although this check
// never returns 1. EarlySetup distinguishes the two older editions by
// their movies and sets 5 or 6 for the menu warning.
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
