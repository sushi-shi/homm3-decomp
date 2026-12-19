#ifndef HOMM3_MISC_H
#define HOMM3_MISC_H

#include "includes.h"

#include <string>
#include <vector>

int SafeRandom(int min, int max);   // 0x50b1d0
int Random(int min, int max);       // 0x50b230
void SRand(int iSeed);              // 0x50c5f0
int SRandom(int iLower, int iUpper);
void CheckConfigFile();             // 0x50b260
void SetGameDefaults();             // 0x50b4d0
void SetDefaultCombatOptions();     // 0x50b700
void ReadPrefs();                   // 0x50b750
void WritePrefsToRegistry();        // 0x50be10
void WritePrefs();                  // 0x50c1b0
std::string format_string(const char* format, ...);  // 0x50c600
unsigned long get_available_disk_space();            // 0x50c7a0

int SetupCDDrive();                 // 0x50c1c0

// SetupCDDrive checks the disc and the installation directory. The
// startup code still handles an unavailable drive, although this
// check never returns 1. EarlySetup distinguishes the two older
// editions by their movies and sets 5 or 6 for the menu warning.
// The GOG release skips the disc check and returns 7.
//
// Evidence: The original SetupCDDrive at 0x50c1c0 returns 0, 2, 3 or 4.
// The result names are inferred from the callers and the Heroes II
// iCDRomErr values.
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
extern char gcRegAppPath[351];       // .bss 0x6985c4
extern char gcRegCDRomPath[350];     // .bss 0x698838
extern int giShowIntro;              // .bss 0x6993c0, kb.cpp's

long FileSize(char* filename);

#endif  /* HOMM3_MISC_H */
