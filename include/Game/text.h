#ifndef HOMM3_TEXT_H
#define HOMM3_TEXT_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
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

extern utf8::View gAbbSecondarySkillLevels[kNumMasteries];
extern utf8::View gStatNames[kNumPrimarySkills];
// Six fort cost columns and a format for the exit button.
extern utf8::View cCastleInfo[7];
// Town mouseover messages. The first 13 cover troop and hero selection,
// 14..29 describe buildings, 30 and 31 report purchases or availability,
// and 32..34 distinguish the visiting and garrison strips.
extern utf8::View cTownCommand[36];
extern utf8::View gHighScoreCampaignDefault[][4];
extern utf8::View gNeutralBuildingNames[NEUTRAL_BUILDING_NAME_COUNT];
extern utf8::View gHeroBio[kNumHeroPortraits];
extern utf8::View gSecondarySkillLevels[kNumMasteries];
extern utf8::View gQuickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];
extern utf8::View gHighScoreStandardDefault[][4];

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
extern utf8::View cHeroScreen[HERO_TEXT_COUNT];

extern utf8::View cOverviewText[16];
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
extern utf8::View cTavernInfo[8];
extern utf8::View gStatDesc[kNumPrimarySkills];
extern utf8::View gWeekNames[15];
extern utf8::View gMonthNames[10];
// Each army size has separate text for a stack, a wandering monster
// and a guard. GetArmySizeName selects the row by troop count.
enum EArmySizeNameSet {
    ARMY_SIZE_STACK = 0,
    ARMY_SIZE_MONSTER = 1,
    ARMY_SIZE_GUARD = 2,
    ARMY_SIZE_NAME_SET_COUNT
};
const i32 ARMY_SIZE_CATEGORY_COUNT = 9;
extern utf8::View gArmySizeNames[ARMY_SIZE_CATEGORY_COUNT][ARMY_SIZE_NAME_SET_COUNT];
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
extern utf8::View cLuckInfo[LUCK_TEXT_COUNT];
extern utf8::View cMoraleInfo[MORALE_TEXT_COUNT];

extern utf8::View gOwnedByColor[kNumPlayers];
// An object in the middle third of both axes is described as central.
enum { DIRECTION_TEXT_CENTER = MAP_DIRECTION_COUNT };
// Rows of Arraytxt.txt, where each table has a row with its name first.
enum { ARRAY_TEXT_DIRECTION = 148, ARRAY_TEXT_RUMOR_TERRAIN = 158 };
extern utf8::View cDirections[DIRECTION_TEXT_CENTER + 1];

// Rumours and victory text use decimal cutoffs. Quests use integer division.
enum EMapThird { MAP_THIRD_FIRST, MAP_THIRD_MIDDLE, MAP_THIRD_LAST };
EMapThird mapThird(i32 position, double lower, double upper);
utf8::View mapDirectionText(EMapThird column, EMapThird row);
extern utf8::View cRumourTerrainDescriptions[kNumTerrainTypes];
extern utf8::View const_wise_tree_price_text[3];
extern utf8::View cPersonality[4];
extern utf8::View cNewTurn[8];

// Other Arraytxt.txt and building-text destinations shared with their readers.
extern utf8::View AGRText[3];
extern utf8::View cDifficulty[GAME_DIFFICULTY_COUNT];
extern utf8::View HandiText[NEW_MAP_HANDICAP_COUNT];
// Scenario options display who can occupy each player slot.
enum EPlayerSlotLabel {
    PLAYER_SLOT_HUMAN_OR_CPU = 0,
    PLAYER_SLOT_HUMAN_ONLY = 1,
    PLAYER_SLOT_CPU_ONLY = 2,
    PLAYER_SLOT_LABEL_COUNT
};
extern utf8::View HumanCPU[PLAYER_SLOT_LABEL_COUNT];
extern utf8::View NewLoadSaveText[3];
extern utf8::View gColors[kNumPlayers];
// Resource pickup messages use a copy with the first letter lowercased.
extern utf8::View gResourceNames[ABANDONED + 1];
extern utf8::View gBuildingInfoSpecial[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];
extern utf8::View cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes];
extern utf8::View gDwellingNames[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];
extern utf8::View gDwellingInfo[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

// Each faction has eleven special building names in BLDGSPEC.TXT.
extern utf8::View gSpecialBuildingNames[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

// The faction names start at index 1.
extern utf8::View gTownTypeNames[kNumTownTypes + 1];

bool InitializeGeneralText();
bool InitializeCustomCampaignText();
bool InitializeMineEventText();
bool InitializeCampaignRegionNames();
// The first rows of the two lists in CampHigh.txt.
enum { HIGH_SCORE_STANDARD_ROW = 1, HIGH_SCORE_CAMPAIGN_ROW = 13 };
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
// TentColr.txt supplies the eight names in gBorderGuardColors.
bool InitializeBorderGuardColorsText();
bool InitializeHelpText();
bool InitializeArrayText();
// Point the tables above at the rows of the selected language.
void RebindText();

#endif
