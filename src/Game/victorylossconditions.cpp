#include "game.h"
#include "era_repairs.h"
#include "terrain.h"

bool VictoryConditionStruct::applies_to_player(i32 player_id) const
{
    return AppliesToComputer || gpGame->IsHumanTeam(gpGame->GetTeam(player_id));
}

// Three campaign scenarios let several heroes supply the pieces
// together. The normal combination check requires one hero to carry
// every component or the assembled artifact.
//
//                           Hero 1   Hero 2   Hero 3
//    Pieces carried           A        B        C
//    Campaign still needs     BC  ->   C   ->   none
//    One hero still needs     BC       AC       AB
bool VictoryConditionStruct::CheckForArtifactWin()
{
    t_campaign_state& campaign = gpGame->sCampaign;
    if ((campaign.getCurrentCampaign() == CAMPAIGN_AB
            && campaign.get_scenario_id() == GAME_SCENARIO_1)
        || (campaign.getCurrentCampaign() == CAMPAIGN_FINAL
            && (campaign.get_scenario_id() == GAME_SCENARIO_8
                || campaign.get_scenario_id() == GAME_SCENARIO_9))) {
        if (gpCurPlayer->IsHuman() == false) {
            return false;
        }

        std::vector<TArtifact> pieces;
        pieces.reserve(3);
        if (campaign.getCurrentCampaign() == CAMPAIGN_AB) {
            pieces.push_back(eArtifactSwordOfHellfire);
            pieces.push_back(eArtifactShieldOfTheDamned);
            pieces.push_back(eArtifactBreastplateOfBrimstone);
        } else if (campaign.get_scenario_id() == GAME_SCENARIO_8) {
            pieces.push_back(eArtifactCelestialNecklaceOfBliss);
            pieces.push_back(eArtifactSandalsOfTheSaint);
            pieces.push_back(eArtifactHelmOfHeavenlyEnlightenment);
        } else {
            pieces.push_back(eArtifactSwordOfJudgement);
            pieces.push_back(eArtifactArmorOfWonder);
            pieces.push_back(eArtifactLionsShieldOfCourage);
        }

        for (i32 i = 0; i < gpCurPlayer->numHeroes; ++i) {
            hero* h = gpGame->GetHero(gpCurPlayer->heroes[i]);
            for (std::vector<TArtifact>::iterator it = pieces.begin();
                 it != pieces.end();) {
                if (h->HasArtifact(*it)) {
                    // Erasing shifts the next piece into the same position.
                    pieces.erase(it);
                } else {
                    ++it;
                }
            }
            if (pieces.empty()) {
                playerWinner = static_cast<char>(giCurPlayer);
                GameWon = true;
                return true;
            }
        }
        return false;
    }

    if (Type != eVCAquireArtifact) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        i32 j;
        for (j = 0; j < gpCurPlayer->numHeroes; ++j) {
            hero* h = gpGame->GetHero(gpCurPlayer->heroes[j]);
            if (h->HasArtifact(ArtifactNum)) {
                playerWinner = static_cast<char>(giCurPlayer);
                GameWon = true;
                return true;
            }
        }
        i32 comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
        if (comboIdx != NO_ARTIFACT_COMBINATION) {
            const std::bitset<kNumArtifactTypes>& components =
                g_combinationArtifacts[comboIdx].m_components;
            for (j = 0; j < gpCurPlayer->numHeroes; ++j) {
                i32 remaining = components.count();
                hero* h = gpGame->GetHero(gpCurPlayer->heroes[j]);
                for (i32 i = 0; true; ++i) {
                    if (components[i] == false) {
                        continue;
                    }
                    if (h->HasArtifact(TArtifact(i))) {
                        if (--remaining == 0) {
                            playerWinner = static_cast<char>(giCurPlayer);
                            GameWon = true;
                            return true;
                        }
                    } else {
                        break;
                    }
                }
            }
        }
    }
    return false;
}

// Count the current player's hero armies and town garrisons.
bool VictoryConditionStruct::CheckForTotalCreatures()
{
    if (Type != eVCAccumulateCreature)
        return false;

    i32 i;
    i32 total = 0;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        for (i = 0; i < gpCurPlayer->numHeroes; i++) {
            hero* thisHero = gpGame->GetHero(gpCurPlayer->heroes[i]);
            total += thisHero->heroArmy.get_creature_total(CreatureType);
        }
        for (i = 0; i < gpCurPlayer->numTowns; i++) {
            town* thisTown = gpGame->GetTown(gpCurPlayer->towns[i]);
            total += thisTown->get_army().get_creature_total(CreatureType);
        }
        if (total >= NumCreatures) {
            playerWinner = giCurPlayer;
            GameWon = true;
            return GameWon;
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForTotalResources()
{
    if (Type != eVCAccumulateResource)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        if (gpCurPlayer->resources[ResourceType] >= NumResources) {
            playerWinner = giCurPlayer;
            GameWon = true;
            return GameWon;
        }
    }
    return false;
}

// The town owner wins when both levels are present, including
// upgrades that satisfy the requested building level.
bool VictoryConditionStruct::CheckForUpgradedTown()
{
    if (Type != eVCUpgradeTown)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    bool hallOk = false;
    bool castleOk = false;
    town* checkedTown =
        gpGame->GetTown(gpGame->GetTownId(TownX, TownY, TownZ));
    if (checkedTown->playerOwner == NO_PLAYER)
        return false;

    switch (HallLevel) {
    case VICTORY_HALL_TOWN:
        hallOk = checkedTown->HasBuilding(HALL_TOWN_ID, true);
        break;
    case VICTORY_HALL_CITY:
        hallOk = checkedTown->HasBuilding(HALL_CITY_ID, true);
        break;
    case VICTORY_HALL_CAPITOL:
        hallOk = checkedTown->HasBuilding(HALL_CAPITOL_ID, true);
        break;
    }
    switch (CastleLevel) {
    case VICTORY_CASTLE_FORT:
        castleOk = checkedTown->HasBuilding(CASTLE_FORT_ID, true);
        break;
    case VICTORY_CASTLE_CITADEL:
        castleOk = checkedTown->HasBuilding(CASTLE_CITADEL_ID, true);
        break;
    case VICTORY_CASTLE_CASTLE:
        castleOk = checkedTown->HasBuilding(CASTLE_CASTLE_ID, true);
        break;
    }
    if (hallOk && castleOk) {
        playerWinner = checkedTown->playerOwner;
        GameWon = true;
        return GameWon;
    }
    return false;
}

// Any allied town qualifies when all three target coordinates are
// -1. Otherwise only the town on the specified square can win.
bool VictoryConditionStruct::CheckForGrailBuildingWin()
{
    if (Type != eVCBuildHolyGrailStruct) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    i32 j;
    i32 player;
    type_point any_town_loc = NO_MAP_LOCATION;
    type_point grail_town_loc(TownX, TownY, TownZ);
    for (player = 0; player < kNumPlayers; ++player) {
        if (gpGame->OnSameTeam(player, giCurPlayer)) {
            for (j = 0; j < gpGame->player[player].numTowns; ++j) {
                town* thisTown = gpGame->GetTown(
                    gpGame->player[player].towns[j]);
                type_point this_town_loc(thisTown->mapX, thisTown->mapY,
                                         thisTown->mapZ);
                bool hasGrail = false;
                if (this_town_loc == grail_town_loc || any_town_loc == grail_town_loc)
                    hasGrail = thisTown->HasBuilding(HOLY_GRAIL_ID, true);
                if (hasGrail) {
                    playerWinner = thisTown->playerOwner;
                    GameWon = true;
                    return GameWon;
                }
            }
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForHeroDefeatWin(
    const i32 winning_player, const hero* loser)
{
    if (Type != eVCDefeatHero)
        return false;
    if (!loser)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (loser->id == HeroID) {
        playerWinner = winning_player;
        GameWon = true;
        return GameWon;
    }
    return false;
}

bool VictoryConditionStruct::IsGrailTarget(town* thisTown)
{
    type_point any_town_loc = NO_MAP_LOCATION;
    type_point grail_town_loc(TownX, TownY, TownZ);
    type_point this_town_loc(thisTown->mapX, thisTown->mapY, thisTown->mapZ);
    if (this_town_loc == grail_town_loc || any_town_loc == grail_town_loc)
        return true;
    return false;
}

bool VictoryConditionStruct::IsTownCaptureTarget(town* thisTown)
{
    if (Type != eVCCaptureTown)
        return false;

    i32 townId = gpGame->GetTownId(TownX, TownY, TownZ);
    if (thisTown->id == townId)
        return true;
    return false;
}

bool VictoryConditionStruct::CheckForTownCaptureWin()
{
    if (Type != eVCCaptureTown)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        i32 townId = gpGame->GetTownId(TownX, TownY, TownZ);
        if (townId < 0)
            return false;

        town* capturedTown = gpGame->GetTown(townId);
        playerWinner = capturedTown->playerOwner;
        GameWon = true;
        return GameWon;
    }
    return false;
}

// In the all-monsters campaigns the defeated stack may still be on
// the map. Skip its square and check every other trigger square on
// each level. The victory dialog needs only GameWon in this case.
bool VictoryConditionStruct::CheckForDefeatedMonsterWin(
    const hero* thisHero, const type_point monster_loc)
{
    if (Type == eVCDefeatAllMonsters) {
        type_point vc_monster_loc;
        for (vc_monster_loc.z = 0; vc_monster_loc.z < gpGame->worldMap.GetNumLevels(); vc_monster_loc.z++) {
            for (vc_monster_loc.y = 0; vc_monster_loc.y < MAP_HEIGHT; vc_monster_loc.y++) {
                for (vc_monster_loc.x = 0; vc_monster_loc.x < MAP_WIDTH; vc_monster_loc.x++) {
                    NewmapCell* cell = gpGame->get_cell(vc_monster_loc);
                    if (cell->is_trigger && cell->type == MONSTER
                        && vc_monster_loc != monster_loc)
                        return false;
                }
            }
        }
        GameWon = true;
        return true;
    }

    if (Type != eVCDefeatMonster)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    type_point vc_monster_loc(MonsterX, MonsterY, MonsterZ);
    if (vc_monster_loc == monster_loc) {
        playerWinner = thisHero->playerOwner;
        GameWon = true;
        return GameWon;
    }
    return false;
}

bool VictoryConditionStruct::CheckForFlaggedGeneratorWin()
{
    if (Type != eVCFlagAllCreatureGenerators)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        i32 kind, subtype;
        const bool personal = Era::personalDwellingGoal(kind, subtype);
        i32 required=0;
        for (u32 i = 0; i < gpGame->generatorPool.size(); i++) {
            const generator& site=gpGame->generatorPool[i];
            if (personal && (site.genClass != kind || site.genType != subtype))
                continue;
            ++required;
            if (personal ? site.get_owner()!=giCurPlayer : !gpGame->OnSameTeam(site.get_owner(),giCurPlayer))
                return false;
        }
        if (personal && !required)
            return false;
        playerWinner = giCurPlayer;
        GameWon = true;
        return GameWon;
    }
    return false;
}

bool VictoryConditionStruct::CheckForFlaggedMineWin()
{
    if (Type != eVCFlagAllMines)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        for (u32 i = 0; i < gpGame->minePool.size(); i++) {
            if (!gpGame->OnSameTeam(gpGame->minePool[i].playerOwner,
                                    giCurPlayer))
                return false;
        }
        playerWinner = giCurPlayer;
        GameWon = true;
        return GameWon;
    }
    return false;
}

// A survival objective of N days succeeds at the start of day N+1.
bool VictoryConditionStruct::check_time_limit()
{
    if (Type != eVCSurviveTime)
        return false;

    i32 days = gpGame->get_current_turn();
    if (days > m_numDays) {
        GameWon = true;
        return true;
    }
    return false;
}

// The visiting hero must bring either the requested artifact or all
// its pieces to the exact town square.
bool VictoryConditionStruct::CheckForArtifactTransportWin(
    const hero* thisHero, const type_point town_loc)
{
    if (Type != eVCTransportArtifact)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        type_point vc_town_loc(TownX, TownY, TownZ);
        if (town_loc == vc_town_loc) {
            if (thisHero->HasArtifact(ArtifactNum)) {
                playerWinner = thisHero->playerOwner;
                GameWon = true;
                return true;
            }
            i32 comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
            if (comboIdx != NO_ARTIFACT_COMBINATION) {
                const std::bitset<kNumArtifactTypes>& components =
                    g_combinationArtifacts[comboIdx].m_components;
                i32 remaining = components.count();
                for (i32 i = 0; true; i++) {
                    if (!components[i])
                        continue;
                    if (thisHero->HasArtifact(TArtifact(i))) {
                        if (--remaining == 0) {
                            playerWinner = giCurPlayer;
                            GameWon = true;
                            return true;
                        }
                    } else {
                        break;
                    }
                }
            }
        }
    }
    return false;
}

// Campaign rules can protect more than one hero and can also make
// the loss of a carried quest artifact end the scenario. heroKilled
// records the result after this check.
//
// The Yog campaign uses the hero slot named eHeroSolmyr. The Festival
// campaign checks the slot named eHeroWystan, displayed as Oris.
bool LossConditionStruct::CheckForDefeatedHeroLoss(const hero* loser)
{
    if (gbInCampaign) {
        const t_campaign_state& campaign = gpGame->sCampaign;
        switch (campaign.getCurrentCampaign()) {
        case CAMPAIGN_GOOD3:
            if (campaign.get_scenario_id() == GAME_SCENARIO_2
                && (loser->id == eHeroLordHaart
                    || loser->portrait == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_AB:
            if (campaign.get_scenario_id() != GAME_SCENARIO_6
                && campaign.get_scenario_id() != GAME_SCENARIO_7)
                break;
            if (loser->id == eHeroGelu || loser->id == eHeroRoland
                || loser->id == eHeroCatherine)
                return true;
            break;
        case CAMPAIGN_FESTIVAL:
            if (loser->id == eHeroKilgor)
                return true;
            if (campaign.get_scenario_id() != GAME_SCENARIO_1
                && campaign.get_scenario_id() != GAME_SCENARIO_2)
                break;
            if (loser->id == eHeroGird || loser->id == eHeroGurnisson
                || loser->id == eHeroWystan)
                return true;
            break;
        case CAMPAIGN_FIRE:
            if (loser->id == eHeroAdrienne)
                return true;
            break;
        case CAMPAIGN_SLAYER:
            if (loser->id == eHeroDracon)
                return true;
            break;
        case CAMPAIGN_YOG: {
            if (loser->id == eHeroSolmyr)
                return true;
            i32 map = campaign.get_scenario_id();
            if (map == GAME_SCENARIO_2) {
                if (loser->HasArtifact(eArtifactOrbOfTheFirmament)
                    || loser->HasArtifact(eArtifactOrbOfDrivingRain)
                    || loser->HasArtifact(eArtifactOrbOfSilt)
                    || loser->HasArtifact(eArtifactOrbOfTempestuousFire)
                    || loser->HasArtifact(eArtifactOrbOfInhibition)
                    || loser->HasArtifact(eArtifactSwordOfHellfire))
                    return true;
            }
            if (map == GAME_SCENARIO_2 || map == GAME_SCENARIO_3 || map == GAME_SCENARIO_4) {
                if (loser->HasArtifact(eArtifactAngelicAlliance))
                    return true;
                const std::bitset<kNumArtifactTypes>& components =
                    g_combinationArtifacts[0].m_components;
                for (i32 i = 0; i < kNumArtifactTypes; ++i) {
                    if (components[i]
                        && loser->HasArtifact(TArtifact(i)))
                        return true;
                }
            }
            break;
        }
        case CAMPAIGN_GEM: {
            i32 map = campaign.get_scenario_id();
            if (map == GAME_SCENARIO_1 && loser->id == eHeroClancy)
                return true;
            if (map == GAME_SCENARIO_2
                && (loser->id == eHeroClancy
                    || loser->HasArtifact(eArtifactVampiresCowl)))
                return true;
            if (map == GAME_SCENARIO_3
                && (loser->id == eHeroClancy
                    || loser->HasArtifact(eArtifactDeadMansBoots)))
                return true;
            break;
        }
        case CAMPAIGN_SANDRO:
            if ((campaign.get_scenario_id() == GAME_SCENARIO_2
                 || campaign.get_scenario_id() == GAME_SCENARIO_3)
                && (loser->id == eHeroSandro || loser->id == eHeroThant))
                return true;
            break;
        case CAMPAIGN_FINAL: {
            i32 map = campaign.get_scenario_id();
            if (map == GAME_SCENARIO_4) {
                if (loser->id == eHeroYog)
                    return true;
            } else if (map == GAME_SCENARIO_5) {
                if (loser->id == eHeroGelu)
                    return true;
            } else if (map == GAME_SCENARIO_8) {
                if (loser->id == eHeroGem || loser->id == eHeroGelu)
                    return true;
            } else if (map == GAME_SCENARIO_9) {
                if (loser->id == eHeroYog || loser->id == eHeroCragHack)
                    return true;
            } else if (map == GAME_SCENARIO_10 || map == GAME_SCENARIO_11) {
                if (loser->id == eHeroGem || loser->id == eHeroGelu
                    || loser->id == eHeroCragHack
                    || loser->id == eHeroYog)
                    return true;
            }
            break;
        }
        case CAMPAIGN_SECRET:
            if ((campaign.get_scenario_id() == GAME_SCENARIO_0
                 || campaign.get_scenario_id() == GAME_SCENARIO_2)
                && loser->id == eHeroSandro)
                return true;
            break;
        }
    }
    if (Type != eLCLoseHero)
        return false;
    if (loser->id == HeroID)
        return true;
    return false;
}

bool LossConditionStruct::heroKilled(const hero* loser, i32 old_owner)
{
    if (CheckForDefeatedHeroLoss(loser)) {
        Type = eLCLoseHero;
        HeroID = loser->id;
        playerLoser = old_owner;
        GameLost = true;
        return true;
    }
    return false;
}

// The town already changed hands. Record its previous owner as the loser.
bool LossConditionStruct::CheckForDefeatedTownLoss(
    const i32 old_owner, const town* lost_town)
{
    if (Type != eLCLoseTown)
        return false;

    type_point lc_townloc(TownX, TownY, TownZ);
    type_point this_townloc(lost_town->mapX, lost_town->mapY,
                             lost_town->mapZ);
    if (lc_townloc == this_townloc) {
        playerLoser = old_owner;
        GameLost = true;
        return GameLost;
    }
    return false;
}

// The last allowed day still counts as a full day of play.
//
//   month 1     week 1   week 2   week 3   week 4   | month 2
//   day number    1-7     8-14     15-21    22-28   | 29 ...
bool LossConditionStruct::CheckForTimeLimitExpired()
{
    if (Type != eLCTimeExpires)
        return false;

    i32 days = gpGame->day + (gpGame->week - 1) * DAYS_PER_WEEK
        + (gpGame->month - 1) * DAYS_PER_MONTH;
    if (days > NumDays) {
        playerLoser = giCurPlayer;
        GameLost = true;
        return GameLost;
    }
    return false;
}
