#include "va.h"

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

DATA(0x006a5328)
TTextResource* ResourceNames;

DATA(0x006a5390)
const char* gStatNames[kNumPrimarySkills];

DATA(0x006a53d0)
const TTextResource* MineNames;

DATA(0x006a53d4)
const char* gSpecialBuildingNames[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

DATA(0x006a57b8)
const TTextResource* HeroBioText;

DATA(0x006a58b8)
const char* custom_camp_rclick[67];

DATA(0x006a5c24)
TSpreadsheetResource* CampaignRegionNames;

DATA(0x006a5c28)
const char* cCastleInfo[7];

DATA(0x006a5cc0)
const char* cCampaignDialog[24];

DATA(0x006a5d4c)
const char* gAbbSecondarySkillLevels[kNumMasteries];

DATA(0x006a5d5c)
const TTextResource* GameText;

// InitializeTownText takes the first 35 of the 36 entries in TCommand.txt.
// The last pointer stays null.
DATA(0x006a5d84)
const char* cTownCommand[36];

DATA(0x006a5e20)
const char* gMineEventText[ABANDONED + 1];

DATA(0x006a5e40)
const char* cTavernInfo[8];

DATA(0x006a5e60)
TSpreadsheetResource* CampaignDialog;

// Restypes.txt lists seven resources followed by Abandoned for mines.
DATA(0x006a5e64)
const char* gResourceNames[ABANDONED + 1];

DATA(0x006a5e84)
const char* gTerrainNames[kNumTerrainTypes];

DATA(0x006a5eac)
const TTextResource* HallText;

DATA(0x006a5ecc)
char* gHighScoreCampaignDefault[SCORE_ROWS][4];

DATA(0x006a5f7c)
TTextResource* mine_event_text;

DATA(0x006a6040)
const TSpreadsheetResource* SpecialBuildingText;

DATA(0x006a6288)
const TSpreadsheetResource* DwellingText;

// Each town type has sixteen possible names.
DATA(0x006a6048)
const char* gTownNames[kNumTownTypes][TOWN_NAMES_PER_FACTION];

DATA(0x006a628c)
TTextResource* g_keymasterTentColorTable;

DATA(0x006a6290)
const TTextResource* TownText;

DATA(0x006a62a8)
const char* gDwellingNames[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

DATA(0x006a64e4)
const char* gNeutralBuildingNames[NEUTRAL_BUILDING_NAME_COUNT];

DATA(0x006a6568)
const TSpreadsheetResource* NeutralBuildingText;

DATA(0x006a66d8)
const char* gHeroBio[kNumHeroPortraits];

DATA(0x006a69c4)
const char* gDwellingInfo[kNumTownTypes + 1][TOWN_DWELLING_SLOTS];

DATA(0x006a6bf4)
const TTextResource* PrimaryStatNames;

DATA(0x006a6c48)
const TTextResource* AdvObjNames;

DATA(0x006a6c78)
const TTextResource* custom_camp_text;

DATA(0x006a7428)
const char* cHallInfo[10];

DATA(0x006a7450)
const TTextResource* CreditsText;

DATA(0x006a74d0)
const char* gMineDescriptions[ABANDONED + 1];

DATA(0x006a751c)
const TTextResource* PlayerColors;

DATA(0x006a7520)
const char* gBorderGuardColors[KEY_COLOR_COUNT];

DATA(0x006a7550)
const TTextResource* OVText;

DATA(0x006a7570)
const char* gSecondarySkillLevels[kNumMasteries];

DATA(0x006a7700)
const char* Credits[2];

DATA(0x006a7708)
const TTextResource* CastleText;

DATA(0x006a770c)
TTextResource* TerrainNames;

DATA(0x006a77c8)
const TTextResource* HeroText;

DATA(0x006a77e8)
const TSpreadsheetResource* HighScoreDefaults;

DATA(0x006a780c)
const char* gBuildingInfoSpecial[kNumTownTypes + 1][SPECIAL_BUILDING_TEXT_ROWS];

DATA(0x006a79ec)
const char* gQuickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];

DATA(0x006a7d8c)
const TSpreadsheetResource* TownNameText;

DATA(0x006a7d90)
const TTextResource* TavernText;

DATA(0x006a7df8)
const char* gColors[kNumPlayers];

DATA(0x006a7e24)
const char* cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes];

// Rows 0..5 are the hero and town headings. Rows 6..10 give right-click
// help for Heroes, Towns and the three artifact pages. Rows 11..15 give
// the rollover text for the same buttons.
DATA(0x006a7ec0)
const char* cOverviewText[16];

DATA(0x006a7f00)
const TTextResource* SecondarySkillLevelNames;

DATA(0x006a7f08)
char* gHighScoreStandardDefault[SCORE_ROWS][4];

DATA(0x006a7fb8)
const char* gCampaignRegionNames[23];

DATA(0x006a8014)
const char* cHeroScreen[HERO_TEXT_COUNT];

// The help tables share the Help.txt spreadsheet. Each window uses one
// section of rollover and right-click text.

DATA(0x006a52d0)
THelpText gSpellbookHelp[11];

DATA(0x006a53a8)
THelpText gGiveResourceWindowHelp[5];

DATA(0x006a55a8)
THelpText gCombatOptionsHelp[39];

DATA(0x006a56e0)
THelpText gAdventureWindowHelp[27];

DATA(0x006a5868)
THelpText gResourceWindowHelp[6];

DATA(0x006a59c8)
THelpText gCampaignBriefHelp[62];

DATA(0x006a5f80)
THelpText gCampaignWindowHelp[24];

DATA(0x006a6530)
THelpText gAdventureOptionsHelp[7];

DATA(0x006a6570)
THelpText gMultiSelectionHelp[25];

DATA(0x006a6638)
THelpText gSacrificeWindowHelp[SACRIFICE_HELP_COUNT];

DATA(0x006a6968)
THelpText gCombatWindowHelp[COMBAT_HELP_COUNT];

DATA(0x006a6bf8)
THelpText gNewGameHelp[5];

DATA(0x006a6c20)
THelpText gMainMenuHelp[5];

DATA(0x006a6c50)
THelpText gSellArtifactWindowHelp[5];

DATA(0x006a6c80)
THelpText gSingleSelectionHelp[245];

DATA(0x006a7458)
THelpText gViewArmyHelp[15];

DATA(0x006a7518)
const TSpreadsheetResource* HelpText;

DATA(0x006a7558)
THelpText gRecruitHelp[3];

DATA(0x006a7580)
THelpText gSystemOptionsHelp[48];

DATA(0x006a7750)
THelpText gMPHelp[8];

DATA(0x006a77d0)
THelpText gTransformerWindowHelp[TRANSFORMER_HELP_COUNT];

DATA(0x006a7da8)
THelpText gBuyArtifactWindowHelp[5];

DATA(0x006a7dd8)
THelpText gUniversityWindowHelp[4];

DATA(0x006a7e98)
THelpText gSellCreatureWindowHelp[5];

// Arraytxt.txt supplies 24 groups of related strings.

DATA(0x006a532c)
const char* cLuckInfo[LUCK_TEXT_COUNT];

DATA(0x006a558c)
const char* gLuckText[7];

DATA(0x006a57bc)
const char* cMoraleInfo[MORALE_TEXT_COUNT];

DATA(0x006a5898)
const char* gOwnedByColor[kNumPlayers];

DATA(0x006a5bb8)
const char* gArmySizeNames[ARMY_SIZE_CATEGORY_COUNT][ARMY_SIZE_NAME_SET_COUNT];

DATA(0x006a5c48)
const char* cDirections[DIRECTION_TEXT_CENTER + 1];

DATA(0x006a5c6c)
const char* gSpeedNames[21];

DATA(0x006a5d24)
const char* cRumourTerrainDescriptions[kNumTerrainTypes];

// Moat damage messages name the obstacle for the defending town type.
//
// Evidence: combatManager at 0x469ecc indexes this array by town type
// and forwards the name to damage_message. The final Arraytxt section
// is called Moat Names. Border guards use TentColr.txt separately.
DATA(0x006a5d60)
const char* g_moatAttackMessages[kNumTownTypes];

DATA(0x006a5e14)
const char* AGRText[3];

DATA(0x006a5eb0)
const char* gMoraleText[7];

DATA(0x006a6044)
const TTextResource* ArrayText;

DATA(0x006a6294)
const char* gTownSizeNames[HALL_FRAME_COUNT];

DATA(0x006a64d8)
const char* const_wise_tree_price_text[3];

DATA(0x006a74f0)
const char* gTownTypeNames[kNumTownTypes + 1];

DATA(0x006a7540)
const char* gStatDesc[kNumPrimarySkills];

DATA(0x006a7710)
const char* gWeekNames[15];

DATA(0x006a7794)
const char* cPersonality[4];

DATA(0x006a77a8)
const char* cNewTurn[8];

DATA(0x006a77ec)
const char* cDifficulty[GAME_DIFFICULTY_COUNT];

DATA(0x006a7800)
const char* HandiText[NEW_MAP_HANDICAP_COUNT];

DATA(0x006a79c4)
const char* gMonthNames[10];

DATA(0x006a7d94)
const char* cMapSize[MAP_SIZE_COUNT];

DATA(0x006a7e18)
const char* HumanCPU[PLAYER_SLOT_LABEL_COUNT];

DATA(0x006a8098)
const char* NewLoadSaveText[3];

// Dead in retail (debug build only; SoD 3.1 /Od 0x6c82a0, unconfirmed in
// Complete): the two text checks use these headers to report changes
// to the section headings.
#ifdef _DEBUG
#include <strstream>
#include "kbwin.h"
#endif

// Dead in retail (debug build only; SoD 3.1 /Od 0x6c82a0, unconfirmed in
// Complete): compare the line with the expected section heading.
DC_ADDRESS(0x160ff4, 0x4)
OD_ADDRESS(0x6c82a0, 0x1be)
DC_LOC(49, 25)  // DC stub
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
        MessageBoxA(hwndApp, message.str(), "CheckTextResource", MB_OK);
        message.freeze(false);
    }
#endif
}

// Dead in retail (debug build only; SoD 3.1 /Od 0x6c7460, unconfirmed in
// Complete): compare the spreadsheet cell with the expected heading.
DC_ADDRESS(0x160ff8, 0x4)
OD_ADDRESS(0x6c7460, 0x1fa)
DC_LOC(86, 25)  // DC stub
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
        MessageBoxA(hwndApp, message.str(), "CheckSpreadsheetResource", MB_OK);
        message.freeze(false);
    }
#endif
}

VA(0x005b90f0, 0x19)
DC_ADDRESS(0x160ffc, 0x20)
MAC_ADDRESS(0x1ad3c0, 0x44)
OD_ADDRESS(0x6c5330, 0x2e)
DC_LOC(116, 3)
bool InitializeGeneralText()
{
    GameText = ResourceManager::GetText(
        DATA_COMPGEN(0x006885fc, generalTextName, "genrltxt.txt"));
    return GameText != NULL;
}

VA(0x005b9110, 0x3d)
DC_ADDRESS(0x16101c, 0x4c)
MAC_ADDRESS(0x1ad404, 0xa4)
OD_ADDRESS(0x6c5370, 0x64)
DC_LOC(125, 12)
bool InitializeCustomCampaignText()
{
    custom_camp_text = ResourceManager::GetText(
        DATA_COMPGEN(0x0068860c, campaignButtonTextName, "campbttn.txt"));
    if (!custom_camp_text)
        return false;
    for (int i = 1; i <= 67; i++)
        custom_camp_rclick[i - 1] = custom_camp_text->GetText(i);
    return true;
}

VA(0x005b9150, 0x30)
DC_ADDRESS(0x161068, 0xa4)
MAC_ADDRESS(0x1ad4a8, 0xa0)
OD_ADDRESS(0x6c53f0, 0x64)
DC_LOC(143, 12)
bool InitializeMineEventText()
{
    mine_event_text = ResourceManager::GetText(
        DATA_COMPGEN(0x0068861c, mineEventTextName, "mineevnt.txt"));
    if (!mine_event_text)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gMineEventText[i] = mine_event_text->GetText(i);
    return true;
}

VA(0x005b9180, 0x43)
DC_ADDRESS(0x16110c, 0x4e)
MAC_ADDRESS(0x1ad548, 0xa4)
OD_ADDRESS(0x6c5470, 0x69)
DC_LOC(160, 12)
bool InitializeCampaignRegionNames()
{
    CampaignRegionNames = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0068862c, campaignRegionsName, "regions.txt"));
    if (!CampaignRegionNames)
        return false;
    for (int i = 0; i < 23; i++)
        gCampaignRegionNames[i] = CampaignRegionNames->GetSpreadsheet(i + 1, 0);
    return true;
}

VA(0x005b91d0, 0xd0)
DC_ADDRESS(0x16115c, 0xd4)
MAC_ADDRESS(0x1ad5ec, 0x1f0)
OD_ADDRESS(0x6c5500, 0x181)
DC_LOC(179, 28)
bool InitializeHighScoreDefaults()
{
    HighScoreDefaults = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688638, highScoreDefaultsName, "CampHigh.txt"));
    if (!HighScoreDefaults)
        return false;
    // CampHigh.txt stores the standard scores in rows 1..11 and
    // the campaign scores in rows 13..23.
    int i;
    for (i = 0; i < SCORE_ROWS; i++) {
        gHighScoreStandardDefault[i][0] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 1));
        gHighScoreStandardDefault[i][1] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 2));
        gHighScoreStandardDefault[i][2] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 3));
        gHighScoreStandardDefault[i][3] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 4));
    }
    for (i = 0; i < SCORE_ROWS; i++) {
        gHighScoreCampaignDefault[i][0] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 1));
        gHighScoreCampaignDefault[i][1] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 2));
        gHighScoreCampaignDefault[i][2] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 3));
        gHighScoreCampaignDefault[i][3] =
            const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 4));
    }
    gpHighScoreManager->ResetHighScores();
    return true;
}

VA(0x005b92a0, 0x30)
DC_ADDRESS(0x161230, 0x4a)
MAC_ADDRESS(0x1ad7dc, 0xa0)
OD_ADDRESS(0x6c56f0, 0x64)
DC_LOC(213, 12)
bool InitializeTerrainNames()
{
    TerrainNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688648, terrainNamesName, "terrname.txt"));
    if (!TerrainNames)
        return false;
    for (int i = 0; i < kNumTerrainTypes; i++)
        gTerrainNames[i] = TerrainNames->GetText(i);
    return true;
}

VA(0x005b92d0, 0x33)
DC_ADDRESS(0x16127c, 0x4a)
MAC_ADDRESS(0x1ad87c, 0xa0)
OD_ADDRESS(0x6c5770, 0x67)
DC_LOC(231, 12)
bool InitializeAdvObjNames()
{
    AdvObjNames = ResourceManager::GetText(
        DATA_COMPGEN(0x006604b4, advObjNamesName, "objnames.txt"));
    if (!AdvObjNames)
        return false;
    for (int i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; i++)
        gQuickViewText[i] = AdvObjNames->GetText(i);
    return true;
}

VA(0x005b9310, 0x30)
DC_ADDRESS(0x1612c8, 0x4a)
MAC_ADDRESS(0x1ad91c, 0xa0)
OD_ADDRESS(0x6c57f0, 0x64)
DC_LOC(249, 12)
bool InitializeResourceNames()
{
    ResourceNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688658, resourceNamesName, "restypes.txt"));
    if (!ResourceNames)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gResourceNames[i] = ResourceNames->GetText(i);
    return true;
}

VA(0x005b9340, 0x30)
DC_ADDRESS(0x161314, 0x4a)
MAC_ADDRESS(0x1ad9bc, 0xa0)
OD_ADDRESS(0x6c5870, 0x64)
DC_LOC(267, 12)
bool InitializeMineNames()
{
    MineNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688668, mineNamesName, "minename.txt"));
    if (!MineNames)
        return false;
    for (int i = 0; i < ABANDONED + 1; i++)
        gMineDescriptions[i] = MineNames->GetText(i);
    return true;
}

VA(0x005b9370, 0x48)
DC_ADDRESS(0x161360, 0xc6)
MAC_ADDRESS(0x1ada5c, 0xb4)
OD_ADDRESS(0x6c58f0, 0x7e)
DC_LOC(285, 16)
bool InitializePlayerColors()
{
    PlayerColors = ResourceManager::GetText(
        DATA_COMPGEN(0x00688678, playerColorsName, "plcolors.txt"));
    if (!PlayerColors)
        return false;
    for (int i = 0; i < kNumPlayers; i++) {
        char* color = const_cast<char*>(PlayerColors->GetText(i));
        *color = static_cast<char>(toupper(*color));
        gColors[i] = color;
    }
    return true;
}

VA(0x005b93c0, 0x30)
DC_ADDRESS(0x161428, 0x4a)
MAC_ADDRESS(0x1adb10, 0xa0)
OD_ADDRESS(0x6c5990, 0x64)
DC_LOC(308, 12)
bool InitializePrimaryStatNames()
{
    PrimaryStatNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688688, primaryStatNamesName, "priskill.txt"));
    if (!PrimaryStatNames)
        return false;
    for (int i = 0; i < kNumPrimarySkills; i++)
        gStatNames[i] = PrimaryStatNames->GetText(i);
    return true;
}

VA(0x005b93f0, 0x55)
DC_ADDRESS(0x161474, 0x6e)
MAC_ADDRESS(0x1adbb0, 0xdc)
OD_ADDRESS(0x6c5a10, 0x9a)
DC_LOC(328, 18)
bool InitializeSecondarySkillLevelNames()
{
    int i;

    SecondarySkillLevelNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688698, skillLevelNamesName, "skilllev.txt"));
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
VA(0x005b9450, 0x8f)
DC_ADDRESS(0x1614e4, 0xa8)
MAC_ADDRESS(0x1adc8c, 0x13c)
OD_ADDRESS(0x6c5ad0, 0xe6)
DC_LOC(353, 20)
bool InitializeNeutralBuildingText()
{
    int i;

    NeutralBuildingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886a8, neutralBuildingTextName, "bldgneut.txt"));
    if (!NeutralBuildingText)
        return false;
    for (i = 0; i < NEUTRAL_BUILDING_NAME_COUNT; i++) {
        if (NeutralBuildingText->GetNumberOfColumns(i) > 1)
            gNeutralBuildingNames[i] = NeutralBuildingText->GetSpreadsheet(i, 0);
        else
            gNeutralBuildingNames[i] = DATA_COMPGEN(0x00691210, textEmptyText, "");
    }
    for (i = 0; i < NEUTRAL_BUILDING_NAME_COUNT + kNumTownTypes; i++) {
        if (NeutralBuildingText->GetNumberOfColumns(i) > 1)
            cBuildingInfoNeutral[i] = NeutralBuildingText->GetSpreadsheet(i, 1);
        else
            cBuildingInfoNeutral[i] = DATA_COMPGEN(0x00691210, textEmptyText, "");
    }
    return true;
}

// Special buildings and dwellings each have a tenth group of generic
// labels after the nine town types.
VA(0x005b94e0, 0x8d)
DC_ADDRESS(0x16158c, 0x10c)
MAC_ADDRESS(0x1addc8, 0x118)
OD_ADDRESS(0x6c5c30, 0x106)
DC_LOC(380, 24)
bool InitializeSpecialBuildingText()
{
    SpecialBuildingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886b8, specialBuildingTextName, "bldgspec.txt"));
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
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
                gBuildingInfoSpecial[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            }
            n++;
        }
    }
    return true;
}

VA(0x005b9570, 0x90)
DC_ADDRESS(0x161698, 0xae)
MAC_ADDRESS(0x1adee0, 0x118)
OD_ADDRESS(0x6c5d80, 0x105)
DC_LOC(411, 24)
bool InitializeDwellingText()
{
    DwellingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886c8, dwellingTextName, "dwelling.txt"));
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
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
                gDwellingInfo[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            }
            n++;
        }
    }
    return true;
}

VA(0x005b9600, 0x73)
DC_ADDRESS(0x161748, 0x8e)
MAC_ADDRESS(0x1adff8, 0xdc)
OD_ADDRESS(0x6c5ed0, 0xc2)
DC_LOC(441, 18)
bool InitializeTownNameText()
{
    TownNameText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886d8, townNameTextName, "townname.txt"));
    if (!TownNameText)
        return false;
    int n = 0;
    for (int faction = 0; faction < kNumTownTypes; faction++) {
        for (int slot = 0; slot < TOWN_NAMES_PER_FACTION; slot++) {
            if (TownNameText->GetNumberOfColumns(n) > 0)
                gTownNames[faction][slot] = TownNameText->GetSpreadsheet(n, 0);
            else
                gTownNames[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            n++;
        }
    }
    return true;
}

// The biography file includes seven extra entries for portraits beyond
// the playable hero list.
VA(0x005b9680, 0x33)
DC_ADDRESS(0x1617d8, 0x4a)
MAC_ADDRESS(0x1ae0d4, 0xa0)
OD_ADDRESS(0x6c5fd0, 0x67)
DC_LOC(465, 10)
bool InitializeHeroBioText()
{
    HeroBioText = ResourceManager::GetText(
        DATA_COMPGEN(0x006886e8, heroBioTextName, "HeroBios.txt"));
    if (!HeroBioText)
        return false;
    for (int i = 0; i < int(kNumHeroPortraits); i++)
        gHeroBio[i] = HeroBioText->GetText(i);
    return true;
}

VA(0x005b96c0, 0x30)
DC_ADDRESS(0x161824, 0x4a)
MAC_ADDRESS(0x1ae174, 0xa0)
OD_ADDRESS(0x6c6050, 0x64)
DC_LOC(481, 9)
bool InitializeCastleText()
{
    CastleText = ResourceManager::GetText(
        DATA_COMPGEN(0x006886f8, castleTextName, "CastInfo.txt"));
    if (!CastleText)
        return false;
    for (int i = 0; i < 7; i++)
        cCastleInfo[i] = CastleText->GetText(i);
    return true;
}

VA(0x005b96f0, 0x30)
DC_ADDRESS(0x161870, 0x4a)
MAC_ADDRESS(0x1ae214, 0xa0)
OD_ADDRESS(0x6c60d0, 0x64)
DC_LOC(496, 9)
bool InitializeTavernText()
{
    TavernText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688708, tavernTextName, "TvrnInfo.txt"));
    if (!TavernText)
        return false;
    for (int i = 0; i < 8; i++)
        cTavernInfo[i] = TavernText->GetText(i);
    return true;
}

VA(0x005b9720, 0x30)
DC_ADDRESS(0x1618bc, 0xae)
MAC_ADDRESS(0x1ae2b4, 0xa0)
OD_ADDRESS(0x6c6150, 0x64)
DC_LOC(511, 9)
bool InitializeHallText()
{
    HallText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688718, hallTextName, "HallInfo.txt"));
    if (!HallText)
        return false;
    for (int i = 0; i < 10; i++)
        cHallInfo[i] = HallText->GetText(i);
    return true;
}

VA(0x005b9750, 0x33)
DC_ADDRESS(0x16196c, 0x4a)
MAC_ADDRESS(0x1ae354, 0xa0)
OD_ADDRESS(0x6c61d0, 0x64)
DC_LOC(526, 9)
bool InitializeTownText()
{
    TownText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688728, townTextName, "TCommand.txt"));
    if (!TownText)
        return false;
    for (int i = 0; i < 35; i++)
        cTownCommand[i] = TownText->GetText(i);
    return true;
}

VA(0x005b9790, 0x30)
DC_ADDRESS(0x1619b8, 0x4a)
MAC_ADDRESS(0x1ae3f4, 0xa0)
OD_ADDRESS(0x6c6250, 0x64)
DC_LOC(541, 9)
bool InitializeOverviewText()
{
    OVText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688738, overviewTextName, "Overview.txt"));
    if (!OVText)
        return false;
    for (int i = 0; i < 16; i++)
        cOverviewText[i] = OVText->GetText(i);
    return true;
}

VA(0x005b97c0, 0x33)
DC_ADDRESS(0x161a04, 0x4a)
MAC_ADDRESS(0x1ae494, 0xa0)
OD_ADDRESS(0x6c62d0, 0x64)
DC_LOC(556, 9)
bool InitializeHeroText()
{
    HeroText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688748, heroTextName, "HeroScrn.txt"));
    if (!HeroText)
        return false;
    for (int i = 0; i < HERO_TEXT_COUNT; i++)
        cHeroScreen[i] = HeroText->GetText(i);
    return true;
}

VA(0x005b9800, 0x36)
DC_ADDRESS(0x161a50, 0x54)
MAC_ADDRESS(0x1ae534, 0xa8)
OD_ADDRESS(0x6c6350, 0x73)
DC_LOC(571, 12)
bool InitializeCampaignDialogText()
{
    CampaignDialog = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688758, campaignDialogName, "CampDiag.txt"));
    if (!CampaignDialog)
        return false;
    for (int i = 0; i < 24; i++) {
        const TSpreadsheetResource::TStringVector& row = CampaignDialog->GetRow(i);
        cCampaignDialog[i] = row[1];
    }
    return true;
}

VA(0x005b9840, 0x31)
DC_ADDRESS(0x161aa4, 0x40)
MAC_ADDRESS(0x1ae5dc, 0x84)
OD_ADDRESS(0x6c63e0, 0x55)
DC_LOC(590, 9)
bool InitializeCreditsText()
{
    enum ECreditsTextIndex {
        CREDITS_TEXT_STAFF = 1,
        CREDITS_TEXT_LEGAL = 2
    };

    CreditsText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688768, creditsTextName, "Credits.txt"));
    if (!CreditsText)
        return false;
    Credits[0] = CreditsText->GetText(CREDITS_TEXT_STAFF);
    Credits[1] = CreditsText->GetText(CREDITS_TEXT_LEGAL);
    return true;
}

// Evidence: the inferred signature matches the SoD jump for 0x6c6450.
VA(0x005b9880, 0x30)
MAC_ADDRESS(0x1ae660, 0xa0)
OD_ADDRESS(0x6c6450, 0x64)
bool InitializeBorderGuardColorsText()
{
    g_keymasterTentColorTable = ResourceManager::GetText(
        DATA_COMPGEN(0x00688774, tentColorTextName, "TentColr.txt"));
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
VA(0x005b98b0, 0x405)
DC_ADDRESS(0x161ae4, 0x822)
MAC_ADDRESS(0x1ae700, 0x830)
OD_ADDRESS(0x6c64d0, 0xc6e)
DC_LOC(641, 340)
bool InitializeHelpText()
{
    int i;
    unsigned int j;

    HelpText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688784, helpTextName, "Help.txt"));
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

VA(0x005b9cc0, 0x2BC)
DC_ADDRESS(0x162308, 0x608)
MAC_ADDRESS(0x1aef30, 0x6c0)
OD_ADDRESS(0x6c7710, 0x934)
DC_LOC(1010, 232)
bool InitializeArrayText()
{
    int i;
    int j;

    ArrayText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688790, arrayTextName, "Arraytxt.txt"));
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
