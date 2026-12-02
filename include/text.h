#ifndef HOMM3_TEXT_H
#define HOMM3_TEXT_H

#include "window.h"

// Shared text storage filled by the resource loaders in text.cpp.

// Named rows from Credits.txt consumed by initializeCreditsText.
enum ECreditsTextIndex {
    CREDITS_TEXT_STAFF = 1,
    CREDITS_TEXT_LEGAL = 2
};

extern const char* g_abbSecondarySkillLevels[3];
extern const char* g_statNames[4];
// The fort page's lines: 0..5 one per cost column (the six hotspot bands
// 0x39..0x68 divide by eight onto them), 6 the format the exit button
// prints the fort's own name with.
extern const char* g_castleInfo[7];
// The town screen's command and rollover lines (0x6a5d84..0x6a5e0c); every
// reader is in townmgr.cpp. Slot roles from their readers: 0 the divide
// button's "divide this stack" format, 3 its line with nothing selected and
// 8 the garrison cancel button (garrison dialog); 1 and 5 SetArmyCommand's
// nothing-changed refusals and 2 its own-owner divide format; 4 the
// one-name "this hero" format, 6 the one-name "move here" format, 7 the
// two-name exchange format and 9 the plain refusal line (SetHeroCommand);
// 11 the "nothing here" line and 12/32/33/34 select_army's formats (garrison
// or visiting strip, slot or owner cell; 32 is also the visiting-portrait
// line); 14..29 SetCommandAndText's building rollovers (14 the five mage-guild
// levels, 16 building 5, 17 buildings 6/20, 18 building 9, 19 building 16,
// 20/22/23/24 buildings 10..13, 26 building 14, 27 building 15, 28
// building 7, 29 building 8; 21 the dwelling format the creature arms
// sprintf a plural name into; 25 widget 50's line); 30 DoPortalOfSummoning's
// "nothing left to summon" line; 31 DoBlacksmith's "you bought it" format.
extern const char* g_townCommand[35];
extern char* g_highScoreCampaignDefault[11][4];
extern const char* g_neutralBuildingNames[19];
extern const char* g_heroBio[163];
extern const char* g_secondarySkillLevels[3];
extern const char* g_quickViewText[232];
extern char* g_highScoreStandardDefault[11][4];
extern const char* g_heroScreen[33];
extern const char* g_overviewText[16];
// adventuremapwindow.obj's rollover/right-click rows: Dreamcast supplies the
// name and THelpText row type; overview and town-screen readers of both
// columns fix the 0x6a56e0 base.
extern THelpText g_adventureWindowHelp[27];
extern THelpText g_combatWindowHelp[11];
extern THelpText g_recruitHelp[3];
extern THelpText g_adventureOptionsHelp[7];
extern THelpText g_viewArmyHelp[15];
// The tavern page's eight lines, DC public `?cTavernInfo@@3PAPBDA`; the
// tavern's SetRolloverText is the only reader. Slots: 0 not enough gold, 1
// the eight-hero cap (takes the cap as a vararg), 2 the town square is
// occupied, 3 the selected recruit's name and class, 4 a portrait's name,
// 5 the thieves' guild button, 6 the rumour panel, 7 cancel.
extern const char* g_tavernInfo[8];
// The four primary-stat descriptions (0x6a7540); Dreamcast supplies the
// name and type, and hero.obj's four indexed readers fix the address.
extern const char* g_statDesc[4];
extern const char* g_weekNames[15];
extern const char* g_monthNames[10];
extern THelpText g_campaignBriefHelp[62];
extern THelpText g_singleSelectionHelp[245];
extern THelpText g_multiSelectionHelp[25];
extern THelpText g_mpHelp[8];
extern THelpText g_mainMenuHelp[5];
extern THelpText g_newGameHelp[5];
extern THelpText g_spellbookHelp[11];
extern THelpText g_giveResourceWindowHelp[5];
extern THelpText g_resourceWindowHelp[6];
extern THelpText g_sellArtifactWindowHelp[5];
extern THelpText g_buyArtifactWindowHelp[5];
extern THelpText g_sellCreatureWindowHelp[5];
extern THelpText g_universityWindowHelp[4];
extern const char* g_luckInfo[25];
extern const char* g_moraleInfo[42];
extern const char* g_ownedByColor[8];
extern const char* g_armySizeNames[9][3];
extern const char* g_directions[9];
extern const char* g_rumourTerrainDescriptions[10];
extern const char* g_constWiseTreePriceText[3];
extern const char* g_personality[4];
extern const char* g_newTurn[8];
extern const char* g_townNames[9][16];

// Other Arraytxt.txt and building-text destinations shared with their readers.
extern const char* g_agrText[3];
extern const char* g_difficulty[5];
extern const char* g_handiText[3];
extern const char* g_humanCpu[3];
extern const char* g_newLoadSaveText[3];
extern const char* g_colors[8];
// The resource pile (0x4a4be0) strcpy's a resource's own name out of this
// table and lower-cases its first letter before formatting the pickup line.
extern const char* g_resourceNames[8];
extern const char* g_buildingInfoSpecial[10][11];
extern const char* g_buildingInfoNeutral[28];
extern const char* g_dwellingNames[10][14];
extern const char* g_dwellingInfo[10][14];

// DC public gSpecialBuildingNames has eleven text columns per row. Retail
// InitializeSpecialBuildingText writes 110 pointers at 0x6a53d4 from
// bldgspec.txt, proving ten rows; market entry points consume the
// faction-specific building-name column when no visiting hero is present.
extern const char* g_specialBuildingNames[10][11];

// DC gTownTypeNames; retail InitializeArrayText fills ten entries at
// 0x6a74f0. The faction-name subtable starts at element one (0x6a74f4).
extern const char* g_townTypeNames[10];

unsigned char initializeGeneralText();               // 0x5b90f0
unsigned char initializeCustomCampaignText();        // 0x5b9110
unsigned char initializeMineEventText();             // 0x5b9150
unsigned char initializeCampaignRegionNames();       // 0x5b9180
unsigned char initializeHighScoreDefaults();         // 0x5b91d0
unsigned char initializeTerrainNames();              // 0x5b92a0
unsigned char initializeAdvObjNames();               // 0x5b92d0
unsigned char initializeResourceNames();             // 0x5b9310
unsigned char initializeMineNames();                 // 0x5b9340
unsigned char initializePlayerColors();              // 0x5b9370
unsigned char initializePrimaryStatNames();          // 0x5b93c0
unsigned char initializeSecondarySkillLevelNames();  // 0x5b93f0
unsigned char initializeNeutralBuildingText();       // 0x5b9450
unsigned char initializeSpecialBuildingText();       // 0x5b94e0
unsigned char initializeDwellingText();              // 0x5b9570
unsigned char initializeTownNameText();              // 0x5b9600
unsigned char initializeHeroBioText();               // 0x5b9680
unsigned char initializeCastleText();                // 0x5b96c0
unsigned char initializeTavernText();                // 0x5b96f0
unsigned char initializeHallText();                  // 0x5b9720
unsigned char initializeTownText();                  // 0x5b9750
unsigned char initializeOverviewText();              // 0x5b9790
unsigned char initializeHeroText();                  // 0x5b97c0
unsigned char initializeCampaignDialogText();        // 0x5b9800
unsigned char initializeCreditsText();               // 0x5b9840
// Complete-only: tentcolr.txt, the border-guard tent colour names.
unsigned char initializeTentColorText();             // 0x5b9880
unsigned char initializeHelpText();                  // 0x5b98b0
unsigned char initializeArrayText();                 // 0x5b9cc0

#endif  /* HOMM3_TEXT_H */
