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
// The town screen's command and rollover lines; every reader is in
// townmgr.cpp. Slot roles from their readers: 0 the divide button's "divide
// this stack" format, 3 its line with nothing selected and 8 the garrison
// cancel button (garrison dialog); 1 and 5 SetArmyCommand's nothing-changed
// refusals and 2 its own-owner divide format; 4 the one-name "this hero"
// format, 6 the one-name "move here" format, 7 the two-name exchange format
// and 9 the plain refusal line (SetHeroCommand); 11 the "nothing here" line
// and 12/32/33/34 select_army's formats (garrison or visiting strip, slot or
// owner cell; 32 is also the visiting-portrait line); 14..29
// SetCommandAndText's building rollovers (14 the five mage-guild levels, 16
// building 5, 17 buildings 6/20, 18 building 9, 19 building 16, 20/22/23/24
// buildings 10..13, 26 building 14, 27 building 15, 28 building 7, 29 building
// 8; 21 the dwelling format the creature arms sprintf a plural name into; 25
// widget 50's line); 30 DoPortalOfSummoning's "nothing left to summon" line;
// 31 DoBlacksmith's "you bought it" format.
extern const char* cTownCommand[35];
extern char* gHighScoreCampaignDefault[11][4];
extern const char* gNeutralBuildingNames[19];
extern const char* gHeroBio[163];
extern const char* gSecondarySkillLevels[3];
extern const char* gQuickViewText[232];
extern char* gHighScoreStandardDefault[11][4];
extern const char* cHeroScreen[33];
extern const char* cOverviewText[16];
extern THelpText gAdventureWindowHelp[27];
extern THelpText gCombatWindowHelp[11];
extern THelpText gRecruitHelp[3];
extern THelpText gAdventureOptionsHelp[7];
extern THelpText gViewArmyHelp[15];
// The tavern page's eight lines; the tavern's SetRolloverText is the only
// reader. Slots: 0 not enough gold, 1 the eight-hero cap (takes the cap as
// a vararg), 2 the town square is occupied, 3 the selected recruit's name
// and class, 4 a portrait's name, 5 the thieves' guild button, 6 the
// rumour panel, 7 cancel.
extern const char* cTavernInfo[8];
// The four primary-stat descriptions.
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
// The resource pile strcpy's a resource's own name out of this table and
// lower-cases its first letter before formatting the pickup line.
extern const char* gResourceNames[8];
extern const char* gBuildingInfoSpecial[10][11];
extern const char* cBuildingInfoNeutral[28];
extern const char* gDwellingNames[10][14];
extern const char* gDwellingInfo[10][14];

extern const char* gSpecialBuildingNames[10][11];

// The faction-name subtable starts at element one.
extern const char* gTownTypeNames[10];

bool InitializeGeneralText();
bool InitializeCustomCampaignText();
bool InitializeMineEventText();
bool InitializeCampaignRegionNames();
bool InitializeHighScoreDefaults();
bool InitializeTerrainNames();
bool InitializeAdvObjNames();
bool InitializeResourceNames();
bool InitializeMineNames();
bool InitializePlayerColors();
bool InitializePrimaryStatNames();
bool InitializeSecondarySkillLevelNames();
bool InitializeNeutralBuildingText();
bool InitializeSpecialBuildingText();
bool InitializeDwellingText();
bool InitializeTownNameText();
bool InitializeHeroBioText();
bool InitializeCastleText();
bool InitializeTavernText();
bool InitializeHallText();
bool InitializeTownText();
bool InitializeOverviewText();
bool InitializeHeroText();
bool InitializeCampaignDialogText();
bool InitializeCreditsText();
bool initializeTentColorText();
bool InitializeHelpText();
bool InitializeArrayText();

#endif
