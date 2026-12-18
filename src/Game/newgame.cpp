#include "va.h"

#include <stdio.h>
#include <string.h>

#include "newgame.h"

#include "campaignbrief.h"
#include "game.h"
#include "global.h"
#include "mainmenu.h"
#include "misc.h"
#include "savegame.h"
#include "scenarioinfo.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "town.h"
#include "window.h"
#include "winmgr.h"

// Nothing reads this: retail's object holds one initialized dword, 1, between
// multiplayerwindow's last literal and objecttype's first type descriptor,
// and Dreamcast's newgame.obj has the same unnamed dword 1 as its whole
// .data (3:0x15a94). No native build names it; the name is ours.
DATA(0x00681718) static int g_newGameUnreadFlag = 1;

// Five more unread cells: retail's .bss holds them between the terrain
// masks (behind Rock, Snow, Swamp, Water and Grass), the /Od SoD 3.1 game
// leaves the same five gaps among its mask cells, and Dreamcast's newgame
// .bss is the masks and five dwords. Names chosen for their .bss bucket; no
// native spelling.
DATA(0x0069ca84) static int g_newGameUnreadStatus;
DATA(0x0069ca90) static int g_newGameUnreadType;
DATA(0x0069ca9c) static int g_newGameUnreadIndex;
DATA(0x0069caa8) static int g_newGameUnreadMode;
DATA(0x0069cab0) static int g_newGameUnreadTimer;
VA(0x005132b0, 0x1B)
DC_ADDRESS(0x103494, 0x20)
MAC_ADDRESS(0x132158, 0xc4)
OD_ADDRESS(0x5c50e0, 0x4e)
DC_LOC(191, 9)
long get_alignment_count(int legal_alignments)
{
    long count = 0;
    for (int i = 0; i < kNumTownTypes; ++i) {
        if ((1 << i) & legal_alignments)
            ++count;
    }
    return count;
}

// Original pick_alignment has a bool getFirstAvail parameter (_N).
// Complete widens the original byte mask to cover all nine town types.
VA(0x005132d0, 0x50)
DC_ADDRESS(0x1034b4, 0x48)
MAC_ADDRESS(0x13221c, 0x184)
OD_ADDRESS(0x5c5150, 0x8b)
DC_LOC(204, 16)
TTownType pick_alignment(int legal_alignments, bool getFirstAvail)
{
    long count = get_alignment_count(legal_alignments);
    int i;
    int which = 1;

    if (!getFirstAvail && count > 0)
        which = Random(1, count);

    for (i = 0; i < kNumTownTypes; ++i) {
        if ((1 << i) & legal_alignments) {
            if (--which == 0)
                return static_cast<TTownType>(i);
        }
    }
    return eTownCastle;
}

// SGameSetupOptions::playerPos carries a human's seat ordinal, or this
// sentinel for a slot the computer takes.
const int g_setupPlayerPosComputer = 10;

// initialize_new_game accepts game.h's three EMapFormatVersion values and tests
// them in the order Shadow of Death, Restoration of Erathia, Armageddon's
// Blade. The optional header and stream pointers match the Chinese
// initialize_new_game jump at 0x5c5200 (bucket 805).
VA(0x00513320, 0x41A)
DC_ADDRESS(0x1034fc, 0x2f8)
MAC_ADDRESS(0x1323a0, 0x3bc)
OD_ADDRESS(0x5c5200, 0x3ae)
DC_LOC(224, 111)
void game::initialize_new_game(int difficulty, int campaignMap,
                               NewSMapHeader* psMapHeaderDefault, TAbstractFile* infile)
{
    // The /Od SoD 3.1 body (0x5c5200) zeroes four counters here; Dreamcast
    // names iCurColor and iCurComputer (the other two names are ours).
    // Dead in retail (never read; SoD 3.1 /Od 0x5c5200, unconfirmed in
    // Complete): the second counter, never touched again, and iCurComputer,
    // counted in the computer-only arm and never read; Dreamcast's
    // iCurComputer local confirms that one.
    int iCurColor = 0;
    int unusedCounter = 0;
    int humanCount = 0;
    int iCurComputer = 0;

    sSetup.bThisFileInitialized = 0;
    sSetup.curSelectedPlayer = -1;
    sSetup.initializationNumHumans =
        static_cast<signed char>(giNumHumanPlayers);

    if (psMapHeaderDefault) {
        this->sMapHeader = *psMapHeaderDefault;
    } else if (infile) {
        this->sMapHeader.Read(infile, campaignMap);
    } else {
        this->sMapHeader.Get(sSetup.m_path, sSetup.cFilename, campaignMap);
    }

    applyMapHeaderAvailability();

    if (this->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && this->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && this->sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
        return;

    SetMapSize(this->sMapHeader.Size, this->sMapHeader.Size);

    int slot;
    for (slot = 0; slot < kNumPlayers; slot++) {
        sSetup.color[iCurColor] = static_cast<signed char>(slot);
        iCurColor++;
    }

    for (slot = 0; slot < kNumPlayers; slot++) {
        if (!this->sMapHeader.PlayerSlotAttributes[slot].CanBeHuman && !this->sMapHeader.PlayerSlotAttributes[slot].CanBeComputer) {
            sSetup.handicap[slot] = -1;
            sSetup.alignment[slot] = eTownNeutral;
            sSetup.playerPos[slot] = -1;
            sSetup.canFlipFromToComputer[slot] = -1;
        } else {
            sSetup.handicap[slot] = 0;

            sSetup.alignment[slot] = pick_alignment(
                this->sMapHeader.PlayerSlotAttributes[slot].legal_alignments, false);
            sSetup.playerPos[slot] = -1;
            sSetup.canFlipFromToComputer[slot] = -1;
        }
    }

    for (slot = 0; slot < kNumPlayers; slot++) {
        if (this->sMapHeader.PlayerSlotAttributes[slot].CanBeHuman && !this->sMapHeader.PlayerSlotAttributes[slot].CanBeComputer) {
            sSetup.canFlipFromToComputer[slot] = 0;
            sSetup.playerPos[slot] = static_cast<signed char>(humanCount);
            humanCount++;
        } else if (!this->sMapHeader.PlayerSlotAttributes[slot].CanBeHuman && this->sMapHeader.PlayerSlotAttributes[slot].CanBeComputer) {
            sSetup.playerPos[slot] = g_setupPlayerPosComputer;
            sSetup.canFlipFromToComputer[slot] = 0;
            iCurComputer++;
        } else if (this->sMapHeader.PlayerSlotAttributes[slot].CanBeHuman && this->sMapHeader.PlayerSlotAttributes[slot].CanBeComputer) {
            sSetup.canFlipFromToComputer[slot] = 1;
        }
    }

    for (slot = 0; slot < kNumPlayers; slot++) {
        if (sSetup.playerPos[slot] != -1)
            continue;

        if (humanCount < giNumHumanPlayers && this->sMapHeader.PlayerSlotAttributes[slot].CanBeHuman) {
            sSetup.playerPos[slot] = static_cast<signed char>(humanCount);
            humanCount++;
        } else if (this->sMapHeader.PlayerSlotAttributes[slot].CanBeComputer) {
            sSetup.playerPos[slot] = g_setupPlayerPosComputer;
        }
    }

    sSetup.difficulty = static_cast<signed char>(difficulty);
    sSetup.bThisFileInitialized = 1;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5c56a0, unconfirmed in
// Complete): the selection window already supplies the player names.
//
// Evidence: both versions leave this member empty between initialize_new_game
// and ShowScenInfo. Its Dreamcast spelling matches the SoD jump table.
DC_ADDRESS(0x1037f4, 0x4)
OD_ADDRESS(0x5c56a0, 0x13)
DC_LOC(337, 7)  // DC stub
void game::SetupNetPlayerNames()
{
}

VA(0x00513740, 0xBC)
DC_ADDRESS(0x103824, 0x64)
MAC_ADDRESS(0x13275c, 0x94)
OD_ADDRESS(0x5c56c0, 0xbc)
DC_LOC(610, 16)
void game::ShowScenInfo()
{
    if (gbInCampaign) {
        TCampaignBrief campaignBrief(false, true);
        campaignBrief.DoModal();
        if (gpWindowManager->dialogReturn == TCampaignBrief::RESTART_ID)
            gGameCommand = TMainMenu::RESTART_ID;
    } else {
        CScenarioInfoDlg scenarioInfo;
        scenarioInfo.DoModal(false);
    }
}

VA(0x00513800, 0x1D5)
DC_ADDRESS(0x103888, 0x17e)
MAC_ADDRESS(0x1327f0, 0x278)
DC_LOC(628, 37)
void game::GetLossConditionText(char* rText)
{
    // Dreamcast lines 646, 655 and 662 retain TTextResource::operator[]
    // for the hero, time-limit and standard-loss text lookups.
    if (sMapHeader.m_lossCondition.Type != -1) {
        switch (sMapHeader.m_lossCondition.Type) {
        case eLCLoseTown: {
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_lossCondition.TownX, sMapHeader.m_lossCondition.TownY, sMapHeader.m_lossCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_LOSE_TOWN_FORMAT],
                    targetTown->IsCastle()
                        ? (*GameText)[GENERAL_TEXT_CASTLE_LOWERCASE]
                        : (*GameText)[GENERAL_TEXT_ATTACK_TARGET_TOWN],
                    targetTown->cName.c_str());
            break;
        }
        case eLCLoseHero: {
            hero* targetHero = GetHero(sMapHeader.m_lossCondition.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_LOSE_HERO_FORMAT], targetHero->name);
            break;
        }
        case eLCTimeExpires: {
            int lossMonth = (sMapHeader.m_lossCondition.NumDays - 1) / 28 + 1;
            int lossWeek = (sMapHeader.m_lossCondition.NumDays - (lossMonth - 1) * 28 - 1) / 7 + 1;
            int dayOfWeek = (sMapHeader.m_lossCondition.NumDays - 1) % 7 + 1;
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_TIME_LIMIT_FORMAT], lossMonth, lossWeek, dayOfWeek);
            break;
        }
        }
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_STANDARD]);
    }
}

// DC newgame.cpp:721-725 records the separate anytown_loc/town_loc points
// (town_loc is declared before anytown_loc). Lines 764/766 call GetArmyName
// with count 2, and its text lookups name TTextResource::operator[].
VA(0x005139e0, 0x64C)
DC_ADDRESS(0x103a08, 0x5ac)
MAC_ADDRESS(0x132a68, 0x820)
DC_LOC(668, 156)
void game::GetVictoryConditionText(char* rText)
{
    if (sMapHeader.m_victoryCondition.Type != -1) {
        switch (sMapHeader.m_victoryCondition.Type) {
        case eVCCaptureTown: {
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_CAPTURE_TOWN_FORMAT],
                    targetTown->IsCastle()
                        ? (*GameText)[GENERAL_TEXT_CASTLE_LOWERCASE]
                        : (*GameText)[GENERAL_TEXT_ATTACK_TARGET_TOWN],
                    targetTown->cName.c_str());
            break;
        }
        case eVCDefeatHero: {
            hero* targetHero = GetHero(sMapHeader.m_victoryCondition.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_HERO_FORMAT], targetHero->name);
            break;
        }
        case eVCAquireArtifact:
            if (sMapHeader.m_victoryCondition.ArtifactNum == eArtifactHolyGrail) {
                strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FIND_GRAIL]);
            } else {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FIND_ARTIFACT_FORMAT],
                        akArtifactTraits[sMapHeader.m_victoryCondition.ArtifactNum].m_name);
            }
            break;
        case eVCAccumulateResource:
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_ACCUMULATE_RESOURCE_FORMAT], sMapHeader.m_victoryCondition.NumResources,
                    gResourceNames[sMapHeader.m_victoryCondition.ResourceType]);
            break;
        case eVCUpgradeTown: {
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_UPGRADE_FORMAT], targetTown->cName.c_str());
            break;
        }
        case eVCBuildHolyGrailStruct: {
            type_point town_loc(sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ);
            type_point anytown_loc(-1, -1, -1);
            if (town_loc != anytown_loc) {
                town* targetTown = GetTown(GetTownId(
                    sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_IN_TOWN_FORMAT],
                        targetTown->cName.c_str());
            } else {
                strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_ANYWHERE]);
            }
            break;
        }
        case eVCDefeatMonster: {
            int direction;
            int monsterX = sMapHeader.m_victoryCondition.MonsterX;
            int monsterY = sMapHeader.m_victoryCondition.MonsterY;
            int monsterZ = sMapHeader.m_victoryCondition.MonsterZ;
            int size = sMapHeader.Size;
            // Retail bug: the north (0) and south (4) tests repeat the x
            // conditions already taken above instead of testing y, so they
            // are unreachable and a monster in the top or bottom middle
            // third is described as being in the centre (8).
            if (static_cast<double>(monsterX) < static_cast<double>(size) * 0.33
                && static_cast<double>(monsterY) < static_cast<double>(size) * 0.33)
                direction = 7;
            else if (static_cast<double>(monsterX) < static_cast<double>(size) * 0.33
                     && static_cast<double>(monsterY) > static_cast<double>(size) * 0.66)
                direction = 5;
            else if (static_cast<double>(monsterX) < static_cast<double>(size) * 0.33)
                direction = 6;
            else if (static_cast<double>(monsterX) > static_cast<double>(size) * 0.66
                     && static_cast<double>(monsterY) < static_cast<double>(size) * 0.33)
                direction = 1;
            else if (static_cast<double>(monsterX) > static_cast<double>(size) * 0.66
                     && static_cast<double>(monsterY) > static_cast<double>(size) * 0.66)
                direction = 3;
            else if (static_cast<double>(monsterX) > static_cast<double>(size) * 0.66)
                direction = 2;
            else if (static_cast<double>(monsterX) < static_cast<double>(size) * 0.33)
                direction = 0;
            else if (static_cast<double>(monsterX) > static_cast<double>(size) * 0.66)
                direction = 4;
            else
                direction = 8;

            if (!monsterZ) {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_FORMAT],
                        GetArmyName(sMapHeader.m_victoryCondition.CreatureType, 2),
                        cDirections[direction]);
            } else {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_UNDERGROUND_FORMAT],
                        GetArmyName(sMapHeader.m_victoryCondition.CreatureType, 2),
                        cDirections[direction]);
            }
            break;
        }
        case eVCAccumulateCreature:
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_ACCUMULATE_CREATURES_FORMAT], sMapHeader.m_victoryCondition.NumCreatures,
                    akCreatureTypeTraits[sMapHeader.m_victoryCondition.CreatureType].m_plural_name);
            break;
        case eVCFlagAllCreatureGenerators:
            strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FLAG_DWELLINGS]);
            break;
        case eVCFlagAllMines:
            strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FLAG_MINES]);
            break;
        case eVCTransportArtifact: {
            type_point town_loc(sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ);
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_TRANSPORT_ARTIFACT_FORMAT],
                    akArtifactTraits[sMapHeader.m_victoryCondition.ArtifactNum].m_name,
                    targetTown->cName.c_str());
            break;
        }
        }
        if (sMapHeader.m_victoryCondition.AllowNormalVictory)
            strcat(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD_ALLOWED]);
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD]);
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x5c6250, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Names one alliance, the setup slots iStartPos..iEndPos, from the local
// player's point of view ("You and your allies Red, Blue and Tan", "the
// enemy alliance of ...") and returns whether the local player is in it.
// Dreamcast newgame.cpp:826 (dc 0x103fb4) names it and its three locals; the
// SoD 3.1 game keeps it unreferenced (/Od 0x5c6250), and in Complete it is
// linked out: GENRLTXT 236, 237 and 239-241 have no other reader.
DC_ADDRESS(0x103fb4, 0x244)
OD_ADDRESS(0x5c6250, 0x2e5)
DC_LOC(826, 65)
int game::GetSideDesc(char* rText, int iStartPos, int iEndPos)
{
    int i;
    int iThisSetupPos = -1;
    for (i = 0; i < sMapHeader.numPlayers; i++) {
        if (sSetup.playerPos[i] == GetLocalPlayerGamePos())
            iThisSetupPos = i;
    }
    int bYourSide = iThisSetupPos >= iStartPos && iThisSetupPos <= iEndPos;
    int numMembers = iEndPos - iStartPos + 1;
    int numOthers = numMembers - (bYourSide != 0);
    int count;
    char cTemp[100];
    if (bYourSide) {
        if (numOthers) {
            if (numOthers > 1)
                strcpy(rText, (*GameText)[GENERAL_TEXT_SIDE_YOU_AND_ALLIES]);
            else
                strcpy(rText, (*GameText)[GENERAL_TEXT_SIDE_YOU_AND_ALLY]);
            count = 0;
            for (i = iStartPos; i <= iEndPos; i++) {
                if (i != iThisSetupPos) {
                    count++;
                    sprintf(cTemp, gColors[sSetup.color[i]]);
                    cTemp[0] = toupper(cTemp[0]);
                    strcat(rText, cTemp);
                    if (count < numOthers - 1)
                        strcat(rText, ", ");
                    else if (count < numOthers)
                        strcat(rText, (*GameText)[GENERAL_TEXT_ARMY_ENTRY_SEPARATOR]);
                }
            }
        } else {
            strcpy(rText, (*GameText)[GENERAL_TEXT_SIDE_YOU]);
        }
    } else {
        if (numMembers > 1)
            strcpy(rText, (*GameText)[GENERAL_TEXT_SIDE_ENEMY_ALLIANCE]);
        else
            strcpy(rText, (*GameText)[GENERAL_TEXT_SIDE_ENEMY]);
        count = 0;
        for (i = iStartPos; i <= iEndPos; i++) {
            count++;
            sprintf(cTemp, gColors[sSetup.color[i]]);
            cTemp[0] = toupper(cTemp[0]);
            strcat(rText, cTemp);
            if (count < numOthers - 1)
                strcat(rText, ", ");
            else if (count < numOthers)
                strcat(rText, (*GameText)[GENERAL_TEXT_ARMY_ENTRY_SEPARATOR]);
        }
    }
    return bYourSide;
}
