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

i32 get_alignment_count(i32 legal_alignments)
{
    i32 count = 0;
    for (i32 i = 0; i < kNumTownTypes; ++i) {
        if ((1 << i) & legal_alignments)
            ++count;
    }
    return count;
}

TTownType pick_alignment(i32 legal_alignments, bool getFirstAvail)
{
    i32 count = get_alignment_count(legal_alignments);
    i32 i;
    i32 which = 1;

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
const i32 g_setupPlayerPosComputer = 10;

bool setUpPlayers(SGameSetupOptions& setup, const NewSMapHeader& header, i32 difficulty)
{
    setup.bThisFileInitialized = 0;
    setup.curSelectedPlayer = -1;
    setup.initializationNumHumans =
        static_cast<i8>(giNumHumanPlayers);

    if (header.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && header.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && header.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
        return false;

    // Assign the fixed seats first. Pick one alignment per active slot
    // in map order, including slots which will be computer controlled.
    i32 humanCount = 0;
    i32 slot;
    for (slot = 0; slot < kNumPlayers; ++slot) {
        const CMapHeaderData::TPlayerSlotAttributes& player = header.PlayerSlotAttributes[slot];
        setup.color[slot] = static_cast<i8>(slot);
        setup.playerPos[slot] = -1;
        if (!player.CanBeHuman && !player.CanBeComputer) {
            setup.handicap[slot] = -1;
            setup.alignment[slot] = eTownNeutral;
            setup.canFlipFromToComputer[slot] = -1;
            continue;
        }

        setup.handicap[slot] = NEW_MAP_HANDICAP_NONE;
        setup.alignment[slot] = pick_alignment(player.legal_alignments, false);
        setup.canFlipFromToComputer[slot] = player.CanBeHuman && player.CanBeComputer;
        if (!player.CanBeHuman)
            setup.playerPos[slot] = g_setupPlayerPosComputer;
        else if (!player.CanBeComputer)
            setup.playerPos[slot] = static_cast<i8>(humanCount++);
    }

    // Human-only seats take priority over earlier flexible slots.
    for (slot = 0; slot < kNumPlayers; ++slot) {
        if (setup.canFlipFromToComputer[slot] != 1)
            continue;
        if (humanCount < giNumHumanPlayers)
            setup.playerPos[slot] = static_cast<i8>(humanCount++);
        else
            setup.playerPos[slot] = g_setupPlayerPosComputer;
    }

    setup.difficulty = static_cast<i8>(difficulty);
    setup.bThisFileInitialized = 1;
    return true;
}

// Use a supplied header first, then an open stream, then the file
// selected in the setup dialog.
void game::initialize_new_game(i32 difficulty, i32 campaignMap,
                               NewSMapHeader* psMapHeaderDefault, TAbstractFile* infile)
{
    if (psMapHeaderDefault) {
        this->sMapHeader = *psMapHeaderDefault;
    } else if (infile) {
        this->sMapHeader.Read(infile, campaignMap);
    } else {
        this->sMapHeader.Get(sSetup.m_path, sSetup.cFilename, campaignMap);
    }

    applyMapHeaderAvailability();

    if (setUpPlayers(sSetup, sMapHeader, difficulty))
        SetMapSize(this->sMapHeader.Size, this->sMapHeader.Size);
}

// Never called. The selection window already supplies the player names.
void game::SetupNetPlayerNames()
{
}

// The briefing returns its own restart button ID. The main loop
// expects the menu command for restart.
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

void game::GetLossConditionText(char* rText)
{
    if (sMapHeader.m_lossCondition.Type != eLCNone) {
        switch (sMapHeader.m_lossCondition.Type) {
        case eLCLoseTown: {
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_lossCondition.TownX, sMapHeader.m_lossCondition.TownY, sMapHeader.m_lossCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_LOSE_TOWN_FORMAT],
                    targetTown->IsCastle()
                        ? (*GameText)[GENERAL_TEXT_CASTLE_LOWERCASE]
                        : (*GameText)[GENERAL_TEXT_ATTACK_TARGET_TOWN],
                    targetTown->get_name());
            break;
        }
        case eLCLoseHero: {
            hero* targetHero = GetHero(sMapHeader.m_lossCondition.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_LOSE_HERO_FORMAT], targetHero->get_name());
            break;
        }
        case eLCTimeExpires: {
            i32 lossMonth = (sMapHeader.m_lossCondition.NumDays - 1) / DAYS_PER_MONTH + 1;
            i32 lossWeek = (sMapHeader.m_lossCondition.NumDays
                - (lossMonth - 1) * DAYS_PER_MONTH - 1) / DAYS_PER_WEEK + 1;
            i32 dayOfWeek = (sMapHeader.m_lossCondition.NumDays - 1) % DAYS_PER_WEEK + 1;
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
                    targetTown->get_name());
            break;
        }
        case eVCDefeatHero: {
            hero* targetHero = GetHero(sMapHeader.m_victoryCondition.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_HERO_FORMAT], targetHero->get_name());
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
            sprintf(rText, (*GameText)[GENERAL_TEXT_UPGRADE_FORMAT], targetTown->get_name());
            break;
        }
        case eVCBuildHolyGrailStruct: {
            type_point town_loc(sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ);
            type_point anytown_loc = NO_MAP_LOCATION;
            if (town_loc != anytown_loc) {
                town* targetTown = GetTown(GetTownId(
                    sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_IN_TOWN_FORMAT],
                        targetTown->get_name());
            } else {
                strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_ANYWHERE]);
            }
            break;
        }
        case eVCDefeatMonster: {
            const VictoryConditionStruct& objective = sMapHeader.m_victoryCondition;
            const i32 size = sMapHeader.Size;
            const EMapThird column = mapThird(objective.MonsterX, size * 0.33, size * 0.66);
            EMapThird row = mapThird(objective.MonsterY, size * 0.33, size * 0.66);
#if !HOMM3_FIX_BUGS
            // Retail bug: north and south repeat the tests of x. The game
            // labels every monster in the middle column as central.
            if (column == MAP_THIRD_MIDDLE)
                row = MAP_THIRD_MIDDLE;
#endif
            const i32 format = objective.MonsterZ
                ? GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_UNDERGROUND_FORMAT
                : GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_FORMAT;
            sprintf(rText, (*GameText)[format], GetArmyName(objective.CreatureType),
                    mapDirectionText(column, row));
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
            // Never read. The lookup uses the original
            // coordinates directly after constructing this point.
            type_point town_loc(sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ);
            town* targetTown = GetTown(GetTownId(
                sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_TRANSPORT_ARTIFACT_FORMAT],
                    akArtifactTraits[sMapHeader.m_victoryCondition.ArtifactNum].m_name,
                    targetTown->get_name());
            break;
        }
        }
        if (sMapHeader.m_victoryCondition.AllowNormalVictory)
            strcat(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD_ALLOWED]);
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD]);
    }
}

// Never called. Describe one alliance and return whether it includes the
// local player. The setup range includes both endpoints.
i32 game::GetSideDesc(char* rText, i32 iStartPos, i32 iEndPos)
{
    i32 i;
    i32 iThisSetupPos = -1;
    for (i = 0; i < sMapHeader.numPlayers; i++) {
        if (sSetup.playerPos[i] == GetLocalPlayerGamePos())
            iThisSetupPos = i;
    }
    i32 bYourSide = iThisSetupPos >= iStartPos && iThisSetupPos <= iEndPos;
    i32 numMembers = iEndPos - iStartPos + 1;
    i32 numOthers = numMembers - (bYourSide != 0);
    i32 count;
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
                    sprintf(cTemp, "%s", gColors[sSetup.color[i]]);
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
            sprintf(cTemp, "%s", gColors[sSetup.color[i]]);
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
