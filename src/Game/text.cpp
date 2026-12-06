#include <ctype.h>

#include "text.h"

#include "exec.h"
#include "hiscore.h"
#include "objnames.h"
#include "primaryskill.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "terrain_type.h"
#include "textresource.h"
#include "town_type.h"

// --- the resource holders and destination tables the loaders below
// write. Every address is read off the loader that stores through it.

// The owning site is named in the comment above each such definition.

TTextResource* ResourceNames;

const char* gStatNames[kNumPrimarySkills];

const TTextResource* MineNames;

const char* gSpecialBuildingNames[10][11];

const TTextResource* HeroBioText;

const char* custom_camp_rclick[67];

TSpreadsheetResource* CampaignRegionNames;

const char* cCastleInfo[7];

const char* cCampaignDialog[24];

const char* gAbbSecondarySkillLevels[3];

const TTextResource* GameText;

const char* cTownCommand[35];

const char* gMineEventText[8];

const char* cTavernInfo[8];

TSpreadsheetResource* CampaignDialog;

const char* gResourceNames[8];

const char* gTerrainNames[kNumTerrainTypes];

const TTextResource* HallText;

char* gHighScoreCampaignDefault[11][4];

TTextResource* mine_event_text;

const TSpreadsheetResource* SpecialBuildingText;

const char* gTownNames[kNumTownTypes][16];

const TSpreadsheetResource* DwellingText;

TTextResource* g_tentColorText;

const TTextResource* TownText;

const char* gDwellingNames[10][14];

const char* gNeutralBuildingNames[19];

const TSpreadsheetResource* NeutralBuildingText;

const char* gHeroBio[163];

const char* gDwellingInfo[10][14];

const TTextResource* PrimaryStatNames;

const TTextResource* AdvObjNames;

const TTextResource* custom_camp_text;

const char* cHallInfo[10];

const TTextResource* CreditsText;

const char* gMineDescriptions[8];

const TTextResource* PlayerColors;

const char* gBorderGuardColors[8];

const TTextResource* OVText;

const char* gSecondarySkillLevels[3];

const char* Credits[2];

const TTextResource* CastleText;

TTextResource* TerrainNames;

const TTextResource* HeroText;

const TSpreadsheetResource* HighScoreDefaults;

const char* gBuildingInfoSpecial[10][11];

const char* gQuickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];

const TSpreadsheetResource* TownNameText;

const TTextResource* TavernText;

const char* gColors[kNumPlayers];

const char* cBuildingInfoNeutral[28];

// Indices 0..1 and 3..5 are the two title groups, 6..7 describe the
// overview selector buttons, 8..10 their right-click help, 11..12 their
// rollover text, and 13..15 describe the three hero-artifact pages on
// rollover. Complete accesses all sixteen cells.
const char* cOverviewText[16];

const TTextResource* SecondarySkillLevelNames;

char* gHighScoreStandardDefault[11][4];

const char* gCampaignRegionNames[23];

const char* cHeroScreen[33];
// Help.txt tables share storage with every window that consumes them.

THelpText gSpellbookHelp[11];

THelpText gGiveResourceWindowHelp[5];

THelpText gCombatOptionsHelp[39];

THelpText gAdventureWindowHelp[27];

THelpText gResourceWindowHelp[6];

THelpText gCampaignBriefHelp[62];

THelpText gCampaignWindowHelp[24];

THelpText gAdventureOptionsHelp[7];

THelpText gMultiSelectionHelp[25];

THelpText gSacrificeWindowHelp[20];

THelpText gCombatWindowHelp[11];

THelpText gNewGameHelp[5];

THelpText gMainMenuHelp[5];

THelpText gSellArtifactWindowHelp[5];

THelpText gSingleSelectionHelp[245];

THelpText gViewArmyHelp[15];

const TSpreadsheetResource* HelpText;

THelpText gRecruitHelp[3];

THelpText gSystemOptionsHelp[48];

THelpText gMPHelp[8];

THelpText gTransformerWindowHelp[3];

THelpText gBuyArtifactWindowHelp[5];

THelpText gUniversityWindowHelp[4];

THelpText gSellCreatureWindowHelp[5];

const char* cLuckInfo[25];

const char* gLuckText[7];

const char* cMoraleInfo[42];

const char* gOwnedByColor[kNumPlayers];

const char* gArmySizeNames[9][3];

const char* cDirections[9];

const char* gSpeedNames[21];

const char* cRumourTerrainDescriptions[10];

// Nine entries, indexed by TOWN TYPE, consumed as a message: that is the
// moat attacker line per faction, and no border-guard consumer reads the
// array at all. Name is still an invention (cmbtmgr.h declares the same
// datum under it).
const char* g_moatDamageMessages[kNumTownTypes];

const char* AGRText[3];

const char* gMoraleText[7];

const TTextResource* ArrayText;

const char* gTownSizeNames[4];

const char* const_wise_tree_price_text[3];

const char* gTownTypeNames[10];

const char* gStatDesc[kNumPrimarySkills];

const char* gWeekNames[15];

const char* cPersonality[4];

const char* cNewTurn[8];

const char* cDifficulty[5];

const char* HandiText[3];

const char* gMonthNames[10];

const char* cMapSize[4];

const char* HumanCPU[3];

const char* NewLoadSaveText[3];

static void CheckTextResource(const TTextResource&, int, const char*)
{
}

static void CheckSpreadsheetResource(const TSpreadsheetResource&, int, int,
                                     const char*)
{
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
    for (int i = 0; i < 8; i++)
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

bool InitializeHighScoreDefaults()
{
    HighScoreDefaults = ResourceManager::GetSpreadsheet(
        "CampHigh.txt");
    if (!HighScoreDefaults)
        return false;
    int i;
    for (i = 0; i < 11; i++) {
        gHighScoreStandardDefault[i][0] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 1));
        gHighScoreStandardDefault[i][1] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 2));
        gHighScoreStandardDefault[i][2] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 3));
        gHighScoreStandardDefault[i][3] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 1, 4));
    }
    for (i = 0; i < 11; i++) {
        gHighScoreCampaignDefault[i][0] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 1));
        gHighScoreCampaignDefault[i][1] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 2));
        gHighScoreCampaignDefault[i][2] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 3));
        gHighScoreCampaignDefault[i][3] = const_cast<char*>(HighScoreDefaults->GetSpreadsheet(i + 13, 4));
    }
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
    for (int i = 0; i < 8; i++)
        gResourceNames[i] = ResourceNames->GetText(i);
    return true;
}

bool InitializeMineNames()
{
    MineNames = ResourceManager::GetText(
        "minename.txt");
    if (!MineNames)
        return false;
    for (int i = 0; i < 8; i++)
        gMineDescriptions[i] = MineNames->GetText(i);
    return true;
}

bool InitializePlayerColors()
{
    PlayerColors = ResourceManager::GetText(
        "plcolors.txt");
    if (!PlayerColors)
        return false;
    for (int i = 0; i < 8; i++) {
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
    SecondarySkillLevelNames = ResourceManager::GetText(
        "skilllev.txt");
    if (!SecondarySkillLevelNames)
        return false;
    for (int i = 0; i < 3; i++)
        gSecondarySkillLevels[i] = SecondarySkillLevelNames->GetText(i);
    for (int j = 0; j < 3; j++)
        gAbbSecondarySkillLevels[j] = SecondarySkillLevelNames->GetText(j + 3);
    return true;
}

bool InitializeNeutralBuildingText()
{
    NeutralBuildingText = ResourceManager::GetSpreadsheet(
        "bldgneut.txt");
    if (!NeutralBuildingText)
        return false;
    for (int i = 0; i < 19; i++) {
        if (NeutralBuildingText->GetNumberOfColumns(i) > 1)
            gNeutralBuildingNames[i] = NeutralBuildingText->GetSpreadsheet(i, 0);
        else
            gNeutralBuildingNames[i] = "";
    }
    for (int j = 0; j < 28; j++) {
        if (NeutralBuildingText->GetNumberOfColumns(j) > 1)
            cBuildingInfoNeutral[j] = NeutralBuildingText->GetSpreadsheet(j, 1);
        else
            cBuildingInfoNeutral[j] = "";
    }
    return true;
}

bool InitializeSpecialBuildingText()
{
    SpecialBuildingText = ResourceManager::GetSpreadsheet(
        "bldgspec.txt");
    if (!SpecialBuildingText)
        return false;
    int n = 0;
    for (int faction = 0; faction < 10; faction++) {
        for (int slot = 0; slot < 11; slot++) {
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
    for (int faction = 0; faction < 10; faction++) {
        for (int slot = 0; slot < 14; slot++) {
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
        for (int slot = 0; slot < 16; slot++) {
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

bool InitializeHeroBioText()
{
    HeroBioText = ResourceManager::GetText(
        "HeroBios.txt");
    if (!HeroBioText)
        return false;
    for (int i = 0; i < 163; i++)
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
    for (int i = 0; i < 33; i++)
        cHeroScreen[i] = HeroText->GetText(i);
    return true;
}

bool InitializeCampaignDialogText()
{
    CampaignDialog = ResourceManager::GetSpreadsheet(
        "CampDiag.txt");
    if (!CampaignDialog)
        return false;
    for (int i = 0; i < 24; i++)
        cCampaignDialog[i] = CampaignDialog->GetRow(i)[1];
    return true;
}

bool InitializeCreditsText()
{
    CreditsText = ResourceManager::GetText(
        "Credits.txt");
    if (!CreditsText)
        return false;
    Credits[0] = CreditsText->GetText(CREDITS_TEXT_STAFF);
    Credits[1] = CreditsText->GetText(CREDITS_TEXT_LEGAL);
    return true;
}

bool initializeTentColorText()
{
    g_tentColorText = ResourceManager::GetText(
        "TentColr.txt");
    if (!g_tentColorText)
        return false;
    for (int i = 0; i < 8; i++)
        gBorderGuardColors[i] = g_tentColorText->GetText(i);
    return true;
}

// Read each window's run of rollover/right-click text pairs in file order,
// skipping two rows between runs.
bool InitializeHelpText()
{
    int i;
    unsigned int j;

    HelpText = ResourceManager::GetSpreadsheet(
        "Help.txt");
    if (!HelpText)
        return false;

    i = 3;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Main Menu");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMainMenuHelp[j].Rollover = row[0];
        gMainMenuHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "New Game");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gNewGameHelp[j].Rollover = row[0];
        gNewGameHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Single Scenario Selection");
    for (j = 0; j < 245; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSingleSelectionHelp[j].Rollover = row[0];
        gSingleSelectionHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Multiplayer Selection");
    for (j = 0; j < 25; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMultiSelectionHelp[j].Rollover = row[0];
        gMultiSelectionHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Adventure Map Window");
    for (j = 0; j < 27; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gAdventureWindowHelp[j].Rollover = row[0];
        gAdventureWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "System Options");
    for (j = 0; j < 48; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSystemOptionsHelp[j].Rollover = row[0];
        gSystemOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Adventure Options");
    for (j = 0; j < 7; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gAdventureOptionsHelp[j].Rollover = row[0];
        gAdventureOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Combat Window");
    for (j = 0; j < 11; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCombatWindowHelp[j].Rollover = row[0];
        gCombatWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Combat Options");
    for (j = 0; j < 39; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCombatOptionsHelp[j].Rollover = row[0];
        gCombatOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "View Army");
    for (j = 0; j < 15; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gViewArmyHelp[j].Rollover = row[0];
        gViewArmyHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Spell Book");
    for (j = 0; j < 11; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSpellbookHelp[j].Rollover = row[0];
        gSpellbookHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "CampaignBrief");
    for (j = 0; j < 62; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCampaignBriefHelp[j].Rollover = row[0];
        gCampaignBriefHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "CampaignWindow");
    for (j = 0; j < 24; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gCampaignWindowHelp[j].Rollover = row[0];
        gCampaignWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Recruit");
    for (j = 0; j < 3; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gRecruitHelp[j].Rollover = row[0];
        gRecruitHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Multiplayer");
    for (j = 0; j < 8; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gMPHelp[j].Rollover = row[0];
        gMPHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sacrifice Window");
    for (j = 0; j < 20; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSacrificeWindowHelp[j].Rollover = row[0];
        gSacrificeWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Skeleton Transformer");
    for (j = 0; j < 3; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gTransformerWindowHelp[j].Rollover = row[0];
        gTransformerWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Trade Window");
    for (j = 0; j < 6; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gResourceWindowHelp[j].Rollover = row[0];
        gResourceWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Give Resource Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gGiveResourceWindowHelp[j].Rollover = row[0];
        gGiveResourceWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Buy Artifact Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gBuyArtifactWindowHelp[j].Rollover = row[0];
        gBuyArtifactWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sell Artifact Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSellArtifactWindowHelp[j].Rollover = row[0];
        gSellArtifactWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "Sell Creature Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gSellCreatureWindowHelp[j].Rollover = row[0];
        gSellCreatureWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    CheckSpreadsheetResource(*HelpText, i - 1, 0, "University Window");
    for (j = 0; j < 4; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            HelpText->GetRow(i);

        gUniversityWindowHelp[j].Rollover = row[0];
        gUniversityWindowHelp[j].RightClick = row[1];
    }
    CheckSpreadsheetResource(*HelpText, i, 0,
        "Insert all data before this line. Do not alter or delete this line.");
    return true;
}

bool InitializeArrayText()
{
    int i;
    int j;

    ArrayText = ResourceManager::GetText(
        "Arraytxt.txt");
    if (!ArrayText)
        return false;

    i = 2;
    CheckTextResource(*ArrayText, i - 1, "gStatDesc");
    for (j = 0; j < kNumPrimarySkills; j++, i++)
        gStatDesc[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gLuckText");
    for (j = 0; j < 7; j++, i++)
        gLuckText[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gMoraleText");
    for (j = 0; j < 7; j++, i++)
        gMoraleText[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gOwnedByColor");
    for (j = 0; j < 8; j++, i++)
        gOwnedByColor[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gMonthNames");
    for (j = 0; j < 10; j++, i++)
        gMonthNames[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gWeekNames");
    for (j = 0; j < 15; j++, i++)
        gWeekNames[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cLuckInfo");
    for (j = 0; j < 25; j++, i++)
        cLuckInfo[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cMoraleInfo");
    for (j = 0; j < 42; j++, i++)
        cMoraleInfo[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cNewTurn");
    for (j = 0; j < 8; j++, i++)
        cNewTurn[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cMapSize");
    for (j = 0; j < 4; j++, i++)
        cMapSize[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cDifficulty");
    for (j = 0; j < 5; j++, i++)
        cDifficulty[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cDirections");
    for (j = 0; j < 9; j++, i++)
        cDirections[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cRumourTerrainDescriptions");
    for (j = 0; j < 10; j++, i++)
        cRumourTerrainDescriptions[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "cPersonality");
    for (j = 0; j < 4; j++, i++)
        cPersonality[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gArmySizeNames");
    for (j = 0; j < 9; j++) {
        int k;

        for (k = 0; k < 3; i++, k++)
            gArmySizeNames[j][k] = ArrayText->GetText(i);
    }
    i++;
    CheckTextResource(*ArrayText, i - 1, "const_wise_tree_price_text");
    for (j = 0; j < 3; j++, i++)
        const_wise_tree_price_text[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "HumanCPU");
    for (j = 0; j < 3; j++, i++)
        HumanCPU[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "HandiText");
    for (j = 0; j < 3; j++, i++)
        HandiText[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "AGRText");
    for (j = 0; j < 3; j++, i++)
        AGRText[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "gTownTypeNames");
    for (j = 0; j < 10; j++, i++)
        gTownTypeNames[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "NewLoadSave");
    for (j = 0; j < 3; j++, i++)
        NewLoadSaveText[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "Army Speed Names");
    for (j = 0; j < 21; j++, i++)
        gSpeedNames[j] = ArrayText->GetText(i);
    i++;
    CheckTextResource(*ArrayText, i - 1, "Town Size Names");
    for (j = 0; j < 4; j++, i++)
        gTownSizeNames[j] = ArrayText->GetText(i);
    i++;
    for (j = 0; j < kNumTownTypes; j++, i++)
        g_moatDamageMessages[j] = ArrayText->GetText(i);
    return true;
}
