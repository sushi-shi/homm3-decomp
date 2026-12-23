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

// Dead in retail (never used; confirmed in Complete): the cursor flag of
// Heroes II's new-game chat line, whose code is gone.
// Evidence: Dreamcast has the same unnamed 1 at 0x1cda94. It accounts
// for all the initialized data in newgame.obj. Heroes II sets it to 1 too.
DATA(0x00681718) static int NGKPcursorFlashOn = 1;

// Dead in retail (never used; confirmed in Complete): the rest of the chat
// line: cursor position, text, background picture and displayed text.
// FLAGGED FOR CLEANUP (accepted for 100%): g_newGameUnreadType is a placeholder
// whose suffix only reproduces its position between the terrain masks. The
// others are Heroes II's names and fall in the right places by themselves.
// Evidence: Dreamcast leaves the same five dwords untouched in newgame.obj
// at 0x1e9154, 0x1e9160, 0x1e916c, 0x1e9178 and 0x1e9180. Chinese AB and
// SoD 3.1 have the same gaps, which precede the masks in Chinese RoE.
DATA(0x0069ca84) static int NGKPcursorIndex;
DATA(0x0069ca90) static int g_newGameUnreadType;
DATA(0x0069ca9c) static char* cNGKPCore;
DATA(0x0069caa8) static int NGKPBkg;
DATA(0x0069cab0) static char* cNGKPDisplay;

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

// Use a supplied header first, then an open stream, then the file
// selected in the setup dialog.
//
// The four arguments fit the Chinese SoD jump for initialize_new_game
// at 0x5c5200. Dreamcast's InitNewGame takes only the header.
VA(0x00513320, 0x41A)
DC_ADDRESS(0x1034fc, 0x2f8)
MAC_ADDRESS(0x1323a0, 0x3bc)
OD_ADDRESS(0x5c5200, 0x3ae)
DC_LOC(224, 111)
void game::initialize_new_game(int difficulty, int campaignMap,
                               NewSMapHeader* psMapHeaderDefault, TAbstractFile* infile)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5c5200, unconfirmed
    // in Complete): the second counter stays zero. iCurComputer counts
    // computer-only slots, then goes out of scope without a reader.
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
            sSetup.handicap[slot] = NEW_MAP_HANDICAP_NONE;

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
// Dreamcast has the same empty member. Its name fits the Chinese
// SoD jump between initialize_new_game and ShowScenInfo.
DC_ADDRESS(0x1037f4, 0x4)
OD_ADDRESS(0x5c56a0, 0x13)
DC_LOC(337, 7)  // DC stub
void game::SetupNetPlayerNames()
{
}

// The briefing returns its own restart button ID. The main loop
// expects the menu command for restart.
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
    if (sMapHeader.m_lossCondition.Type != eLCNone) {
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
            int lossMonth = (sMapHeader.m_lossCondition.NumDays - 1) / DAYS_PER_MONTH + 1;
            int lossWeek = (sMapHeader.m_lossCondition.NumDays
                - (lossMonth - 1) * DAYS_PER_MONTH - 1) / DAYS_PER_WEEK + 1;
            int dayOfWeek = (sMapHeader.m_lossCondition.NumDays - 1) % DAYS_PER_WEEK + 1;
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_TIME_LIMIT_FORMAT], lossMonth, lossWeek, dayOfWeek);
            break;
        }
        }
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_STANDARD]);
    }
}

// A monster objective uses the plural creature name in both the
// surface and underground descriptions.
//
// Evidence: Dreamcast keeps both points for the Grail, plus another
// town_loc for artifact delivery. It asks for two creatures to get
// the plural name.
VA(0x005139e0, 0x64C)
DC_ADDRESS(0x103a08, 0x5ac)
MAC_ADDRESS(0x132a68, 0x820)
DC_LOC(668, 156)
void game::GetVictoryConditionText(char* rText)
{
    if (sMapHeader.m_victoryCondition.Type != eVCNone) {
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
            type_point anytown_loc = NO_MAP_LOCATION;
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
            // Retail bug: The north and south tests repeat earlier
            // tests of x. The whole middle column is called central.
            //
            //     NW   C   NE     x grows to the right
            //      W   C    E     y grows downward
            //     SW   C   SE
            if (monsterX < size * 0.33 && monsterY < size * 0.33)
                direction = MAP_DIRECTION_NORTHWEST;
            else if (monsterX < size * 0.33 && monsterY > size * 0.66)
                direction = MAP_DIRECTION_SOUTHWEST;
            else if (monsterX < size * 0.33)
                direction = MAP_DIRECTION_WEST;
            else if (monsterX > size * 0.66 && monsterY < size * 0.33)
                direction = MAP_DIRECTION_NORTHEAST;
            else if (monsterX > size * 0.66 && monsterY > size * 0.66)
                direction = MAP_DIRECTION_SOUTHEAST;
            else if (monsterX > size * 0.66)
                direction = MAP_DIRECTION_EAST;
            else if (monsterX < size * 0.33)
                direction = MAP_DIRECTION_NORTH;
            else if (monsterX > size * 0.66)
                direction = MAP_DIRECTION_SOUTH;
            else
                direction = DIRECTION_TEXT_CENTER;

            if (!monsterZ) {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_FORMAT],
                        GetArmyName(sMapHeader.m_victoryCondition.CreatureType),
                        cDirections[direction]);
            } else {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_UNDERGROUND_FORMAT],
                        GetArmyName(sMapHeader.m_victoryCondition.CreatureType),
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
            // Dead in retail (never read; SoD 3.1 /Od 0x5c5fa6,
            // unconfirmed in Complete): the lookup uses the original
            // coordinates directly after constructing this point.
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
// Complete): describe one alliance and return whether it includes the
// local player. The setup range includes both endpoints.
//
// Dreamcast names this routine and its locals. No other Complete code
// reads GENRLTXT entries 236, 237 or 239 through 241.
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
