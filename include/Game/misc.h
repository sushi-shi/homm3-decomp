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
void WritePrefsToRegistry();
void WritePrefs();
std::string format_string(const char* format, ...);
unsigned long get_available_disk_space();

// SetupCDDrive's result, as the startup code keeps it. The original body
// LINK wrote returns
// it never returns 1, which SetupCDRom still handles (the CD-ROM
// unavailable notice). EarlySetup then turns 0 into 5 or 6 when the disc's
// video archive lacks the Shadow of Death movie: 6 when it holds the
// Armageddon's Blade movie, 5 otherwise, and the main menu names that
// edition in its wrong-disc notice. 7: the GOG image's post-link patch.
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

// Registry-path state owned by misc.cpp.
extern char gcRegAppPath[351];
extern char gcRegCDRomPath[350];
extern int giShowIntro;

long FileSize(char* filename);

// --- std ---

int SRandom(int iLower, int iUpper);

#endif
