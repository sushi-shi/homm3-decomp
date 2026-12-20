#ifndef HOMM3_TEXT_H
#define HOMM3_TEXT_H

#include "difficulty.h"
#include "herotraits.h"
#include "objnames.h"
#include "playercount.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "terrain_type.h"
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
extern const char* gHeroBio[kNumHeroPortraits];
extern const char* gSecondarySkillLevels[kNumMasteries];
extern const char* gQuickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];
extern char* gHighScoreStandardDefault[][4];

// HeroScrn.txt supplies the hero, exchange and kingdom overview screens.
// Rows 2 and 18 have no identified caller.
enum EHeroScreenText {
    HERO_TEXT_QUEST_LOG = 0,
    HERO_TEXT_VIEW_FORMAT = 1,
    HERO_TEXT_GOOD_MORALE = 3,
    HERO_TEXT_NEUTRAL_MORALE = 4,
    HERO_TEXT_BAD_MORALE = 5,
    HERO_TEXT_GOOD_LUCK = 6,
    HERO_TEXT_NEUTRAL_LUCK = 7,
    HERO_TEXT_BAD_LUCK = 8,
    HERO_TEXT_EXPERIENCE = 9,
    HERO_TEXT_CREATURE_FORMAT = 10,
    HERO_TEXT_EMPTY_SLOT = 11,
    HERO_TEXT_MOVE_STACK_FORMAT = 12,
    HERO_TEXT_SWAP_STACKS_FORMAT = 13,
    HERO_TEXT_SPELLBOOK = 14,
    HERO_TEXT_ARTIFACT_FORMAT = 15,
    HERO_TEXT_DISMISS_FORMAT = 16,
    HERO_TEXT_EXIT = 17,
    HERO_TEXT_MERGE_STACKS_FORMAT = 19,
    HERO_TEXT_SPLIT_FORMAT = 20,
    HERO_TEXT_SECONDARY_SKILL_FORMAT = 21,
    HERO_TEXT_MANA = 22,
    HERO_TEXT_LOOSE_FORMATION = 23,
    HERO_TEXT_TIGHT_FORMATION = 24,
    HERO_TEXT_TACTICS_WHEN_ACTIVE = 25,
    HERO_TEXT_TACTICS_WHEN_INACTIVE = 26,
    HERO_TEXT_SPECIALTY = 27,
    HERO_TEXT_DISMISS_HELP = 28,
    HERO_TEXT_LOOSE_FORMATION_HELP = 29,
    HERO_TEXT_TIGHT_FORMATION_HELP = 30,
    HERO_TEXT_TACTICS_HELP = 31,
    HERO_TEXT_SPLIT_HELP = 32,
    HERO_TEXT_COUNT
};
extern const char* cHeroScreen[HERO_TEXT_COUNT];

extern const char* cOverviewText[16];
// Help rows pair rollover text with a right-click explanation.
extern THelpText gAdventureWindowHelp[];

// Both battle log arrows use the same help row.
enum ECombatHelpRow {
    COMBAT_HELP_SURRENDER = 0,
    COMBAT_HELP_RETREAT,
    COMBAT_HELP_OPTIONS,
    COMBAT_HELP_AUTO_COMBAT,
    COMBAT_HELP_ROLLOVER,
    COMBAT_HELP_LOG_SCROLL,
    COMBAT_HELP_CAST_SPELL,
    COMBAT_HELP_WAIT,
    COMBAT_HELP_DEFEND,
    COMBAT_HELP_PLACEMENT_NEXT,
    COMBAT_HELP_END_PLACEMENT,
    COMBAT_HELP_COUNT
};
extern THelpText gCombatWindowHelp[COMBAT_HELP_COUNT];

extern THelpText gRecruitHelp[3];
extern THelpText gAdventureOptionsHelp[7];
extern THelpText gViewArmyHelp[15];
// The first three entries explain why recruiting is unavailable. The others
// describe the recruit, portraits, thieves' guild, rumors and cancel button.
extern const char* cTavernInfo[8];
extern const char* gStatDesc[kNumPrimarySkills];
extern const char* gWeekNames[15];
extern const char* gMonthNames[10];
// Each army size has separate text for a stack, a wandering monster
// and a guard. GetArmySizeName selects the row by troop count.
enum EArmySizeNameSet {
    ARMY_SIZE_STACK = 0,
    ARMY_SIZE_MONSTER = 1,
    ARMY_SIZE_GUARD = 2,
    ARMY_SIZE_NAME_SET_COUNT
};
const int ARMY_SIZE_CATEGORY_COUNT = 9;
extern const char* gArmySizeNames[ARMY_SIZE_CATEGORY_COUNT][ARMY_SIZE_NAME_SET_COUNT];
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

// Both tables begin with the three ratings and a format for the selected
// rating. The explanations of modifiers follow in different orders.
enum EMoraleLuckText {
    MORALE_LUCK_TEXT_GOOD = 0,
    MORALE_LUCK_TEXT_NEUTRAL = 1,
    MORALE_LUCK_TEXT_BAD = 2,
    MORALE_LUCK_TEXT_FORMAT = 3
};
enum ELuckText {
    LUCK_NO_MODIFIERS = 18,
    LUCK_TEXT_COUNT = 25
};
enum EMoraleText {
    MORALE_NO_MODIFIERS = 23,
    MORALE_TEXT_COUNT = 42
};
extern const char* cLuckInfo[LUCK_TEXT_COUNT];
extern const char* cMoraleInfo[MORALE_TEXT_COUNT];

extern const char* gOwnedByColor[kNumPlayers];
// An object in the middle third of both axes is described as central.
enum { DIRECTION_TEXT_CENTER = MAP_DIRECTION_COUNT };
extern const char* cDirections[DIRECTION_TEXT_CENTER + 1];
extern const char* cRumourTerrainDescriptions[kNumTerrainTypes];
extern const char* const_wise_tree_price_text[3];
extern const char* cPersonality[4];
extern const char* cNewTurn[8];

// Other Arraytxt.txt and building-text destinations shared with their readers.
extern const char* AGRText[3];
extern const char* cDifficulty[GAME_DIFFICULTY_COUNT];
extern const char* HandiText[NEW_MAP_HANDICAP_COUNT];
// Scenario options display who can occupy each player slot.
enum EPlayerSlotLabel {
    PLAYER_SLOT_HUMAN_OR_CPU = 0,
    PLAYER_SLOT_HUMAN_ONLY = 1,
    PLAYER_SLOT_CPU_ONLY = 2,
    PLAYER_SLOT_LABEL_COUNT
};
extern const char* HumanCPU[PLAYER_SLOT_LABEL_COUNT];
extern const char* NewLoadSaveText[3];
extern const char* gColors[kNumPlayers];
// Resource pickup messages use a copy with the first letter lowercased.
extern const char* gResourceNames[ABANDONED + 1];
extern const char* gBuildingInfoSpecial[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];
extern const char* cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes];
extern const char* gDwellingNames[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];
extern const char* gDwellingInfo[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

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
