#ifndef HOMM3_TEXT_H
#define HOMM3_TEXT_H

#include "playercount.h"
#include "primaryskill.h"
#include "town_type.h"
#include "window.h"

// Shared text storage filled by the resource loaders in text.cpp.

// Named rows from Credits.txt consumed by InitializeCreditsText.
enum ECreditsTextIndex {
    CREDITS_TEXT_STAFF = 1,
    CREDITS_TEXT_LEGAL = 2
};

extern const char* gAbbSecondarySkillLevels[3];
extern const char* gStatNames[kNumPrimarySkills];
// The fort page's lines: 0..5 one per cost column (the six hotspot bands
// 0x39..0x68 divide by eight onto them), 6 the format the exit button
// prints the fort's own name with.
extern const char* cCastleInfo[7];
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
extern const char* cTownCommand[35];
extern char* gHighScoreCampaignDefault[11][4];
extern const char* gNeutralBuildingNames[19];
extern const char* gHeroBio[163];
extern const char* gSecondarySkillLevels[3];
extern const char* gQuickViewText[232];
extern char* gHighScoreStandardDefault[11][4];
extern const char* cHeroScreen[33];
extern const char* cOverviewText[16];
// adventuremapwindow.obj's rollover/right-click rows: Dreamcast supplies the
// name and THelpText row type; overview and town-screen readers of both
// columns fix the 0x6a56e0 base.
extern THelpText gAdventureWindowHelp[27];
extern THelpText gCombatWindowHelp[11];
extern THelpText gRecruitHelp[3];
extern THelpText gAdventureOptionsHelp[7];
extern THelpText gViewArmyHelp[15];
// The tavern page's eight lines, DC public `?cTavernInfo@@3PAPBDA`; the
// tavern's SetRolloverText is the only reader. Slots: 0 not enough gold, 1
// the eight-hero cap (takes the cap as a vararg), 2 the town square is
// occupied, 3 the selected recruit's name and class, 4 a portrait's name,
// 5 the thieves' guild button, 6 the rumour panel, 7 cancel.
extern const char* cTavernInfo[8];
// The four primary-stat descriptions (0x6a7540); Dreamcast supplies the
// name and type, and hero.obj's four indexed readers fix the address.
extern const char* gStatDesc[kNumPrimarySkills];
extern const char* gWeekNames[15];
extern const char* gMonthNames[10];
extern THelpText gCampaignBriefHelp[62];
extern THelpText gSingleSelectionHelp[245];
extern THelpText gMultiSelectionHelp[25];
extern THelpText gMPHelp[8];
extern THelpText gMainMenuHelp[5];
extern THelpText gNewGameHelp[5];
extern THelpText gSpellbookHelp[11];
extern THelpText gGiveResourceWindowHelp[5];
extern THelpText gResourceWindowHelp[6];
extern THelpText gSellArtifactWindowHelp[5];
extern THelpText gBuyArtifactWindowHelp[5];
extern THelpText gSellCreatureWindowHelp[5];
extern THelpText gUniversityWindowHelp[4];
extern const char* cLuckInfo[25];
extern const char* cMoraleInfo[42];
extern const char* gOwnedByColor[kNumPlayers];
extern const char* gArmySizeNames[9][3];
extern const char* cDirections[9];
extern const char* cRumourTerrainDescriptions[10];
extern const char* const_wise_tree_price_text[3];
extern const char* cPersonality[4];
extern const char* cNewTurn[8];
extern const char* gTownNames[kNumTownTypes][16];

// Other Arraytxt.txt and building-text destinations shared with their readers.
extern const char* AGRText[3];
extern const char* cDifficulty[5];
extern const char* HandiText[3];
extern const char* HumanCPU[3];
extern const char* NewLoadSaveText[3];
extern const char* gColors[kNumPlayers];
// The resource pile (0x4a4be0) strcpy's a resource's own name out of this
// table and lower-cases its first letter before formatting the pickup line.
extern const char* gResourceNames[8];
extern const char* gBuildingInfoSpecial[10][11];
extern const char* cBuildingInfoNeutral[28];
extern const char* gDwellingNames[10][14];
extern const char* gDwellingInfo[10][14];

// DC public gSpecialBuildingNames has eleven text columns per row. Retail
// InitializeSpecialBuildingText writes 110 pointers at 0x6a53d4 from
// bldgspec.txt, proving ten rows; market entry points consume the
// faction-specific building-name column when no visiting hero is present.
extern const char* gSpecialBuildingNames[10][11];

// DC gTownTypeNames; retail InitializeArrayText fills ten entries at
// 0x6a74f0. The faction-name subtable starts at element one (0x6a74f4).
extern const char* gTownTypeNames[10];

unsigned char InitializeGeneralText();               // 0x5b90f0
unsigned char InitializeCustomCampaignText();        // 0x5b9110
unsigned char InitializeMineEventText();             // 0x5b9150
unsigned char InitializeCampaignRegionNames();       // 0x5b9180
unsigned char InitializeHighScoreDefaults();         // 0x5b91d0
unsigned char InitializeTerrainNames();              // 0x5b92a0
unsigned char InitializeAdvObjNames();               // 0x5b92d0
unsigned char InitializeResourceNames();             // 0x5b9310
unsigned char InitializeMineNames();                 // 0x5b9340
unsigned char InitializePlayerColors();              // 0x5b9370
unsigned char InitializePrimaryStatNames();          // 0x5b93c0
unsigned char InitializeSecondarySkillLevelNames();  // 0x5b93f0
unsigned char InitializeNeutralBuildingText();       // 0x5b9450
unsigned char InitializeSpecialBuildingText();       // 0x5b94e0
unsigned char InitializeDwellingText();              // 0x5b9570
unsigned char InitializeTownNameText();              // 0x5b9600
unsigned char InitializeHeroBioText();               // 0x5b9680
unsigned char InitializeCastleText();                // 0x5b96c0
unsigned char InitializeTavernText();                // 0x5b96f0
unsigned char InitializeHallText();                  // 0x5b9720
unsigned char InitializeTownText();                  // 0x5b9750
unsigned char InitializeOverviewText();              // 0x5b9790
unsigned char InitializeHeroText();                  // 0x5b97c0
unsigned char InitializeCampaignDialogText();        // 0x5b9800
unsigned char InitializeCreditsText();               // 0x5b9840
// Complete-only: tentcolr.txt, the border-guard tent colour names.
unsigned char initializeTentColorText();             // 0x5b9880
unsigned char InitializeHelpText();                  // 0x5b98b0
unsigned char InitializeArrayText();                 // 0x5b9cc0

#endif  /* HOMM3_TEXT_H */
