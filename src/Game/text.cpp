#include <ctype.h>

#include "text.h"

#include "exec.h"
#include "hiscore.h"
#include "keycolor.h"
#include "mapformat.h"
#include "objnames.h"
#include "primaryskill.h"
#include "resourcemanager.h"
#include "sacrifice_window.h"
#include "terrain.h"
#include "terrain_type.h"
#include "textresource.h"
#include "town_type.h"

// The tables below point into loaded text resources. Keep each resource
// alive for as long as its strings are in use.

TTextResource* ResourceNames;

const char* gStatNames[kNumPrimarySkills];

const TTextResource* MineNames;

const char* gSpecialBuildingNames[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

const TTextResource* HeroBioText;

const char* custom_camp_rclick[67];

TSpreadsheetResource* CampaignRegionNames;

const char* cCastleInfo[7];

const char* cCampaignDialog[24];

const char* gAbbSecondarySkillLevels[kNumMasteries];

const TTextResource* GameText;

// InitializeTownText takes the first 35 of the 36 entries in TCommand.txt.
// The last pointer stays null.
const char* cTownCommand[36];

const char* gMineEventText[ABANDONED + 1];

const char* cTavernInfo[8];

TSpreadsheetResource* CampaignDialog;

// Restypes.txt lists seven resources followed by Abandoned for mines.
const char* gResourceNames[ABANDONED + 1];

const char* gTerrainNames[kNumTerrainTypes];

const TTextResource* HallText;

char* gHighScoreCampaignDefault[SCORE_ROWS][4];

TTextResource* mine_event_text;

const TSpreadsheetResource* SpecialBuildingText;

const TSpreadsheetResource* DwellingText;

// Each town type has sixteen possible names.
const char* gTownNames[kNumTownTypes][TOWN_NAMES_PER_FACTION];

TTextResource* g_keymasterTentColorTable;

const TTextResource* TownText;

const char* gDwellingNames[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

const char* gNeutralBuildingNames[NEUTRAL_BUILDING_NAME_COUNT];

const TSpreadsheetResource* NeutralBuildingText;

const char* gHeroBio[kNumHeroPortraits];

const char* gDwellingInfo[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

const TTextResource* PrimaryStatNames;

const TTextResource* AdvObjNames;

const TTextResource* custom_camp_text;

const char* cHallInfo[10];

const TTextResource* CreditsText;

const char* gMineDescriptions[ABANDONED + 1];

const TTextResource* PlayerColors;

const char* gBorderGuardColors[KEY_COLOR_COUNT];

const TTextResource* OVText;

const char* gSecondarySkillLevels[kNumMasteries];

const char* Credits[2];

const TTextResource* CastleText;

TTextResource* TerrainNames;

const TTextResource* HeroText;

const TSpreadsheetResource* HighScoreDefaults;

const char* gBuildingInfoSpecial[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

const char* gQuickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];

const TSpreadsheetResource* TownNameText;

const TTextResource* TavernText;

const char* gColors[kNumPlayers];

const char* cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes];

// Rows 0..5 are the hero and town headings. Rows 6..10 give right-click
// help for Heroes, Towns and the three artifact pages. Rows 11..15 give
// the rollover text for the same buttons.
const char* cOverviewText[16];

const TTextResource* SecondarySkillLevelNames;

char* gHighScoreStandardDefault[SCORE_ROWS][4];

const char* gCampaignRegionNames[23];

const char* cHeroScreen[HERO_TEXT_COUNT];

// The help tables share the Help.txt spreadsheet. Each window uses one
// section of rollover and right-click text.

THelpText gSpellbookHelp[11];

THelpText gGiveResourceWindowHelp[5];

THelpText gCombatOptionsHelp[39];

THelpText gAdventureWindowHelp[27];

THelpText gResourceWindowHelp[6];

THelpText gCampaignBriefHelp[62];

THelpText gCampaignWindowHelp[24];

THelpText gAdventureOptionsHelp[7];

THelpText gMultiSelectionHelp[25];

THelpText gSacrificeWindowHelp[SACRIFICE_HELP_COUNT];

THelpText gCombatWindowHelp[COMBAT_HELP_COUNT];

THelpText gNewGameHelp[5];

THelpText gMainMenuHelp[5];

THelpText gSellArtifactWindowHelp[5];

THelpText gSingleSelectionHelp[245];

THelpText gViewArmyHelp[15];

const TSpreadsheetResource* HelpText;

THelpText gRecruitHelp[3];

THelpText gSystemOptionsHelp[48];

THelpText gMPHelp[8];

THelpText gTransformerWindowHelp[TRANSFORMER_HELP_COUNT];

THelpText gBuyArtifactWindowHelp[5];

THelpText gUniversityWindowHelp[4];

THelpText gSellCreatureWindowHelp[5];

// Arraytxt.txt supplies 24 groups of related strings.

const char* cLuckInfo[LUCK_TEXT_COUNT];

const char* gLuckText[7];

const char* cMoraleInfo[MORALE_TEXT_COUNT];

const char* gOwnedByColor[kNumPlayers];

const char* gArmySizeNames[ARMY_SIZE_CATEGORY_COUNT][ARMY_SIZE_NAME_SET_COUNT];

const char* cDirections[DIRECTION_TEXT_CENTER + 1];

const char* gSpeedNames[21];

const char* cRumourTerrainDescriptions[kNumTerrainTypes];

// Moat damage messages name the obstacle for the defending town type.
const char* g_moatAttackMessages[kNumTownTypes];

const char* AGRText[3];

const char* gMoraleText[7];

const TTextResource* ArrayText;

const char* gTownSizeNames[HALL_FRAME_COUNT];

const char* const_wise_tree_price_text[3];

const char* gTownTypeNames[kNumTownTypes + 1];

const char* gStatDesc[kNumPrimarySkills];

const char* gWeekNames[15];

const char* cPersonality[4];

const char* cNewTurn[8];

const char* cDifficulty[GAME_DIFFICULTY_COUNT];

const char* HandiText[NEW_MAP_HANDICAP_COUNT];

const char* gMonthNames[10];

const char* cMapSize[MAP_SIZE_COUNT];

const char* HumanCPU[PLAYER_SLOT_LABEL_COUNT];

const char* NewLoadSaveText[3];

EMapThird mapThird(int position, double lower, double upper)
{
    if (position < lower)
        return MAP_THIRD_FIRST;
    if (position > upper)
        return MAP_THIRD_LAST;
    return MAP_THIRD_MIDDLE;
}

// x grows to the right and y grows downward.
//     NW   N   NE
//      W   C    E
//     SW   S   SE
const char* mapDirectionText(EMapThird column, EMapThird row)
{
    static const int directions[3][3] = {
        { MAP_DIRECTION_NORTHWEST, MAP_DIRECTION_NORTH, MAP_DIRECTION_NORTHEAST },
        { MAP_DIRECTION_WEST, DIRECTION_TEXT_CENTER, MAP_DIRECTION_EAST },
        { MAP_DIRECTION_SOUTHWEST, MAP_DIRECTION_SOUTH, MAP_DIRECTION_SOUTHEAST }
    };
    return cDirections[directions[row][column]];
}

// Debug only. The two text checks use these headers to report changes
// to the section headings.
#ifdef _DEBUG
#include <strstream>
#include "kbwin.h"
#include "Platform/Notice.h"
#endif

// Debug only. Compare the line with the expected section heading.
static void CheckTextResource(const TTextResource& text, int line,
                              const char* expected)
{
#ifdef _DEBUG
    const char* found = text[line];
    if (strcmp(found, expected) != 0) {
        std::ostrstream message;
        message << "Something is wrong with a text resource. Either a row was"
                << std::endl;
        message << "inserted or deleted, or text that should never change was changed."
                << std::endl;
        message << "File '" << text.get_Name() << "' - Line " << line + 1
                << ":" << std::endl;
        message << "Expecting: \"" << expected << "\"," << std::endl;
        message << "Found: \"" << found << "\"" << std::ends;
        platform::showNotice(hwndApp, message.str(), "CheckTextResource", platform::noticePlain);
        message.freeze(false);
    }
#endif
}

// Debug only. Compare the spreadsheet cell with the expected heading.
static void CheckSpreadsheetResource(const TSpreadsheetResource& spreadsheet,
                                     int row, int column,
                                     const char* expected)
{
#ifdef _DEBUG
    const char* found = spreadsheet.GetRow(row)[column];
    if (strcmp(spreadsheet.GetRow(row)[column], expected) != 0) {
        std::ostrstream message;
        message << "Something is wrong with a spreadsheet resource. Either a row or column"
                << std::endl;
        message << "was inserted or deleted, or text that should never change was changed."
                << std::endl;
        message << "File '" << spreadsheet.get_Name() << "' - Line " << row + 1
                << ", Column " << column << ":" << std::endl;
        message << "Expecting: \"" << expected << "\"," << std::endl;
        message << "Found: \"" << found << "\"" << std::ends;
        platform::showNotice(hwndApp, message.str(), "CheckSpreadsheetResource", platform::noticePlain);
        message.freeze(false);
    }
#endif
}

bool InitializeGeneralText()
{
    GameText = ResourceManager::GetText(
        "genrltxt.txt");
    return GameText != NULL;
}

bool InitializeCustomCampaignText()
{
    custom_camp_text = ResourceManager::GetText(
        "campbttn.txt");
    if (!custom_camp_text)
        return false;
    for (int i = 1; i <= 67; i++)
        custom_camp_rclick[i - 1] = custom_camp_text->GetText(i);
    return true;
}

bool InitializeMineEventText()
{
    mine_event_text = ResourceManager::GetText(
        "mineevnt.txt");
    if (!mine_event_text)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gMineEventText[i] = mine_event_text->GetText(i);
    return true;
}

bool InitializeCampaignRegionNames()
{
    CampaignRegionNames = ResourceManager::GetSpreadsheet(
        "regions.txt");
    if (!CampaignRegionNames)
        return false;
    for (int i = 0; i < 23; i++)
        gCampaignRegionNames[i] = CampaignRegionNames->GetSpreadsheet(i + 1, 0);
    return true;
}

// CampHigh.txt stores the standard scores in rows 1..11 and
// the campaign scores in rows 13..23.
static void BindHighScoreDefaults()
{
    int i;
    for (i = 0; i < SCORE_ROWS; i++) {
        gHighScoreStandardDefault[i][0] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_STANDARD_ROW, 1));
        gHighScoreStandardDefault[i][1] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_STANDARD_ROW, 2));
        gHighScoreStandardDefault[i][2] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_STANDARD_ROW, 3));
        gHighScoreStandardDefault[i][3] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_STANDARD_ROW, 4));
    }
    for (i = 0; i < SCORE_ROWS; i++) {
        gHighScoreCampaignDefault[i][0] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_CAMPAIGN_ROW, 1));
        gHighScoreCampaignDefault[i][1] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_CAMPAIGN_ROW, 2));
        gHighScoreCampaignDefault[i][2] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_CAMPAIGN_ROW, 3));
        gHighScoreCampaignDefault[i][3] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + HIGH_SCORE_CAMPAIGN_ROW, 4));
    }
}

bool InitializeHighScoreDefaults()
{
    HighScoreDefaults = ResourceManager::GetSpreadsheet(
        "CampHigh.txt");
    if (!HighScoreDefaults)
        return false;
    BindHighScoreDefaults();
    gpHighScoreManager->ResetHighScores();
    return true;
}

bool InitializeTerrainNames()
{
    TerrainNames = ResourceManager::GetText(
        "terrname.txt");
    if (!TerrainNames)
        return false;
    for (int i = 0; i < kNumTerrainTypes; i++)
        gTerrainNames[i] = TerrainNames->GetText(i);
    return true;
}

bool InitializeAdvObjNames()
{
    AdvObjNames = ResourceManager::GetText(
        "objnames.txt");
    if (!AdvObjNames)
        return false;
    for (int i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; i++)
        gQuickViewText[i] = AdvObjNames->GetText(i);
    return true;
}

bool InitializeResourceNames()
{
    ResourceNames = ResourceManager::GetText(
        "restypes.txt");
    if (!ResourceNames)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gResourceNames[i] = ResourceNames->GetText(i);
    return true;
}

bool InitializeMineNames()
{
    MineNames = ResourceManager::GetText(
        "minename.txt");
    if (!MineNames)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gMineDescriptions[i] = MineNames->GetText(i);
    return true;
}

bool InitializePlayerColors()
{
    PlayerColors = ResourceManager::GetText(
        "plcolors.txt");
    if (!PlayerColors)
        return false;
    for (int i = 0; i < kNumPlayers; i++) {
        char* color = const_cast<char*>(PlayerColors->GetText(i));
        *color = static_cast<char>(toupper(*color));
        gColors[i] = color;
    }
    return true;
}

bool InitializePrimaryStatNames()
{
    PrimaryStatNames = ResourceManager::GetText(
        "priskill.txt");
    if (!PrimaryStatNames)
        return false;
    for (int i = 0; i < kNumPrimarySkills; i++)
        gStatNames[i] = PrimaryStatNames->GetText(i);
    return true;
}

bool InitializeSecondarySkillLevelNames()
{
    int i;

    SecondarySkillLevelNames = ResourceManager::GetText(
        "skilllev.txt");
    if (!SecondarySkillLevelNames)
        return false;
    for (i = 0; i < kNumMasteries; i++)
        gSecondarySkillLevels[i] = SecondarySkillLevelNames->GetText(i);
    for (i = 0; i < kNumMasteries; i++)
        gAbbSecondarySkillLevels[i] =
            SecondarySkillLevelNames->GetText(i + kNumMasteries);
    return true;
}

// Nineteen buildings share a name table. The descriptions include nine
// extra Blacksmith rows, one per town type.
bool InitializeNeutralBuildingText()
{
    int i;

    NeutralBuildingText = ResourceManager::GetSpreadsheet(
        "bldgneut.txt");
    if (!NeutralBuildingText)
        return false;
    for (i = 0; i < NEUTRAL_BUILDING_NAME_COUNT; i++) {
        if (NeutralBuildingText->GetNumberOfColumns(i) > 1)
            gNeutralBuildingNames[i] = NeutralBuildingText->GetSpreadsheet(i, 0);
        else
            gNeutralBuildingNames[i] = "";
    }
    for (i = 0; i < NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes; i++) {
        if (NeutralBuildingText->GetNumberOfColumns(i) > 1)
            cBuildingInfoNeutral[i] = NeutralBuildingText->GetSpreadsheet(i, 1);
        else
            cBuildingInfoNeutral[i] = "";
    }
    return true;
}

// Special buildings and dwellings each have a tenth group of generic
// labels after the nine town types.
bool InitializeSpecialBuildingText()
{
    SpecialBuildingText = ResourceManager::GetSpreadsheet(
        "bldgspec.txt");
    if (!SpecialBuildingText)
        return false;
    int n = 0;
    for (int faction = 0; faction < kNumTownTypes + 1; faction++) {
        for (int slot = 0; slot < SPECIAL_BUILDING_TEXT_ROWS; slot++) {
            if (SpecialBuildingText->GetNumberOfColumns(n) > 1) {
                gSpecialBuildingNames[faction][slot] =
                    SpecialBuildingText->GetSpreadsheet(n, 0);
                gBuildingInfoSpecial[faction][slot] =
                    SpecialBuildingText->GetSpreadsheet(n, 1);
            } else {
                gSpecialBuildingNames[faction][slot] =
                    "";
                gBuildingInfoSpecial[faction][slot] =
                    "";
            }
            n++;
        }
    }
    return true;
}

bool InitializeDwellingText()
{
    DwellingText = ResourceManager::GetSpreadsheet(
        "dwelling.txt");
    if (!DwellingText)
        return false;
    int n = 0;
    for (int faction = 0; faction < kNumTownTypes + 1; faction++) {
        for (int slot = 0; slot < TOWN_DWELLING_SLOTS; slot++) {
            // Retail bug: a row with just one column passes this test,
            // but both the name and description are read.
            if (DwellingText->GetNumberOfColumns(n) > 0) {
                gDwellingNames[faction][slot] = DwellingText->GetSpreadsheet(n, 0);
                gDwellingInfo[faction][slot] = DwellingText->GetSpreadsheet(n, 1);
            } else {
                gDwellingNames[faction][slot] =
                    "";
                gDwellingInfo[faction][slot] =
                    "";
            }
            n++;
        }
    }
    return true;
}

bool InitializeTownNameText()
{
    TownNameText = ResourceManager::GetSpreadsheet(
        "townname.txt");
    if (!TownNameText)
        return false;
    int n = 0;
    for (int faction = 0; faction < kNumTownTypes; faction++) {
        for (int slot = 0; slot < TOWN_NAMES_PER_FACTION; slot++) {
            if (TownNameText->GetNumberOfColumns(n) > 0)
                gTownNames[faction][slot] = TownNameText->GetSpreadsheet(n, 0);
            else
                gTownNames[faction][slot] =
                    "";
            n++;
        }
    }
    return true;
}

// The biography file includes seven extra entries for portraits beyond
// the playable hero list.
bool InitializeHeroBioText()
{
    HeroBioText = ResourceManager::GetText(
        "HeroBios.txt");
    if (!HeroBioText)
        return false;
    for (int i = 0; i < int(kNumHeroPortraits); i++)
        gHeroBio[i] = HeroBioText->GetText(i);
    return true;
}

bool InitializeCastleText()
{
    CastleText = ResourceManager::GetText(
        "CastInfo.txt");
    if (!CastleText)
        return false;
    for (int i = 0; i < 7; i++)
        cCastleInfo[i] = CastleText->GetText(i);
    return true;
}

bool InitializeTavernText()
{
    TavernText = ResourceManager::GetText(
        "TvrnInfo.txt");
    if (!TavernText)
        return false;
    for (int i = 0; i < 8; i++)
        cTavernInfo[i] = TavernText->GetText(i);
    return true;
}

bool InitializeHallText()
{
    HallText = ResourceManager::GetText(
        "HallInfo.txt");
    if (!HallText)
        return false;
    for (int i = 0; i < 10; i++)
        cHallInfo[i] = HallText->GetText(i);
    return true;
}

bool InitializeTownText()
{
    TownText = ResourceManager::GetText(
        "TCommand.txt");
    if (!TownText)
        return false;
    for (int i = 0; i < 35; i++)
        cTownCommand[i] = TownText->GetText(i);
    return true;
}

bool InitializeOverviewText()
{
    OVText = ResourceManager::GetText(
        "Overview.txt");
    if (!OVText)
        return false;
    for (int i = 0; i < 16; i++)
        cOverviewText[i] = OVText->GetText(i);
    return true;
}

bool InitializeHeroText()
{
    HeroText = ResourceManager::GetText(
        "HeroScrn.txt");
    if (!HeroText)
        return false;
    for (int i = 0; i < HERO_TEXT_COUNT; i++)
        cHeroScreen[i] = HeroText->GetText(i);
    return true;
}

bool InitializeCampaignDialogText()
{
    CampaignDialog = ResourceManager::GetSpreadsheet(
        "CampDiag.txt");
    if (!CampaignDialog)
        return false;
    for (int i = 0; i < 24; i++) {
        const TSpreadsheetResource::TStringVector& row = CampaignDialog->GetRow(i);
        cCampaignDialog[i] = row[1];
    }
    return true;
}

bool InitializeCreditsText()
{
    enum ECreditsTextIndex {
        CREDITS_TEXT_STAFF = 1,
        CREDITS_TEXT_LEGAL = 2
    };

    CreditsText = ResourceManager::GetText(
        "Credits.txt");
    if (!CreditsText)
        return false;
    Credits[0] = CreditsText->GetText(CREDITS_TEXT_STAFF);
    Credits[1] = CreditsText->GetText(CREDITS_TEXT_LEGAL);
    return true;
}

bool InitializeBorderGuardColorsText()
{
    g_keymasterTentColorTable = ResourceManager::GetText(
        "TentColr.txt");
    if (!g_keymasterTentColorTable)
        return false;
    for (int i = 0; i < KEY_COLOR_COUNT; i++)
        gBorderGuardColors[i] = g_keymasterTentColorTable->GetText(i);
    return true;
}

#define HELP_ROWS(table) (sizeof(table) / sizeof((table)[0]))

// Read the sections in file order. Each starts with a separator and a
// heading. The last section ends at a marker checked by the debug build.
//
//      column 0             column 1
//      ------------------   ----------------
//      section name
//  i   rollover text        right-click text
//      ...                  ...
bool InitializeHelpText()
{
    int i;
    unsigned int j;

    HelpText = ResourceManager::GetSpreadsheet(
        "Help.txt");
    if (!HelpText)
        return false;

    i = 0;
    i++;
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Main Menu");
    for (j = 0; j < HELP_ROWS(gMainMenuHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMainMenuHelp[j].Rollover = row[0];
        gMainMenuHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "New Game");
    for (j = 0; j < HELP_ROWS(gNewGameHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gNewGameHelp[j].Rollover = row[0];
        gNewGameHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Single Scenario Selection");
    for (j = 0; j < HELP_ROWS(gSingleSelectionHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSingleSelectionHelp[j].Rollover = row[0];
        gSingleSelectionHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Multiplayer Selection");
    for (j = 0; j < HELP_ROWS(gMultiSelectionHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMultiSelectionHelp[j].Rollover = row[0];
        gMultiSelectionHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Adventure Map Window");
    for (j = 0; j < HELP_ROWS(gAdventureWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gAdventureWindowHelp[j].Rollover = row[0];
        gAdventureWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "System Options");
    for (j = 0; j < HELP_ROWS(gSystemOptionsHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSystemOptionsHelp[j].Rollover = row[0];
        gSystemOptionsHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Adventure Options");
    for (j = 0; j < HELP_ROWS(gAdventureOptionsHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gAdventureOptionsHelp[j].Rollover = row[0];
        gAdventureOptionsHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Combat Window");
    for (j = 0; j < COMBAT_HELP_COUNT; j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCombatWindowHelp[j].Rollover = row[0];
        gCombatWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Combat Options");
    for (j = 0; j < HELP_ROWS(gCombatOptionsHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCombatOptionsHelp[j].Rollover = row[0];
        gCombatOptionsHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "View Army");
    for (j = 0; j < HELP_ROWS(gViewArmyHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gViewArmyHelp[j].Rollover = row[0];
        gViewArmyHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Spell Book");
    for (j = 0; j < HELP_ROWS(gSpellbookHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSpellbookHelp[j].Rollover = row[0];
        gSpellbookHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "CampaignBrief");
    for (j = 0; j < HELP_ROWS(gCampaignBriefHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCampaignBriefHelp[j].Rollover = row[0];
        gCampaignBriefHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "CampaignWindow");
    for (j = 0; j < HELP_ROWS(gCampaignWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCampaignWindowHelp[j].Rollover = row[0];
        gCampaignWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Recruit");
    for (j = 0; j < HELP_ROWS(gRecruitHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gRecruitHelp[j].Rollover = row[0];
        gRecruitHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Multiplayer");
    for (j = 0; j < HELP_ROWS(gMPHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMPHelp[j].Rollover = row[0];
        gMPHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sacrifice Window");
    for (j = 0; j < SACRIFICE_HELP_COUNT; j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSacrificeWindowHelp[j].Rollover = row[0];
        gSacrificeWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Skeleton Transformer");
    for (j = 0; j < TRANSFORMER_HELP_COUNT; j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gTransformerWindowHelp[j].Rollover = row[0];
        gTransformerWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Trade Window");
    for (j = 0; j < HELP_ROWS(gResourceWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gResourceWindowHelp[j].Rollover = row[0];
        gResourceWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Give Resource Window");
    for (j = 0; j < HELP_ROWS(gGiveResourceWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gGiveResourceWindowHelp[j].Rollover = row[0];
        gGiveResourceWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Buy Artifact Window");
    for (j = 0; j < HELP_ROWS(gBuyArtifactWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gBuyArtifactWindowHelp[j].Rollover = row[0];
        gBuyArtifactWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sell Artifact Window");
    for (j = 0; j < HELP_ROWS(gSellArtifactWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSellArtifactWindowHelp[j].Rollover = row[0];
        gSellArtifactWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sell Creature Window");
    for (j = 0; j < HELP_ROWS(gSellCreatureWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSellCreatureWindowHelp[j].Rollover = row[0];
        gSellCreatureWindowHelp[j].RightClick = row[1];
        i++;
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "University Window");
    for (j = 0; j < HELP_ROWS(gUniversityWindowHelp); j++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gUniversityWindowHelp[j].Rollover = row[0];
        gUniversityWindowHelp[j].RightClick = row[1];
        i++;
    }
    CheckSpreadsheetResource(*HelpText, i, 0,
        "Insert all data before this line. Do not alter or delete this line.");
    return true;
}

#undef HELP_ROWS

bool InitializeArrayText()
{
    int i;
    int j;

    ArrayText = ResourceManager::GetText(
        "Arraytxt.txt");
    if (!ArrayText)
        return false;

    i = 0;
    i++;
    CheckTextResource(*ArrayText, i, "gStatDesc");
    i++;
    for (j = 0; j < kNumPrimarySkills; j++) {
        gStatDesc[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gLuckText");
    i++;
    for (j = 0; j < 7; j++) {
        gLuckText[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gMoraleText");
    i++;
    for (j = 0; j < 7; j++) {
        gMoraleText[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gOwnedByColor");
    i++;
    for (j = 0; j < kNumPlayers; j++) {
        gOwnedByColor[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gMonthNames");
    i++;
    for (j = 0; j < 10; j++) {
        gMonthNames[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gWeekNames");
    i++;
    for (j = 0; j < 15; j++) {
        gWeekNames[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cLuckInfo");
    i++;
    for (j = 0; j < LUCK_TEXT_COUNT; j++) {
        cLuckInfo[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cMoraleInfo");
    i++;
    for (j = 0; j < MORALE_TEXT_COUNT; j++) {
        cMoraleInfo[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cNewTurn");
    i++;
    for (j = 0; j < 8; j++) {
        cNewTurn[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cMapSize");
    i++;
    for (j = 0; j < MAP_SIZE_COUNT; j++) {
        cMapSize[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cDifficulty");
    i++;
    for (j = 0; j < GAME_DIFFICULTY_COUNT; j++) {
        cDifficulty[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cDirections");
    i++;
    for (j = 0; j < DIRECTION_TEXT_CENTER + 1; j++) {
        cDirections[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cRumourTerrainDescriptions");
    i++;
    for (j = 0; j < kNumTerrainTypes; j++) {
        cRumourTerrainDescriptions[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "cPersonality");
    i++;
    for (j = 0; j < 4; j++) {
        cPersonality[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gArmySizeNames");
    i++;
    for (j = 0; j < ARMY_SIZE_CATEGORY_COUNT; j++) {
        int k;

        for (k = 0; k < ARMY_SIZE_NAME_SET_COUNT; k++) {
            gArmySizeNames[j][k] = ArrayText->GetText(i);
            i++;
        }
    }
    CheckTextResource(*ArrayText, i, "const_wise_tree_price_text");
    i++;
    for (j = 0; j < 3; j++) {
        const_wise_tree_price_text[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "HumanCPU");
    i++;
    for (j = 0; j < PLAYER_SLOT_LABEL_COUNT; j++) {
        HumanCPU[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "HandiText");
    i++;
    for (j = 0; j < NEW_MAP_HANDICAP_COUNT; j++) {
        HandiText[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "AGRText");
    i++;
    for (j = 0; j < 3; j++) {
        AGRText[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "gTownTypeNames");
    i++;
    for (j = 0; j < kNumTownTypes + 1; j++) {
        gTownTypeNames[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "NewLoadSave");
    i++;
    for (j = 0; j < 3; j++) {
        NewLoadSaveText[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "Army Speed Names");
    i++;
    for (j = 0; j < 21; j++) {
        gSpeedNames[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "Town Size Names");
    i++;
    for (j = 0; j < HALL_FRAME_COUNT; j++) {
        gTownSizeNames[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i, "Moat Names");
    i++;
    for (j = 0; j < kNumTownTypes; j++) {
        g_moatAttackMessages[j] = ArrayText->GetText(i);
        i++;
    }
    CheckTextResource(*ArrayText, i,
        "Insert all data before this line. Do not alter or delete this line.");
    return true;
}

// A language switch has given the cached text resources the new language.
// Point the tables at their rows again. The high score defaults are not
// put into the score lists again: those belong to the player.
void RebindText()
{
    InitializeGeneralText();
    InitializeCustomCampaignText();
    InitializeMineEventText();
    InitializeCampaignRegionNames();
    if (HighScoreDefaults)
        BindHighScoreDefaults();
    InitializeTerrainNames();
    InitializeAdvObjNames();
    InitializeResourceNames();
    InitializeMineNames();
    InitializePlayerColors();
    InitializePrimaryStatNames();
    InitializeSecondarySkillLevelNames();
    InitializeNeutralBuildingText();
    InitializeSpecialBuildingText();
    InitializeDwellingText();
    InitializeTownNameText();
    InitializeHeroBioText();
    InitializeCastleText();
    InitializeTavernText();
    InitializeHallText();
    InitializeTownText();
    InitializeOverviewText();
    InitializeHeroText();
    InitializeCampaignDialogText();
    InitializeCreditsText();
    InitializeBorderGuardColorsText();
    InitializeHelpText();
    InitializeArrayText();
}
