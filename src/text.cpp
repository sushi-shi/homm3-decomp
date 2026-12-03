#include "va.h"

#include <ctype.h>

#include "text.h"

#include "exec.h"
#include "hiscore.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "textresource.h"

// --- the resource holders and destination tables the loaders below
// write.  Every address is read off the retail loader that stores
// through it; every name is the Dreamcast text.obj global the same
// loader names (`homm3 dreamcast asm Initialize*`).  Element counts come
// from the RETAIL loop bounds, never from the Dreamcast build.

// A datum whose rva already carries a src DATA() claim in another TU is
// defined here WITHOUT one: the model allows a single claim per address
// and the claims stay at their owning sites. The owning site is named in
// the comment above each such definition.

DATA(0x006a5328)
TTextResource* g_resourceNamesResource;

DATA(0x006a5390)
const char* g_statNames[4];

DATA(0x006a53d0)
TTextResource* g_mineNames;

DATA(0x006a53d4)
const char* g_specialBuildingNames[10][11];

DATA(0x006a57b8)
TTextResource* g_heroBioText;

DATA(0x006a58b8)
const char* g_customCampRclick[67];

DATA(0x006a5c24)
TSpreadsheetResource* g_campaignRegionNamesResource;

DATA(0x006a5c28)
const char* g_castleInfo[7];

DATA(0x006a5cc0)
const char* g_campaignDialog[24];

DATA(0x006a5d4c)
const char* g_abbSecondarySkillLevels[3];

DATA(0x006a5d5c)
const TTextResource* g_generalText;

DATA(0x006a5d84)
const char* g_townCommand[35];

DATA(0x006a5e20)
const char* g_mineEventText[8];

DATA(0x006a5e40)
const char* g_tavernInfo[8];

DATA(0x006a5e60)
TSpreadsheetResource* g_campaignDialogResource;

// The seerhut consumer also identifies retail 0x006a5e64; this definition
// owns the full eight-pointer table, including the spare final cell.
DATA(0x006a5e64)
const char* g_resourceNames[8];

DATA(0x006a5e84)
const char* g_terrainNames[10];

DATA(0x006a5eac)
TTextResource* g_hallText;

DATA(0x006a5ecc)
char* g_highScoreCampaignDefault[11][4];

DATA(0x006a5f7c)
TTextResource* g_mineEventTextResource;

DATA(0x006a6040)
TSpreadsheetResource* g_specialBuildingText;

// Retail's writer (0x5b9647) and reader (0x4cad13) share this table,
// with sixteen pointers per faction. Keep its sole definition here.
DATA(0x006a6048)
const char* g_townNames[9][16];

DATA(0x006a6288)
TSpreadsheetResource* g_dwellingText;

DATA(0x006a628c)
TTextResource* g_tentColorText;

DATA(0x006a6290)
TTextResource* g_townText;

DATA(0x006a62a8)
const char* g_dwellingNames[10][14];

DATA(0x006a64e4)
const char* g_neutralBuildingNames[19];

DATA(0x006a6568)
TSpreadsheetResource* g_neutralBuildingText;

DATA(0x006a66d8)
const char* g_heroBio[163];

DATA(0x006a69c4)
const char* g_dwellingInfo[10][14];

DATA(0x006a6bf4)
TTextResource* g_primaryStatNames;

DATA(0x006a6c48)
TTextResource* g_advObjNames;

DATA(0x006a6c78)
TTextResource* g_customCampText;

DATA(0x006a7428)
const char* g_hallInfo[10];

DATA(0x006a7450)
TTextResource* g_creditsText;

DATA(0x006a74d0)
const char* g_mineDescriptions[8];

DATA(0x006a751c)
TTextResource* g_playerColors;

DATA(0x006a7520)
const char* g_borderColorNames[8];

DATA(0x006a7550)
TTextResource* g_ovText;

DATA(0x006a7570)
const char* g_secondarySkillLevels[3];

DATA(0x006a7700)
const char* g_credits[2];

DATA(0x006a7708)
TTextResource* g_castleText;

DATA(0x006a770c)
TTextResource* g_terrainNamesResource;

DATA(0x006a77c8)
TTextResource* g_heroText;

DATA(0x006a77e8)
TSpreadsheetResource* g_highScoreDefaults;

DATA(0x006a780c)
const char* g_buildingInfoSpecial[10][11];

DATA(0x006a79ec)
const char* g_quickViewText[ADVENTURE_OBJECT_TRAIT_COUNT];

DATA(0x006a7d8c)
TSpreadsheetResource* g_townNameText;

DATA(0x006a7d90)
TTextResource* g_tavernText;

DATA(0x006a7df8)
const char* g_colors[8];

DATA(0x006a7e24)
const char* g_buildingInfoNeutral[28];

// One Dreamcast-attested array: indices 0..1 and 3..5 are the two title
// groups, 6..7 describe the overview selector buttons, 8..10 their
// right-click help, 11..12 their rollover text, and 13..15 describe the
// three hero-artifact pages on rollover. Complete accesses all sixteen
// cells.
DATA(0x006a7ec0)
const char* g_overviewText[16];

DATA(0x006a7f00)
TTextResource* g_secondarySkillLevelNames;

DATA(0x006a7f08)
char* g_highScoreStandardDefault[11][4];

DATA(0x006a7fb8)
const char* g_campaignRegionNames[23];

DATA(0x006a8014)
const char* g_heroScreen[33];
// Help.txt tables share storage with every window that consumes them.
// initializeHelpText (0x5b98b0) proves each base and populated row count.
// Original names include gSpellbookHelp, gGiveResourceWindowHelp,
// gResourceWindowHelp, gSingleSelectionHelp and gUniversityWindowHelp.

DATA(0x006a52d0)
THelpText g_spellbookHelp[11];

DATA(0x006a53a8)
THelpText g_giveResourceWindowHelp[5];

DATA(0x006a55a8)
THelpText g_combatOptionsHelp[39];

DATA(0x006a56e0)
THelpText g_adventureWindowHelp[27];

DATA(0x006a5868)
THelpText g_resourceWindowHelp[6];

DATA(0x006a59c8)
THelpText g_campaignBriefHelp[62];

DATA(0x006a5f80)
THelpText g_campaignWindowHelp[24];

DATA(0x006a6530)
THelpText g_adventureOptionsHelp[7];

DATA(0x006a6570)
THelpText g_multiSelectionHelp[25];

DATA(0x006a6638)
THelpText g_sacrificeWindowHelp[20];

DATA(0x006a6968)
THelpText g_combatWindowHelp[11];

DATA(0x006a6bf8)
THelpText g_newGameHelp[5];

DATA(0x006a6c20)
THelpText g_mainMenuHelp[5];

DATA(0x006a6c50)
THelpText g_sellArtifactWindowHelp[5];

DATA(0x006a6c80)
THelpText g_singleSelectionHelp[245];

DATA(0x006a7458)
THelpText g_viewArmyHelp[15];

DATA(0x006a7518)
TSpreadsheetResource* g_helpText;

DATA(0x006a7558)
THelpText g_recruitHelp[3];

DATA(0x006a7580)
THelpText g_systemOptionsHelp[48];

DATA(0x006a7750)
THelpText g_mpHelp[8];

DATA(0x006a77d0)
THelpText g_transformerWindowHelp[3];

DATA(0x006a7da8)
THelpText g_buyArtifactWindowHelp[5];

DATA(0x006a7dd8)
THelpText g_universityWindowHelp[4];

DATA(0x006a7e98)
THelpText g_sellCreatureWindowHelp[5];
// --- Arraytxt.txt's 24 destination tables (below), Dreamcast-named ---

DATA(0x006a532c)
const char* g_luckInfo[25];

DATA(0x006a558c)
const char* g_luckText[7];

DATA(0x006a57bc)
const char* g_moraleInfo[42];

DATA(0x006a5898)
const char* g_ownedByColor[8];

DATA(0x006a5bb8)
const char* g_armySizeNames[9][3];

DATA(0x006a5c48)
const char* g_directions[9];

DATA(0x006a5c6c)
const char* g_speedNames[21];

DATA(0x006a5d24)
const char* g_rumourTerrainDescriptions[10];

// NOT gBorderGuardColors, however the Dreamcast public at dc 0x34f50
// reads: that name arrived here by FILL POSITION, and retail's own bytes
// refute it. The whole image references 0x6a5d60 exactly twice - the fill
// below and 0x469ecc, inside combatManager's moat worker at 0x469e50,
// which loads `[4*defendingTown->type + 0x6a5d60]` and hands it to
// damage_message as the message string. Nine entries, indexed by TOWN
// TYPE, consumed as a message: that is the moat attacker line per faction,
// and no border-guard consumer reads the array at all. Name is still an
// invention (cmbtmgr.h declares the same datum under it), but it is the
// role the retail bytes prove.
DATA(0x006a5d60)
const char* g_moatDamageMessages[9];

DATA(0x006a5e14)
const char* g_agrText[3];

DATA(0x006a5eb0)
const char* g_moraleText[7];

DATA(0x006a6044)
TTextResource* g_arrayText;

DATA(0x006a6294)
const char* g_townSizeNames[4];

DATA(0x006a64d8)
const char* g_constWiseTreePriceText[3];

DATA(0x006a74f0)
const char* g_townTypeNames[10];

DATA(0x006a7540)
const char* g_statDesc[4];

DATA(0x006a7710)
const char* g_weekNames[15];

DATA(0x006a7794)
const char* g_personality[4];

DATA(0x006a77a8)
const char* g_newTurn[8];

DATA(0x006a77ec)
const char* g_difficulty[5];

DATA(0x006a7800)
const char* g_handiText[3];

DATA(0x006a79c4)
const char* g_monthNames[10];

DATA(0x006a7d94)
const char* g_mapSize[4];

DATA(0x006a7e18)
const char* g_humanCpu[3];

DATA(0x006a8098)
const char* g_newLoadSaveText[3];

// These checks have empty release bodies in the DC image. The named calls
// in the help/array initializers preserve their source boundaries and labels;
// the checker body itself has no recovered debug behavior.
// Original: CheckTextResource; text.cpp:49
DC_ADDRESS(0x160ff4, 0x4)
static void checkTextResource(const TTextResource&, int, const char*)
{
}

// Original: CheckSpreadsheetResource; text.cpp:86
DC_ADDRESS(0x160ff8, 0x4)
static void checkSpreadsheetResource(const TSpreadsheetResource&, int, int,
                                     const char*)
{
}

VA(0x005b90f0, 0x19)
DC_ADDRESS(0x160ffc, 0x20)
MAC_ADDRESS(0x1ad3c0, 0x44)
unsigned char initializeGeneralText()
{
    g_generalText = ResourceManager::GetText(
        DATA_COMPGEN(0x006885fc, generalTextName, "genrltxt.txt"));
    return g_generalText != NULL;
}

VA(0x005b9110, 0x3d)
DC_ADDRESS(0x16101c, 0x4c)
MAC_ADDRESS(0x1ad404, 0xa4)
unsigned char initializeCustomCampaignText()
{
    g_customCampText = ResourceManager::GetText(
        DATA_COMPGEN(0x0068860c, campaignButtonTextName, "campbttn.txt"));
    if (!g_customCampText)
        return 0;
    for (int i = 1; i <= 67; i++)
        g_customCampRclick[i - 1] = g_customCampText->GetText(i);
    return 1;
}

VA(0x005b9150, 0x30)
DC_ADDRESS(0x161068, 0xa4)
MAC_ADDRESS(0x1ad4a8, 0xa0)
unsigned char initializeMineEventText()
{
    g_mineEventTextResource = ResourceManager::GetText(
        DATA_COMPGEN(0x0068861c, mineEventTextName, "mineevnt.txt"));
    if (!g_mineEventTextResource)
        return 0;
    for (int i = 0; i < 8; i++)
        g_mineEventText[i] = g_mineEventTextResource->GetText(i);
    return 1;
}

VA(0x005b9180, 0x43)
DC_ADDRESS(0x16110c, 0x4e)
MAC_ADDRESS(0x1ad548, 0xa4)
unsigned char initializeCampaignRegionNames()
{
    g_campaignRegionNamesResource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x0068862c, campaignRegionsName, "regions.txt"));
    if (!g_campaignRegionNamesResource)
        return 0;
    for (int i = 0; i < 23; i++)
        g_campaignRegionNames[i] = g_campaignRegionNamesResource->GetSpreadsheet(i + 1, 0);
    return 1;
}

VA(0x005b91d0, 0xd0)
DC_ADDRESS(0x16115c, 0xd4)
MAC_ADDRESS(0x1ad5ec, 0x1f0)
unsigned char initializeHighScoreDefaults()
{
    g_highScoreDefaults = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688638, highScoreDefaultsName, "CampHigh.txt"));
    if (!g_highScoreDefaults)
        return 0;
    int i;
    for (i = 0; i < 11; i++) {
        g_highScoreStandardDefault[i][0] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 1, 1));
        g_highScoreStandardDefault[i][1] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 1, 2));
        g_highScoreStandardDefault[i][2] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 1, 3));
        g_highScoreStandardDefault[i][3] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 1, 4));
    }
    for (i = 0; i < 11; i++) {
        g_highScoreCampaignDefault[i][0] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 13, 1));
        g_highScoreCampaignDefault[i][1] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 13, 2));
        g_highScoreCampaignDefault[i][2] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 13, 3));
        g_highScoreCampaignDefault[i][3] = const_cast<char*>(g_highScoreDefaults->GetSpreadsheet(i + 13, 4));
    }
    gpHighScoreManager->resetHighScores();
    return 1;
}

VA(0x005b92a0, 0x30)
DC_ADDRESS(0x161230, 0x4a)
MAC_ADDRESS(0x1ad7dc, 0xa0)
unsigned char initializeTerrainNames()
{
    g_terrainNamesResource = ResourceManager::GetText(
        DATA_COMPGEN(0x00688648, terrainNamesName, "terrname.txt"));
    if (!g_terrainNamesResource)
        return 0;
    for (int i = 0; i < 10; i++)
        g_terrainNames[i] = g_terrainNamesResource->GetText(i);
    return 1;
}

VA(0x005b92d0, 0x33)
DC_ADDRESS(0x16127c, 0x4a)
MAC_ADDRESS(0x1ad87c, 0xa0)
unsigned char initializeAdvObjNames()
{
    g_advObjNames = ResourceManager::GetText(
        DATA_COMPGEN(0x006604b4, advObjNamesName, "objnames.txt"));
    if (!g_advObjNames)
        return 0;
    for (int i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; i++)
        g_quickViewText[i] = g_advObjNames->GetText(i);
    return 1;
}

VA(0x005b9310, 0x30)
DC_ADDRESS(0x1612c8, 0x4a)
MAC_ADDRESS(0x1ad91c, 0xa0)
unsigned char initializeResourceNames()
{
    g_resourceNamesResource = ResourceManager::GetText(
        DATA_COMPGEN(0x00688658, resourceNamesName, "restypes.txt"));
    if (!g_resourceNamesResource)
        return 0;
    for (int i = 0; i < 8; i++)
        g_resourceNames[i] = g_resourceNamesResource->GetText(i);
    return 1;
}

VA(0x005b9340, 0x30)
DC_ADDRESS(0x161314, 0x4a)
MAC_ADDRESS(0x1ad9bc, 0xa0)
unsigned char initializeMineNames()
{
    g_mineNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688668, mineNamesName, "minename.txt"));
    if (!g_mineNames)
        return 0;
    for (int i = 0; i < 8; i++)
        g_mineDescriptions[i] = g_mineNames->GetText(i);
    return 1;
}

VA(0x005b9370, 0x48)
DC_ADDRESS(0x161360, 0xc6)
MAC_ADDRESS(0x1ada5c, 0xb4)
unsigned char initializePlayerColors()
{
    g_playerColors = ResourceManager::GetText(
        DATA_COMPGEN(0x00688678, playerColorsName, "plcolors.txt"));
    if (!g_playerColors)
        return 0;
    for (int i = 0; i < 8; i++) {
        char* color = const_cast<char*>(g_playerColors->GetText(i));
        *color = static_cast<char>(toupper(*color));
        g_colors[i] = color;
    }
    return 1;
}

VA(0x005b93c0, 0x30)
DC_ADDRESS(0x161428, 0x4a)
MAC_ADDRESS(0x1adb10, 0xa0)
unsigned char initializePrimaryStatNames()
{
    g_primaryStatNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688688, primaryStatNamesName, "priskill.txt"));
    if (!g_primaryStatNames)
        return 0;
    for (int i = 0; i < 4; i++)
        g_statNames[i] = g_primaryStatNames->GetText(i);
    return 1;
}

VA(0x005b93f0, 0x55)
DC_ADDRESS(0x161474, 0x6e)
MAC_ADDRESS(0x1adbb0, 0xdc)
unsigned char initializeSecondarySkillLevelNames()
{
    g_secondarySkillLevelNames = ResourceManager::GetText(
        DATA_COMPGEN(0x00688698, skillLevelNamesName, "skilllev.txt"));
    if (!g_secondarySkillLevelNames)
        return 0;
    for (int i = 0; i < 3; i++)
        g_secondarySkillLevels[i] = g_secondarySkillLevelNames->GetText(i);
    for (int j = 0; j < 3; j++)
        g_abbSecondarySkillLevels[j] = g_secondarySkillLevelNames->GetText(j + 3);
    return 1;
}

VA(0x005b9450, 0x8f)
DC_ADDRESS(0x1614e4, 0xa8)
MAC_ADDRESS(0x1adc8c, 0x13c)
unsigned char initializeNeutralBuildingText()
{
    g_neutralBuildingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886a8, neutralBuildingTextName, "bldgneut.txt"));
    if (!g_neutralBuildingText)
        return 0;
    for (int i = 0; i < 19; i++) {
        if (g_neutralBuildingText->GetNumberOfColumns(i) > 1)
            g_neutralBuildingNames[i] = g_neutralBuildingText->GetSpreadsheet(i, 0);
        else
            g_neutralBuildingNames[i] = DATA_COMPGEN(0x00691210, textEmptyText, "");
    }
    for (int j = 0; j < 28; j++) {
        if (g_neutralBuildingText->GetNumberOfColumns(j) > 1)
            g_buildingInfoNeutral[j] = g_neutralBuildingText->GetSpreadsheet(j, 1);
        else
            g_buildingInfoNeutral[j] = DATA_COMPGEN(0x00691210, textEmptyText, "");
    }
    return 1;
}

VA(0x005b94e0, 0x8d)
DC_ADDRESS(0x16158c, 0x10c)
MAC_ADDRESS(0x1addc8, 0x118)
unsigned char initializeSpecialBuildingText()
{
    g_specialBuildingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886b8, specialBuildingTextName, "bldgspec.txt"));
    if (!g_specialBuildingText)
        return 0;
    int n = 0;
    for (int faction = 0; faction < 10; faction++) {
        for (int slot = 0; slot < 11; slot++) {
            if (g_specialBuildingText->GetNumberOfColumns(n) > 1) {
                g_specialBuildingNames[faction][slot] =
                    g_specialBuildingText->GetSpreadsheet(n, 0);
                g_buildingInfoSpecial[faction][slot] =
                    g_specialBuildingText->GetSpreadsheet(n, 1);
            } else {
                g_specialBuildingNames[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
                g_buildingInfoSpecial[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            }
            n++;
        }
    }
    return 1;
}

VA(0x005b9570, 0x90)
DC_ADDRESS(0x161698, 0xae)
MAC_ADDRESS(0x1adee0, 0x118)
unsigned char initializeDwellingText()
{
    g_dwellingText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886c8, dwellingTextName, "dwelling.txt"));
    if (!g_dwellingText)
        return 0;
    int n = 0;
    for (int faction = 0; faction < 10; faction++) {
        for (int slot = 0; slot < 14; slot++) {
            if (g_dwellingText->GetNumberOfColumns(n) > 0) {
                g_dwellingNames[faction][slot] = g_dwellingText->GetSpreadsheet(n, 0);
                g_dwellingInfo[faction][slot] = g_dwellingText->GetSpreadsheet(n, 1);
            } else {
                g_dwellingNames[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
                g_dwellingInfo[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            }
            n++;
        }
    }
    return 1;
}

VA(0x005b9600, 0x73)
DC_ADDRESS(0x161748, 0x8e)
MAC_ADDRESS(0x1adff8, 0xdc)
unsigned char initializeTownNameText()
{
    g_townNameText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x006886d8, townNameTextName, "townname.txt"));
    if (!g_townNameText)
        return 0;
    int n = 0;
    for (int faction = 0; faction < 9; faction++) {
        for (int slot = 0; slot < 16; slot++) {
            if (g_townNameText->GetNumberOfColumns(n) > 0)
                g_townNames[faction][slot] = g_townNameText->GetSpreadsheet(n, 0);
            else
                g_townNames[faction][slot] =
                    DATA_COMPGEN(0x00691210, textEmptyText, "");
            n++;
        }
    }
    return 1;
}

VA(0x005b9680, 0x33)
DC_ADDRESS(0x1617d8, 0x4a)
MAC_ADDRESS(0x1ae0d4, 0xa0)
unsigned char initializeHeroBioText()
{
    g_heroBioText = ResourceManager::GetText(
        DATA_COMPGEN(0x006886e8, heroBioTextName, "HeroBios.txt"));
    if (!g_heroBioText)
        return 0;
    for (int i = 0; i < 163; i++)
        g_heroBio[i] = g_heroBioText->GetText(i);
    return 1;
}

VA(0x005b96c0, 0x30)
DC_ADDRESS(0x161824, 0x4a)
MAC_ADDRESS(0x1ae174, 0xa0)
unsigned char initializeCastleText()
{
    g_castleText = ResourceManager::GetText(
        DATA_COMPGEN(0x006886f8, castleTextName, "CastInfo.txt"));
    if (!g_castleText)
        return 0;
    for (int i = 0; i < 7; i++)
        g_castleInfo[i] = g_castleText->GetText(i);
    return 1;
}

VA(0x005b96f0, 0x30)
DC_ADDRESS(0x161870, 0x4a)
MAC_ADDRESS(0x1ae214, 0xa0)
unsigned char initializeTavernText()
{
    g_tavernText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688708, tavernTextName, "TvrnInfo.txt"));
    if (!g_tavernText)
        return 0;
    for (int i = 0; i < 8; i++)
        g_tavernInfo[i] = g_tavernText->GetText(i);
    return 1;
}

VA(0x005b9720, 0x30)
DC_ADDRESS(0x1618bc, 0xae)
MAC_ADDRESS(0x1ae2b4, 0xa0)
unsigned char initializeHallText()
{
    g_hallText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688718, hallTextName, "HallInfo.txt"));
    if (!g_hallText)
        return 0;
    for (int i = 0; i < 10; i++)
        g_hallInfo[i] = g_hallText->GetText(i);
    return 1;
}

VA(0x005b9750, 0x33)
DC_ADDRESS(0x16196c, 0x4a)
MAC_ADDRESS(0x1ae354, 0xa0)
unsigned char initializeTownText()
{
    g_townText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688728, townTextName, "TCommand.txt"));
    if (!g_townText)
        return 0;
    for (int i = 0; i < 35; i++)
        g_townCommand[i] = g_townText->GetText(i);
    return 1;
}

VA(0x005b9790, 0x30)
DC_ADDRESS(0x1619b8, 0x4a)
MAC_ADDRESS(0x1ae3f4, 0xa0)
unsigned char initializeOverviewText()
{
    g_ovText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688738, overviewTextName, "Overview.txt"));
    if (!g_ovText)
        return 0;
    for (int i = 0; i < 16; i++)
        g_overviewText[i] = g_ovText->GetText(i);
    return 1;
}

VA(0x005b97c0, 0x33)
DC_ADDRESS(0x161a04, 0x4a)
MAC_ADDRESS(0x1ae494, 0xa0)
unsigned char initializeHeroText()
{
    g_heroText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688748, heroTextName, "HeroScrn.txt"));
    if (!g_heroText)
        return 0;
    for (int i = 0; i < 33; i++)
        g_heroScreen[i] = g_heroText->GetText(i);
    return 1;
}

VA(0x005b9800, 0x36)
DC_ADDRESS(0x161a50, 0x54)
MAC_ADDRESS(0x1ae534, 0xa8)
unsigned char initializeCampaignDialogText()
{
    g_campaignDialogResource = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688758, campaignDialogName, "CampDiag.txt"));
    if (!g_campaignDialogResource)
        return 0;
    for (int i = 0; i < 24; i++)
        g_campaignDialog[i] = g_campaignDialogResource->GetRow(i)[1];
    return 1;
}

VA(0x005b9840, 0x31)
DC_ADDRESS(0x161aa4, 0x40)
MAC_ADDRESS(0x1ae5dc, 0x84)
unsigned char initializeCreditsText()
{
    g_creditsText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688768, creditsTextName, "Credits.txt"));
    if (!g_creditsText)
        return 0;
    g_credits[0] = g_creditsText->GetText(CREDITS_TEXT_STAFF);
    g_credits[1] = g_creditsText->GetText(CREDITS_TEXT_LEGAL);
    return 1;
}

VA(0x005b9880, 0x30)
MAC_ADDRESS(0x1ae660, 0xa0)
unsigned char initializeTentColorText()
{
    g_tentColorText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688774, tentColorTextName, "TentColr.txt"));
    if (!g_tentColorText)
        return 0;
    for (int i = 0; i < 8; i++)
        g_borderColorNames[i] = g_tentColorText->GetText(i);
    return 1;
}

// Read each window's run of rollover/right-click text pairs in file order,
// skipping two rows between runs. DC checks each section label with
// CheckSpreadsheetResource; the final check uses i, whereas the section
// headers use i - 1. Its release body is empty.
VA(0x005b98b0, 0x405)
DC_ADDRESS(0x161ae4, 0x822)
MAC_ADDRESS(0x1ae700, 0x830)
unsigned char initializeHelpText()
{
    int i;
    unsigned int j;

    g_helpText = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00688784, helpTextName, "Help.txt"));
    if (!g_helpText)
        return 0;

    i = 3;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Main Menu");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_mainMenuHelp[j].Rollover = row[0];
        g_mainMenuHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "New Game");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_newGameHelp[j].Rollover = row[0];
        g_newGameHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Single Scenario Selection");
    for (j = 0; j < 245; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_singleSelectionHelp[j].Rollover = row[0];
        g_singleSelectionHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Multiplayer Selection");
    for (j = 0; j < 25; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_multiSelectionHelp[j].Rollover = row[0];
        g_multiSelectionHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Adventure Map Window");
    for (j = 0; j < 27; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_adventureWindowHelp[j].Rollover = row[0];
        g_adventureWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "System Options");
    for (j = 0; j < 48; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_systemOptionsHelp[j].Rollover = row[0];
        g_systemOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Adventure Options");
    for (j = 0; j < 7; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_adventureOptionsHelp[j].Rollover = row[0];
        g_adventureOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Combat Window");
    for (j = 0; j < 11; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_combatWindowHelp[j].Rollover = row[0];
        g_combatWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Combat Options");
    for (j = 0; j < 39; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_combatOptionsHelp[j].Rollover = row[0];
        g_combatOptionsHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "View Army");
    for (j = 0; j < 15; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_viewArmyHelp[j].Rollover = row[0];
        g_viewArmyHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Spell Book");
    for (j = 0; j < 11; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_spellbookHelp[j].Rollover = row[0];
        g_spellbookHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "CampaignBrief");
    for (j = 0; j < 62; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_campaignBriefHelp[j].Rollover = row[0];
        g_campaignBriefHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "CampaignWindow");
    for (j = 0; j < 24; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_campaignWindowHelp[j].Rollover = row[0];
        g_campaignWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Recruit");
    for (j = 0; j < 3; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_recruitHelp[j].Rollover = row[0];
        g_recruitHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Multiplayer");
    for (j = 0; j < 8; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_mpHelp[j].Rollover = row[0];
        g_mpHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Sacrifice Window");
    for (j = 0; j < 20; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_sacrificeWindowHelp[j].Rollover = row[0];
        g_sacrificeWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Skeleton Transformer");
    for (j = 0; j < 3; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_transformerWindowHelp[j].Rollover = row[0];
        g_transformerWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Trade Window");
    for (j = 0; j < 6; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_resourceWindowHelp[j].Rollover = row[0];
        g_resourceWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Give Resource Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_giveResourceWindowHelp[j].Rollover = row[0];
        g_giveResourceWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Buy Artifact Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_buyArtifactWindowHelp[j].Rollover = row[0];
        g_buyArtifactWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Sell Artifact Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_sellArtifactWindowHelp[j].Rollover = row[0];
        g_sellArtifactWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "Sell Creature Window");
    for (j = 0; j < 5; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_sellCreatureWindowHelp[j].Rollover = row[0];
        g_sellCreatureWindowHelp[j].RightClick = row[1];
    }
    i += 2;
    checkSpreadsheetResource(*g_helpText, i - 1, 0, "University Window");
    for (j = 0; j < 4; j++, i++) {
        const TSpreadsheetResource::TStringVector& row =
            g_helpText->GetRow(i);

        g_universityWindowHelp[j].Rollover = row[0];
        g_universityWindowHelp[j].RightClick = row[1];
    }
    checkSpreadsheetResource(*g_helpText, i, 0,
        "Insert all data before this line. Do not alter or delete this line.");
    return 1;
}

VA(0x005b9cc0, 0x2BC)
DC_ADDRESS(0x162308, 0x608)
MAC_ADDRESS(0x1aef30, 0x6c0)
unsigned char initializeArrayText()
{
    int i;
    int j;

    g_arrayText = ResourceManager::GetText(
        DATA_COMPGEN(0x00688790, arrayTextName, "Arraytxt.txt"));
    if (!g_arrayText)
        return 0;

    i = 2;
    checkTextResource(*g_arrayText, i - 1, "gStatDesc");
    for (j = 0; j < 4; j++, i++)
        g_statDesc[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gLuckText");
    for (j = 0; j < 7; j++, i++)
        g_luckText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gMoraleText");
    for (j = 0; j < 7; j++, i++)
        g_moraleText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gOwnedByColor");
    for (j = 0; j < 8; j++, i++)
        g_ownedByColor[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gMonthNames");
    for (j = 0; j < 10; j++, i++)
        g_monthNames[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gWeekNames");
    for (j = 0; j < 15; j++, i++)
        g_weekNames[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cLuckInfo");
    for (j = 0; j < 25; j++, i++)
        g_luckInfo[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cMoraleInfo");
    for (j = 0; j < 42; j++, i++)
        g_moraleInfo[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cNewTurn");
    for (j = 0; j < 8; j++, i++)
        g_newTurn[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cMapSize");
    for (j = 0; j < 4; j++, i++)
        g_mapSize[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cDifficulty");
    for (j = 0; j < 5; j++, i++)
        g_difficulty[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cDirections");
    for (j = 0; j < 9; j++, i++)
        g_directions[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cRumourTerrainDescriptions");
    for (j = 0; j < 10; j++, i++)
        g_rumourTerrainDescriptions[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "cPersonality");
    for (j = 0; j < 4; j++, i++)
        g_personality[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gArmySizeNames");
    for (j = 0; j < 9; j++) {
        int k;

        for (k = 0; k < 3; i++, k++)
            g_armySizeNames[j][k] = g_arrayText->GetText(i);
    }
    i++;
    checkTextResource(*g_arrayText, i - 1, "const_wise_tree_price_text");
    for (j = 0; j < 3; j++, i++)
        g_constWiseTreePriceText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "HumanCPU");
    for (j = 0; j < 3; j++, i++)
        g_humanCpu[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "HandiText");
    for (j = 0; j < 3; j++, i++)
        g_handiText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "AGRText");
    for (j = 0; j < 3; j++, i++)
        g_agrText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "gTownTypeNames");
    for (j = 0; j < 10; j++, i++)
        g_townTypeNames[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "NewLoadSave");
    for (j = 0; j < 3; j++, i++)
        g_newLoadSaveText[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "Army Speed Names");
    for (j = 0; j < 21; j++, i++)
        g_speedNames[j] = g_arrayText->GetText(i);
    i++;
    checkTextResource(*g_arrayText, i - 1, "Town Size Names");
    for (j = 0; j < 4; j++, i++)
        g_townSizeNames[j] = g_arrayText->GetText(i);
    i++;
    for (j = 0; j < 9; j++, i++)
        g_moatDamageMessages[j] = g_arrayText->GetText(i);
    return 1;
}
