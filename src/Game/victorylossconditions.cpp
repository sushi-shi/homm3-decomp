// Every check returns early on a wrong condition type or an absent or dead
// current player, and returns the stored GameWon/GameLost after setting
// them, as the SoD 3.1 /Od bodies (0x717d90..0x719c00) do; all of them but
// CheckForArtifactWin are exact at /Od.
//
// CheckForTotalCreatures totals town garrisons through the NON-const
// town::get_army() half of the DC pair (the summoning-portal
// precedent: never defined, /OPT:ICF folded both bodies onto the const
// row 0x5c1460).
#include "va.h"

#include "game.h"
#include "terrain.h"

// Retail callers at 0x004275e2 and 0x00529bd7 test AL.
VA(0x005f15a0, 0x63)
DC_ADDRESS(0x18fdc4, 0x34)
MAC_ADDRESS(0x1fd30c, 0xc0)
OD_ADDRESS(0x717d90, 0x58)
DC_LOC(25, 2)
bool VictoryConditionStruct::applies_to_player(long player_id) const
{
    return AppliesToComputer || gpGame->IsHumanTeam(gpGame->GetTeam(player_id));
}

// The /Od SoD 3.1 body (0x717e00) reads the campaign and the map through
// t_campaign_state's getters (four and three calls), discards erase's result, calls
// IsHumanTeam(GetTeam(giCurPlayer)) directly, names each hero, tests
// `components[i]` with a constant-true loop condition and nests the combo
// scan under `comboIdx != -1`. That body is exact at /Od, but its root cost
// here is 902 where the game needs 915..916 (state oracle, inline knob):
// bitset::_Xran then calls out_of_range's constructor (99.75%). English SoD
// 3.1 (0x5f2260) has the game's instructions too, so the source did not
// change; the cost lives in a form /Od cannot show. Kept on this form.
// Keep the campaign reference, native artifact-vector lifetime, and
// explicit GetTeam/IsHumanTeam calls (DC line 41). The ordinary path
// rejects the wrong condition, an absent current player, and a disabled
// player separately. DC's first guard returns from a braced block (line 34,
// two nested scopes).
// The three winner stores cast to the member's own char type (Dreamcast
// CodeView). A signed char cast adds one conversion tuple per store (caller
// cb 918 against 915): bitset::_Xran then has 64 left, expands the string
// constructor (cost 61) and calls out_of_range's (58). Retail expands
// out_of_range and calls the string constructor, which needs 58..60 (97.01%
// with the signed char casts).
VA(0x005f1610, 0x4FE)
DC_ADDRESS(0x18fdf8, 0x9e)
MAC_ADDRESS(0x1fd3cc, 0x44c)  // MAC_ABSTRACTION_FROM(tokens1:db1ab8f0ef7c,61.2100): the DC-braced separate guards keep the Windows out_of_range expansion inside bitset::test (retail +0x4c1, exact); Mac joins them into one shared failure exit.
DC_LOC(31, 26)
bool VictoryConditionStruct::CheckForArtifactWin()
{
    t_campaign_state& campaign = gpGame->sCampaign;
    if ((campaign.iCurrentCampaign == CAMPAIGN_AB
            && campaign.iCurMap == GAME_SCENARIO_1)
        || (campaign.iCurrentCampaign == CAMPAIGN_FINAL
            && (campaign.iCurMap == GAME_SCENARIO_8
                || campaign.iCurMap == GAME_SCENARIO_9))) {
        if (!gpCurPlayer->IsHuman())
            return false;

        // These artifact constants are taken by reference; the original type
        // spelling is unknown.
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

VA(0x005f1b10, 0x169)
DC_ADDRESS(0x18fe98, 0xea)
MAC_ADDRESS(0x1fd818, 0x1e4)
DC_LOC(61, 34)
bool VictoryConditionStruct::CheckForTotalCreatures()
{
    if (Type != eVCAccumulateCreature)
        return false;

    int i;
    long total = 0;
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

VA(0x005f1c80, 0xB9)
DC_ADDRESS(0x18ff84, 0xb4)
MAC_ADDRESS(0x1fd9fc, 0x130)
DC_LOC(100, 20)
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

VA(0x005f1d40, 0x1A4)
DC_ADDRESS(0x190038, 0xec)
MAC_ADDRESS(0x1fdb2c, 0x298)
DC_LOC(125, 52)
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
    if (checkedTown->playerOwner == -1)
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

VA(0x005f1ef0, 0x203)
DC_ADDRESS(0x190124, 0x120)
MAC_ADDRESS(0x1fddc4, 0x2d0)
OD_ADDRESS(0x7187f0, 0x1a9)
DC_LOC(184, 44)
bool VictoryConditionStruct::CheckForGrailBuildingWin()
{
    if (Type != eVCBuildHolyGrailStruct) {
        return false;
    }
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    // DC records the target and wildcard locals at the same outer lifetime.
    int j;
    int player;
    type_point any_town_loc(-1, -1, -1);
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

VA(0x005f2100, 0x53)
DC_ADDRESS(0x190244, 0x80)
MAC_ADDRESS(0x1fe094, 0x90)
DC_LOC(233, 23)
bool VictoryConditionStruct::CheckForHeroDefeatWin(
    const int winning_player, const hero* loser)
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

VA(0x005f2160, 0xFD)
DC_ADDRESS(0x1902c4, 0x7a)
MAC_ADDRESS(0x1fe124, 0x184)
DC_LOC(264, 8)
bool VictoryConditionStruct::IsGrailTarget(town* thisTown)
{
    type_point any_town_loc(-1, -1, -1);
    type_point grail_town_loc(TownX, TownY, TownZ);
    type_point this_town_loc(thisTown->mapX, thisTown->mapY, thisTown->mapZ);
    if (this_town_loc == grail_town_loc || any_town_loc == grail_town_loc)
        return true;
    return false;
}

VA(0x005f2260, 0x34)
DC_ADDRESS(0x190340, 0x3a)
MAC_ADDRESS(0x1fe2a8, 0x6c)
DC_LOC(302, 11)
bool VictoryConditionStruct::IsTownCaptureTarget(town* thisTown)
{
    if (Type != eVCCaptureTown)
        return false;

    int townId = gpGame->GetTownId(TownX, TownY, TownZ);
    if (thisTown->id == townId)
        return true;
    return false;
}

VA(0x005f22a0, 0xE6)
DC_ADDRESS(0x19037c, 0x8e)
MAC_ADDRESS(0x1fe314, 0x154)
DC_LOC(319, 25)
bool VictoryConditionStruct::CheckForTownCaptureWin()
{
    if (Type != eVCCaptureTown)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        int townId = gpGame->GetTownId(TownX, TownY, TownZ);
        if (townId < 0)
            return false;

        town* capturedTown = gpGame->GetTown(townId);
        playerWinner = capturedTown->playerOwner;
        GameWon = true;
        return GameWon;
    }
    return false;
}

VA(0x005f2390, 0x267)
DC_ADDRESS(0x19040c, 0x7a)
MAC_ADDRESS(0x1fe468, 0x3a8)
DC_LOC(352, 17)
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

VA(0x005f2600, 0x117)
DC_ADDRESS(0x190488, 0xb0)
MAC_ADDRESS(0x1fe810, 0x194)
DC_LOC(376, 22)
bool VictoryConditionStruct::CheckForFlaggedGeneratorWin()
{
    if (Type != eVCFlagAllCreatureGenerators)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        for (unsigned int i = 0; i < gpGame->generatorPool.size(); i++) {
            if (!gpGame->OnSameTeam(gpGame->generatorPool[i].get_owner(),
                                    giCurPlayer))
                return false;
        }
        playerWinner = giCurPlayer;
        GameWon = true;
        return GameWon;
    }
    return false;
}

VA(0x005f2720, 0xEB)
DC_ADDRESS(0x190538, 0xe6)
MAC_ADDRESS(0x1fe9a4, 0x190)
DC_LOC(405, 22)
bool VictoryConditionStruct::CheckForFlaggedMineWin()
{
    if (Type != eVCFlagAllMines)
        return false;
    if (!gpCurPlayer || gpGame->playerDead[giCurPlayer])
        return false;

    if (gpGame->IsHumanTeam(gpGame->GetTeam(giCurPlayer)) || AppliesToComputer) {
        for (unsigned int i = 0; i < gpGame->minePool.size(); i++) {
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

VA(0x005f2810, 0x45)
MAC_ADDRESS(0x1feb34, 0x6c)  // hd-crossbuild
bool VictoryConditionStruct::checkForTimeSurvival()
{
    if (Type != eVCSurviveTime)
        return false;

    int days = gpGame->get_current_turn();
    if (days > m_numDays) {
        GameWon = true;
        return true;
    }
    return false;
}

// DC lines448..458 retain the positive point-match scope.
VA(0x005f2860, 0x1DE)
DC_ADDRESS(0x190620, 0xb2)
MAC_ADDRESS(0x1feba0, 0x2bc)
DC_LOC(434, 25)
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
            int comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
            if (comboIdx != -1) {
                const std::bitset<kNumArtifacts>& components =
                    g_combinationArtifacts[comboIdx].m_components;
                int remaining = components.count();
                for (int i = 0; true; i++) {
                    if (!components[i])
                        continue;
                    if (thisHero->HasArtifact(i)) {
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

// CheckForDefeatedHeroLoss's campaign table: the campaigns with a
// special hero-death loss rule switch on ECampaignOrdinal; the map
// ordinals each arm gates on stay value-ordinal; the protected heroes
// (m_id, and in CAMPAIGN_GOOD3 Catherine's portrait m_portrait) and the
// artifacts come from the hero-id and artifact domains. The Yog campaign's
// eHeroSolmyr is its Yog (SetRandomHeroArmies gives id 45 the army of
// row eHeroYog there); the festival arm's 110 is eHeroWystan by the
// Dreamcast roster, Complete's row 110 Oris (heroid.h). All values are
// retail compares at 0x5f2a40, and the switch's case ORDER is the
// retail jump-table arm layout (3,7,10,12,9,14,15,17,18,19 - source
// order IS layout order for a jump-table switch).

// Campaign rules protect specific heroes and carried quest artifacts; the
// ordinary lose-hero condition applies after those rules. DC's older body
// writes the loss state here; Complete delegates those writes to heroKilled.
// Keep the const HasArtifact calls.
//
// Maps 3 and 4 are compared after the map-2 arm, with the map value kept
// across the artifact calls. The final explicit ID branch and constant
// returns are ordinary Boolean control flow, also present in DC lines
// 488..491; Complete separates checking from recording the loss.
VA(0x005f2a40, 0x3C8)
DC_ADDRESS(0x1906d4, 0x78)
MAC_ADDRESS(0x1fee5c, 0x448)  // anchor-global
OD_ADDRESS(0x7194a0, 0x47e)
DC_LOC(463, 29)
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
            if ((campaign.get_scenario_id() == GAME_SCENARIO_6
                 || campaign.get_scenario_id() == GAME_SCENARIO_7)
                && (loser->id == eHeroGelu || loser->id == eHeroRoland
                    || loser->id == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_FESTIVAL:
            if (loser->id == eHeroKilgor)
                return true;
            if ((campaign.get_scenario_id() == GAME_SCENARIO_1
                 || campaign.get_scenario_id() == GAME_SCENARIO_2)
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
            int map = campaign.get_scenario_id();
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
                    if (components[i]
                        && loser->HasArtifact(i))
                        return true;
                }
            }
            break;
        }
        case CAMPAIGN_GEM: {
            int map = campaign.get_scenario_id();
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
            int map = campaign.get_scenario_id();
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

VA(0x005f2e10, 0x2F)
MAC_ADDRESS(0x1ff2a4, 0x60)
OD_ADDRESS(0x719a40, 0x49)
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

// The lost town's position is built from its coordinates, and the loss is
// stored in place and returned through the member, as Dreamcast 510/511 and
// the SoD 3.1 /Od body (0x719aa0) do.
VA(0x005f2e40, 0xD9)
DC_ADDRESS(0x19074c, 0x70)
MAC_ADDRESS(0x1ff304, 0x140)
DC_LOC(498, 14)
bool LossConditionStruct::CheckForDefeatedTownLoss(
    const int old_owner, const town* lost_town)
{
    if (Type != eLCLoseTown)
        return false;

    type_point lc_townloc(TownX, TownY, TownZ);
    type_point lost_town_loc(lost_town->mapX, lost_town->mapY,
                             lost_town->mapZ);
    if (lc_townloc == lost_town_loc) {
        playerLoser = old_owner;
        GameLost = true;
        return GameLost;
    }
    return false;
}

VA(0x005f2f20, 0x50)
DC_ADDRESS(0x1907bc, 0xa0)
MAC_ADDRESS(0x1ff444, 0x78)
DC_LOC(518, 12)
bool LossConditionStruct::CheckForTimeLimitExpired()
{
    if (Type != eLCTimeExpires)
        return false;

    int days = gpGame->day + (gpGame->week - 1) * 7 + (gpGame->month - 1) * 28;
    if (days > NumDays) {
        playerLoser = giCurPlayer;
        GameLost = true;
        return GameLost;
    }
    return false;
}

// COMDAT pairing: basic_string<char>::basic_string(const char*, const
// allocator&), this object's one string constructor.
VA_COMPGEN(0x0048b370, 0xC1, CLASS_CTOR, basic_string)
