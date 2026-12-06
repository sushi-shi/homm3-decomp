#include "text.h"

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
#include "textresource.h"
#include "town.h"
#include "window.h"
#include "winmgr.h"

long get_alignment_count(int legal_alignments)
{
    long count = 0;
    for (int i = 0; i < kNumTownTypes; ++i) {
        if (legal_alignments & (1 << i))
            ++count;
    }
    return count;
}

TTownType pick_alignment(int legal_alignments, bool getFirstAvail)
{
    long count = get_alignment_count(legal_alignments);
    int which = 1;

    if (!getFirstAvail && count > 0)
        which = Random(1, count);

    for (int i = 0; i < kNumTownTypes; ++i) {
        if (legal_alignments & (1 << i)) {
            if (--which == 0)
                return static_cast<TTownType>(i);
        }
    }
    return TOWN_CASTLE;
}

// InitNewGame accepts game.h's three EMapFormatVersion values and tests
// them in the order Shadow of Death, Restoration of Erathia, Armageddon's
// Blade.
// SGameSetupOptions::playerPos carries a human's seat ordinal, or this
// sentinel for a slot the computer takes.
const int g_setupPlayerPosComputer = 10;

void game::InitNewGame(int difficulty, int campaignMap,
                       NewSMapHeader* mapHeader, TAbstractFile* infile)
{
    int humanCount = 0;

    sSetup.bThisFileInitialized = 0;
    sSetup.curSelectedPlayer = -1;
    sSetup.initializationNumHumans =
        static_cast<signed char>(giNumHumanPlayers);

    if (mapHeader) {
        this->sMapHeader = *mapHeader;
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
    for (slot = 0; slot < kNumPlayers; slot++)
        sSetup.color[slot] = static_cast<signed char>(slot);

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

    sSetup.bThisFileInitialized = 1;
    sSetup.difficulty = static_cast<signed char>(difficulty);
}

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
    LossConditionStruct& loss = sMapHeader.m_lossCondition;
    if (loss.Type != -1) {
        switch (loss.Type) {
        case eLCLoseTown: {
            town* targetTown = GetTown(GetTownId(
                loss.TownX, loss.TownY, loss.TownZ));
            const char* targetType;
            if (targetTown->IsCastle())
                targetType = GameText->GetText(GENERAL_TEXT_CASTLE_LOWERCASE);
            else
                targetType = GameText->GetText(GENERAL_TEXT_ATTACK_TARGET_TOWN);
            sprintf(rText, GameText->GetText(GENERAL_TEXT_LOSS_CONDITION_LOSE_TOWN_FORMAT), targetType,
                    targetTown->cName.c_str());
            break;
        }
        case eLCLoseHero: {
            hero* targetHero = GetHero(loss.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_LOSE_HERO_FORMAT], targetHero->name);
            break;
        }
        case eLCTimeExpires: {
            int lossMonth = (loss.NumDays - 1) / 28 + 1;
            int lossWeek = (loss.NumDays - (lossMonth - 1) * 28 - 1) / 7 + 1;
            int dayOfWeek = (loss.NumDays - 1) % 7 + 1;
            sprintf(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_TIME_LIMIT_FORMAT], lossMonth, lossWeek, dayOfWeek);
            break;
        }
        }
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_LOSS_CONDITION_STANDARD]);
    }
}

// Lines 764/766 call GetArmyName with count 2, and its text lookups name
// TTextResource::operator[].
void game::GetVictoryConditionText(char* rText)
{
    VictoryConditionStruct& victory = sMapHeader.m_victoryCondition;
    if (victory.Type != -1) {
        switch (victory.Type) {
        case eVCCaptureTown: {
            town* targetTown = GetTown(GetTownId(
                victory.TownX, victory.TownY, victory.TownZ));
            const char* targetType;
            if (targetTown->IsCastle())
                targetType = (*GameText)[GENERAL_TEXT_CASTLE_LOWERCASE];
            else
                targetType = (*GameText)[GENERAL_TEXT_ATTACK_TARGET_TOWN];
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_CAPTURE_TOWN_FORMAT], targetType,
                    targetTown->cName.c_str());
            break;
        }
        case eVCDefeatHero: {
            hero* targetHero = GetHero(victory.HeroID);
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_HERO_FORMAT], targetHero->name);
            break;
        }
        case eVCAquireArtifact:
            if (victory.ArtifactNum == eArtifactHolyGrail) {
                strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FIND_GRAIL]);
            } else {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FIND_ARTIFACT_FORMAT],
                        akArtifactTraits[victory.ArtifactNum].m_name);
            }
            break;
        case eVCAccumulateResource:
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_ACCUMULATE_RESOURCE_FORMAT], victory.NumResources,
                    gResourceNames[victory.ResourceType]);
            break;
        case eVCUpgradeTown: {
            town* targetTown = GetTown(GetTownId(
                victory.TownX, victory.TownY, victory.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_UPGRADE_FORMAT], targetTown->cName.c_str());
            break;
        }
        case eVCBuildHolyGrailStruct: {
            type_point town_loc(victory.TownX, victory.TownY, victory.TownZ);
            type_point anytown_loc(-1, -1, -1);
            if (town_loc != anytown_loc) {
                town* targetTown = GetTown(GetTownId(
                    victory.TownX, victory.TownY, victory.TownZ));
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_IN_TOWN_FORMAT],
                        targetTown->cName.c_str());
            } else {
                strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_BUILD_GRAIL_ANYWHERE]);
            }
            break;
        }
        case eVCDefeatMonster: {
            int monsterX = victory.MonsterX;
            int monsterY = victory.MonsterY;
            int monsterZ = victory.MonsterZ;
            int size = sMapHeader.Size;
            int direction;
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
                        GetArmyName(victory.CreatureType, 2),
                        cDirections[direction]);
            } else {
                sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_DEFEAT_MONSTER_UNDERGROUND_FORMAT],
                        GetArmyName(victory.CreatureType, 2),
                        cDirections[direction]);
            }
            break;
        }
        case eVCAccumulateCreature:
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_ACCUMULATE_CREATURES_FORMAT], victory.NumCreatures,
                    akCreatureTypeTraits[victory.CreatureType].m_plural_name);
            break;
        case eVCFlagAllCreatureGenerators:
            strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FLAG_DWELLINGS]);
            break;
        case eVCFlagAllMines:
            strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_FLAG_MINES]);
            break;
        case eVCTransportArtifact: {
            town* targetTown = GetTown(GetTownId(
                victory.TownX, victory.TownY, victory.TownZ));
            sprintf(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_TRANSPORT_ARTIFACT_FORMAT],
                    akArtifactTraits[victory.ArtifactNum].m_name,
                    targetTown->cName.c_str());
            break;
        }
        }
        if (victory.AllowNormalVictory)
            strcat(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD_ALLOWED]);
    } else {
        strcpy(rText, (*GameText)[GENERAL_TEXT_VICTORY_CONDITION_STANDARD]);
    }
}
