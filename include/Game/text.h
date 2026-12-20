#ifndef HOMM3_TEXT_H
#define HOMM3_TEXT_H

#include "playercount.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "town_type.h"
#include "window.h"

// Shared text storage filled by the resource loaders in text.cpp.

// BLDGNEUT.TXT appends one Blacksmith description per town after the
// common names. BLDGSPEC.TXT ends each faction's rows with its silo.
#define NEUTRAL_BUILDING_NAME_COUNT 19
#define SPECIAL_BUILDING_TEXT_ROWS 11
#define SILO_TEXT_ROW (SPECIAL_BUILDING_TEXT_ROWS - 1)

extern const char* gAbbSecondarySkillLevels[kNumMasteries];
extern const char* gStatNames[kNumPrimarySkills];
// Six fort cost columns and a format for the exit button.
extern const char* cCastleInfo[7];
// Town mouseover messages. The first 13 cover troop and hero selection,
// 14..29 describe buildings, 30 and 31 report purchases or availability,
// and 32..34 distinguish the visiting and garrison strips.
extern const char* cTownCommand[36];
extern char* gHighScoreCampaignDefault[][4];
extern const char* gNeutralBuildingNames[NEUTRAL_BUILDING_NAME_COUNT];
extern const char* gHeroBio[163];
extern const char* gSecondarySkillLevels[kNumMasteries];
extern const char* gQuickViewText[232];
extern char* gHighScoreStandardDefault[][4];
extern const char* cHeroScreen[33];
extern const char* cOverviewText[16];
// Help rows pair rollover text with a right-click explanation.
extern THelpText gAdventureWindowHelp[];
extern THelpText gCombatWindowHelp[11];
extern THelpText gRecruitHelp[3];
extern THelpText gAdventureOptionsHelp[7];
extern THelpText gViewArmyHelp[15];
// The first three entries explain why recruiting is unavailable. The others
// describe the recruit, portraits, thieves' guild, rumors and cancel button.
extern const char* cTavernInfo[8];
extern const char* gStatDesc[kNumPrimarySkills];
extern const char* gWeekNames[15];
extern const char* gMonthNames[10];
extern const char* gArmySizeNames[9][3];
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
extern const char* cDirections[9];
extern const char* cRumourTerrainDescriptions[10];
extern const char* const_wise_tree_price_text[3];
extern const char* cPersonality[4];
extern const char* cNewTurn[8];

// Other Arraytxt.txt and building-text destinations shared with their readers.
extern const char* AGRText[3];
extern const char* cDifficulty[5];
extern const char* HandiText[3];
extern const char* HumanCPU[3];
extern const char* NewLoadSaveText[3];
extern const char* gColors[kNumPlayers];
// Resource pickup messages use a copy with the first letter lowercased.
extern const char* gResourceNames[8];
extern const char* gBuildingInfoSpecial[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];
extern const char* cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes];
extern const char* gDwellingNames[kNumTownTypes + 1][14];
extern const char* gDwellingInfo[kNumTownTypes + 1][14];

// Each faction has eleven special building names in BLDGSPEC.TXT.
extern const char* gSpecialBuildingNames[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

// The faction names start at index 1.
extern const char* gTownTypeNames[kNumTownTypes + 1];

bool InitializeGeneralText();               // 0x5b90f0
bool InitializeCustomCampaignText();        // 0x5b9110
bool InitializeMineEventText();             // 0x5b9150
bool InitializeCampaignRegionNames();       // 0x5b9180
bool InitializeHighScoreDefaults();         // 0x5b91d0
bool InitializeTerrainNames();              // 0x5b92a0
bool InitializeAdvObjNames();               // 0x5b92d0
bool InitializeResourceNames();             // 0x5b9310
bool InitializeMineNames();                 // 0x5b9340
bool InitializePlayerColors();              // 0x5b9370
bool InitializePrimaryStatNames();          // 0x5b93c0
bool InitializeSecondarySkillLevelNames();  // 0x5b93f0
bool InitializeNeutralBuildingText();       // 0x5b9450
bool InitializeSpecialBuildingText();       // 0x5b94e0
bool InitializeDwellingText();              // 0x5b9570
bool InitializeTownNameText();              // 0x5b9600
bool InitializeHeroBioText();               // 0x5b9680
bool InitializeCastleText();                // 0x5b96c0
bool InitializeTavernText();                // 0x5b96f0
bool InitializeHallText();                  // 0x5b9720
bool InitializeTownText();                  // 0x5b9750
bool InitializeOverviewText();              // 0x5b9790
bool InitializeHeroText();                  // 0x5b97c0
bool InitializeCampaignDialogText();        // 0x5b9800
bool InitializeCreditsText();               // 0x5b9840
// TentColr.txt supplies the eight names in gBorderGuardColors.
bool InitializeBorderGuardColorsText();     // 0x5b9880
bool InitializeHelpText();                  // 0x5b98b0
bool InitializeArrayText();                 // 0x5b9cc0

#endif  /* HOMM3_TEXT_H */
