#include "game.h"
#include "terrain.h"

inline void LossConditionStruct::recordLoss(signed char player)
{
    playerLoser = player;
    GameLost = true;
}

bool VictoryConditionStruct::applies_to_player(long player_id) const
{
    return AppliesToComputer || gpGame->IsHumanTeam(gpGame->GetTeam(player_id));
}

bool VictoryConditionStruct::CheckForArtifactWin()
{
    SCampaign& campaign = gpGame->sCampaign;
    if ((campaign.iCurrentCampaign == CAMPAIGN_AB
            && campaign.iCurMap == GAME_SCENARIO_1)
        || (campaign.iCurrentCampaign == CAMPAIGN_FINAL
            && (campaign.iCurMap == GAME_SCENARIO_8
                || campaign.iCurMap == GAME_SCENARIO_9))) {
        if (!gpCurPlayer->IsHuman())
            return false;

        // These artifact constants are taken by reference.
        std::vector<TArtifact> pieces;
        pieces.reserve(3);
        if (campaign.iCurrentCampaign == CAMPAIGN_AB) {
            pieces.push_back(eArtifactSwordOfHellfire);
            pieces.push_back(eArtifactShieldOfTheDamned);
            pieces.push_back(eArtifactBreastplateOfBrimstone);
        } else if (campaign.iCurMap == GAME_SCENARIO_8) {
            pieces.push_back(eArtifactCelestialNecklaceOfBliss);
            pieces.push_back(eArtifactSandalsOfTheSaint);
            pieces.push_back(eArtifactHelmOfHeavenlyEnlightenment);
        } else {
            pieces.push_back(eArtifactSwordOfJudgement);
            pieces.push_back(eArtifactArmorOfWonder);
            pieces.push_back(eArtifactLionsShieldOfCourage);
        }

        for (int i = 0; i < gpCurPlayer->numHeroes; ++i) {
            hero* h = gpGame->GetHero(gpCurPlayer->heroes[i]);
            for (std::vector<TArtifact>::iterator it = pieces.begin();
                 it != pieces.end();) {
                if (h->HasArtifact(*it))
                    it = pieces.erase(it);
                else
                    ++it;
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
    if (!gpCurPlayer)
        return false;
    if (gpGame->playerDead[giCurPlayer])
        return false;

    int team = gpGame->GetTeam(giCurPlayer);
    if ((team >= 0 && gpGame->IsHumanTeam(team)) || AppliesToComputer) {
        int j;
        for (j = 0; j < gpCurPlayer->numHeroes; ++j) {
            if (gpGame->GetHero(gpCurPlayer->heroes[j])
                    ->HasArtifact(ArtifactNum)) {
                playerWinner = static_cast<char>(giCurPlayer);
                GameWon = true;
                return true;
            }
        }
        int comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
        if (comboIdx == -1)
            return false;

        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[comboIdx].m_components;
        for (j = 0; j < gpCurPlayer->numHeroes; ++j) {
            int remaining = components.count();
            hero* h = gpGame->GetHero(gpCurPlayer->heroes[j]);
            for (int i = 0;; ++i) {
                int hasComponent = components.test(i);
                if (hasComponent) {
                    bool carriesComponent = h->HasArtifact(i);
                    if (!carriesComponent)
                        break;
                    if (--remaining == 0) {
                        playerWinner =
                            static_cast<char>(giCurPlayer);
                        GameWon = true;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForTotalCreatures()
{
    if (Type == eVCAccumulateCreature) {
        long total = 0;
        if (gpCurPlayer && !gpGame->playerDead[giCurPlayer]) {
            if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
                int i;
                for (i = 0; i < gpCurPlayer->numHeroes; ++i)
                    total += gpGame->GetHero(gpCurPlayer->heroes[i])
                        ->heroArmy.get_creature_total(CreatureType);
                for (i = 0; i < gpCurPlayer->numTowns; ++i)
                    total += gpGame->GetTown(gpCurPlayer->towns[i])
                        ->get_army().get_creature_total(CreatureType);
                if (total >= NumCreatures) {
                    playerWinner = static_cast<char>(giCurPlayer);
                    GameWon = true;
                    return true;
                }
            }
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForTotalResources()
{
    if (Type == eVCAccumulateResource
        && gpCurPlayer
        && !gpGame->playerDead[giCurPlayer]) {
        if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
            if (gpCurPlayer->resources[ResourceType] >= NumResources) {
                playerWinner = static_cast<char>(giCurPlayer);
                GameWon = true;
                return true;
            }
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForUpgradedTown()
{
    if (Type != eVCUpgradeTown) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    bool hallOk = false;
    bool castleOk = false;
    town* checkedTown =
        gpGame->GetTown(gpGame->GetTownId(TownX, TownY, TownZ));
    signed char owner = checkedTown->playerOwner;
    if (owner == -1)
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
        GameWon = true;
        playerWinner = owner;
        return true;
    }
    return false;
}

bool VictoryConditionStruct::CheckForGrailBuildingWin()
{
    if (Type != eVCBuildHolyGrailStruct) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    type_point any_town_loc(-1, -1, -1);
    type_point grail_town_loc(TownX, TownY, TownZ);
    int player = 0;
    for (;;) {
        if (gpGame->OnSameTeam(player, giCurPlayer)) {
            for (int j = 0; j < gpGame->player[player].numTowns; ++j) {
                town* thisTown = gpGame->GetTown(
                    gpGame->player[player].towns[j]);
                type_point this_town_loc = thisTown->get_location();
                bool hasGrail = false;
                if (this_town_loc == grail_town_loc || any_town_loc == grail_town_loc)
                    hasGrail = thisTown->HasBuilding(HOLY_GRAIL_ID, true);
                if (hasGrail) {
                    playerWinner = thisTown->playerOwner;
                    GameWon = true;
                    return true;
                }
            }
        }
        ++player;
        if (player >= kNumPlayers)
            return false;
    }
}

bool VictoryConditionStruct::CheckForHeroDefeatWin(
    const int winning_player, const hero* loser)
{
    if (Type == eVCDefeatHero
        && loser
        && gpCurPlayer
        && !gpGame->playerDead[giCurPlayer]
        && loser->id == HeroID) {
        playerWinner = winning_player;
        GameWon = true;
        return true;
    }
    return false;
}

bool VictoryConditionStruct::IsGrailTarget(town* thisTown)
{
    type_point any_town_loc(-1, -1, -1);
    type_point grail_town_loc(TownX, TownY, TownZ);
    type_point this_town_loc = thisTown->get_location();
    return IsGrailTarget(this_town_loc, grail_town_loc, any_town_loc);
}

bool VictoryConditionStruct::IsTownCaptureTarget(town* thisTown)
{
    if (Type != eVCCaptureTown)
        return false;

    if (thisTown->id != gpGame->GetTownId(TownX, TownY, TownZ))
        return false;
    return true;
}

bool VictoryConditionStruct::CheckForTownCaptureWin()
{
    if (Type != eVCCaptureTown) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (!gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) && !AppliesToComputer)
        return false;

    int townId = gpGame->GetTownId(TownX, TownY, TownZ);
    if (townId < 0)
        return false;

    town* capturedTown = gpGame->GetTown(townId);
    playerWinner = capturedTown->playerOwner;
    GameWon = true;
    return true;
}

bool VictoryConditionStruct::CheckForDefeatedMonsterWin(
    const hero* thisHero, const type_point monster_loc)
{
    if (Type == eVCDefeatAllMonsters) {
        type_point vc_monster_loc;
        for (vc_monster_loc.z = 0; vc_monster_loc.z < gpGame->GetNumMapLevels(); ++vc_monster_loc.z) {
            for (vc_monster_loc.y = 0; vc_monster_loc.y < MAP_HEIGHT; ++vc_monster_loc.y) {
                for (vc_monster_loc.x = 0; vc_monster_loc.x < MAP_WIDTH; ++vc_monster_loc.x) {
                    NewmapCell* cell = gpGame->get_cell(vc_monster_loc);
                    if (cell->is_trigger && cell->type == MONSTER) {
                        if (!(vc_monster_loc == monster_loc))
                            return false;
                    }
                }
            }
        }
        GameWon = true;
        return true;
    }
    if (Type == eVCDefeatMonster
        && gpCurPlayer
        && !gpGame->playerDead[giCurPlayer]) {
        type_point vc_monster_loc(MonsterX, MonsterY, MonsterZ);
        if (monster_loc == vc_monster_loc) {
            playerWinner = thisHero->playerOwner;
            GameWon = true;
            return true;
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForFlaggedGeneratorWin()
{
    if (Type != eVCFlagAllCreatureGenerators) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (!gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) && !AppliesToComputer)
        return false;

    for (unsigned int i = 0; i < gpGame->generatorPool.size(); ++i) {
        int owner = gpGame->generatorPool[i].get_owner();
        if (!gpGame->OnSameTeam(owner, giCurPlayer))
            return false;
    }
    playerWinner = static_cast<char>(giCurPlayer);
    GameWon = true;
    return true;
}

bool VictoryConditionStruct::CheckForFlaggedMineWin()
{
    if (Type != eVCFlagAllMines) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (!gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) && !AppliesToComputer)
        return false;

    for (unsigned int i = 0; i < gpGame->minePool.size(); ++i) {
        int owner = gpGame->GetMine(i)->playerOwner;
        if (!gpGame->OnSameTeam(owner, giCurPlayer))
            return false;
    }
    playerWinner = static_cast<char>(giCurPlayer);
    GameWon = true;
    return true;
}

bool VictoryConditionStruct::checkForTimeSurvival()
{
    if (Type == eVCSurviveTime) {
        short days = gpGame->get_current_turn();
        if (days > m_numDays) {
            GameWon = true;
            return true;
        }
    }
    return false;
}

bool VictoryConditionStruct::CheckForArtifactTransportWin(
    const hero* thisHero, const type_point town_loc)
{
    if (Type != eVCTransportArtifact) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        type_point vc_town_loc(TownX, TownY, TownZ);
        if (vc_town_loc == town_loc) {
            if (thisHero->HasArtifact(ArtifactNum)) {
                playerWinner = thisHero->playerOwner;
                GameWon = true;
                return true;
            }
            int comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
            if (comboIdx == -1)
                return false;

            const std::bitset<kNumArtifacts>& components =
                g_combinationArtifacts[comboIdx].m_components;
            int remaining = components.count();
            for (int i = 0;; ++i) {
                if (components.test(i)) {
                    if (!thisHero->HasArtifact(i))
                        return false;
                    if (--remaining == 0) {
                        playerWinner = static_cast<char>(giCurPlayer);
                        GameWon = true;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

// CheckForDefeatedHeroLoss's campaign table: the campaigns with a special
// hero-death loss rule switch on ECampaignOrdinal; the map ordinals each
// arm gates on stay value-ordinal; the protected heroes (m_id, and in
// CAMPAIGN_GOOD3 Catherine's portrait m_portrait) and the artifacts come
// from the hero-id and artifact domains. The Yog campaign's eHeroSolmyr is
// its Yog (SetRandomHeroArmies gives id 45 the army of row eHeroYog
// there).

// Campaign rules protect specific heroes and carried quest artifacts; the
// ordinary lose-hero condition applies after those rules.
//
// Maps 3 and 4 are compared after the map-2 arm, with the map value kept
// across the artifact calls.
bool LossConditionStruct::CheckForDefeatedHeroLoss(const hero* loser)
{
    if (gbInCampaign) {
        int map;
        const SCampaign& campaign = gpGame->sCampaign;
        switch (campaign.iCurrentCampaign) {
        case CAMPAIGN_GOOD3:
            if (campaign.iCurMap == GAME_SCENARIO_2
                && (loser->id == eHeroLordHaart
                    || loser->portrait == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_AB:
            if ((campaign.iCurMap == GAME_SCENARIO_6
                 || campaign.iCurMap == GAME_SCENARIO_7)
                && (loser->id == eHeroGelu || loser->id == eHeroRoland
                    || loser->id == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_FESTIVAL:
            if (loser->id == eHeroKilgor)
                return true;
            if ((campaign.iCurMap == GAME_SCENARIO_1
                 || campaign.iCurMap == GAME_SCENARIO_2)
                && (loser->id == eHeroGird || loser->id == eHeroGurnisson
                    || loser->id == eHeroWystan))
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
            map = campaign.iCurMap;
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
                const std::bitset<kNumArtifacts>& components =
                    g_combinationArtifacts[0].m_components;
                for (int i = 0; i < kNumArtifacts; ++i) {
                    if (components.test(i)
                        && loser->HasArtifact(i))
                        return true;
                }
            }
            break;
        }
        case CAMPAIGN_GEM:
            map = campaign.iCurMap;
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
        case CAMPAIGN_SANDRO:
            if ((campaign.iCurMap == GAME_SCENARIO_2
                 || campaign.iCurMap == GAME_SCENARIO_3)
                && (loser->id == eHeroSandro || loser->id == eHeroThant))
                return true;
            break;
        case CAMPAIGN_FINAL:
            map = campaign.iCurMap;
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
        case CAMPAIGN_SECRET:
            if ((campaign.iCurMap == GAME_SCENARIO_0
                 || campaign.iCurMap == GAME_SCENARIO_2)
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

bool LossConditionStruct::heroKilled(const hero* loser)
{
    if (CheckForDefeatedHeroLoss(loser)) {
        Type = eLCLoseHero;
        HeroID = loser->id;
        GameLost = true;
        return true;
    }
    return false;
}

// The early type guard, the returned-location temporary as the equality
// operand and the stored loss member as the result.
bool LossConditionStruct::CheckForDefeatedTownLoss(
    const int old_owner, const town* lost_town)
{
    if (Type != eLCLoseTown)
        return false;

    type_point lc_townloc(TownX, TownY, TownZ);
    if (lc_townloc == lost_town->get_location()) {
        recordLoss(static_cast<signed char>(old_owner));
        return GameLost;
    }
    return false;
}

bool LossConditionStruct::CheckForTimeLimitExpired()
{
    if (Type == eLCTimeExpires) {
        // The full unsigned calendar expression; get_current_turn() returns a
        // short and would narrow it.
        int days = (static_cast<unsigned short>(gpGame->month) * 4
            + static_cast<unsigned short>(gpGame->week) - 5) * 7
          + gpGame->day;
        if (days > NumDays) {
            recordLoss(static_cast<signed char>(giCurPlayer));
            return true;
        }
    }
    return false;
}
