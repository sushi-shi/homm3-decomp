// CheckForTotalCreatures totals town garrisons through the NON-const
// town::get_army() half of the DC pair (the summoning-portal
// precedent: never defined, /OPT:ICF folded both bodies onto the const
// row 0x5c1460).
#include "va.h"

#include "game.h"
#include "terrain.h"

inline void LossConditionStruct::recordLoss(signed char player)
{
    playerLoser = player;
    GameLost = true;
}

// The canonical team helper, with its nested isHuman call; the caller
// keeps explicit integer success/failure returns.
VA(0x005f15a0, 0x63)
DC_ADDRESS(0x18fdc4, 0x34)
MAC_ADDRESS(0x1fd30c, 0xc0)
int VictoryConditionStruct::applies_to_player(long player_id) const
{
    if (!AppliesToComputer) {
        int team = gpGame->GetTeam(player_id);
        if (gpGame->IsHumanTeam(team))
            return 1;
        return 0;
    }
    return 1;
}

// The two campaign runs whose special victory assembles a combination
// from carried pieces. The ordinals are the engine campaign ids; the
// titles are provisional readings of the piece sets (7/1 collects the
// Armor of the Damned triple, 18/8 and 18/9 the two Angelic Alliance
// triples). File-scope named constants per the hero.cpp
// kStartLevelCampaign precedent.
static const int g_armorOfTheDamnedCampaign = CAMPAIGN_AB;
static const int g_angelicAllianceCampaign = CAMPAIGN_FINAL;
static const int g_angelicAllianceFirstMap = 8;
static const int g_angelicAllianceSecondMap = 9;

// Keep the campaign reference, native artifact-vector lifetime, and
// explicit GetTeam/IsHumanTeam calls (DC line 41). The ordinary path
// rejects the wrong condition, an absent current player, and a disabled
// player separately. DC's first guard returns from a braced block (line 34,
// two nested scopes). Original DC public CheckForArtifactWin@@QAA_NXZ
// proves a bool result.
VA(0x005f1610, 0x4FE)
DC_ADDRESS(0x18fdf8, 0x9e)
MAC_ADDRESS(0x1fd3cc, 0x44c)  // MAC_ABSTRACTION_FROM(tokens1:db1ab8f0ef7c,61.2100): the DC-braced separate guards keep the Windows out_of_range expansion inside bitset::test (retail +0x4c1, exact); Mac joins them into one shared failure exit.
bool VictoryConditionStruct::CheckForArtifactWin()
{
    SCampaign& campaign = gpGame->sCampaign;
    if ((campaign.iCurrentCampaign == g_armorOfTheDamnedCampaign
            && campaign.iCurMap == 1)
        || (campaign.iCurrentCampaign == g_angelicAllianceCampaign
            && (campaign.iCurMap
                    == g_angelicAllianceFirstMap
                || campaign.iCurMap
                    == g_angelicAllianceSecondMap))) {
        if (!g_currentPlayer->IsHuman())
            return false;

        // These artifact constants are taken by reference; the original type
        // spelling is unknown.
        std::vector<TArtifact> pieces;
        pieces.reserve(3);
        if (campaign.iCurrentCampaign == g_armorOfTheDamnedCampaign) {
            pieces.push_back(eArtifactSwordOfHellfire);
            pieces.push_back(eArtifactShieldOfTheDamned);
            pieces.push_back(eArtifactBreastplateOfBrimstone);
        } else if (campaign.iCurMap == g_angelicAllianceFirstMap) {
            pieces.push_back(eArtifactCelestialNecklaceOfBliss);
            pieces.push_back(eArtifactSandalsOfTheSaint);
            pieces.push_back(eArtifactHelmOfHeavenlyEnlightenment);
        } else {
            pieces.push_back(eArtifactSwordOfJudgement);
            pieces.push_back(eArtifactArmorOfWonder);
            pieces.push_back(eArtifactLionsShieldOfCourage);
        }

        for (int i = 0; i < g_currentPlayer->numHeroes; ++i) {
            hero* h = gpGame->GetHero(g_currentPlayer->heroes[i]);
            for (std::vector<TArtifact>::iterator it = pieces.begin();
                 it != pieces.end();) {
                if (h->HasArtifact(*it))
                    it = pieces.erase(it);
                else
                    ++it;
            }
            if (pieces.empty()) {
                playerWinner = static_cast<signed char>(g_netLocalGamePos);
                GameWon = 1;
                return true;
            }
        }
        return false;
    }

    if (Type != eVCAquireArtifact) {
        return false;
    }
    if (!g_currentPlayer)
        return false;
    if (gpGame->playerDead[g_netLocalGamePos])
        return false;

    int team = gpGame->GetTeam(g_netLocalGamePos);
    if ((team >= 0 && gpGame->IsHumanTeam(team)) || AppliesToComputer) {
        int j;
        for (j = 0; j < g_currentPlayer->numHeroes; ++j) {
            if (gpGame->GetHero(g_currentPlayer->heroes[j])
                    ->HasArtifact(ArtifactNum)) {
                playerWinner = static_cast<signed char>(g_netLocalGamePos);
                GameWon = 1;
                return true;
            }
        }
        int comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
        if (comboIdx == -1)
            return false;

        const std::bitset<kNumArtifacts>& components =
            g_combinationArtifacts[comboIdx].m_components;
        for (j = 0; j < g_currentPlayer->numHeroes; ++j) {
            int remaining = components.count();
            hero* h = gpGame->GetHero(g_currentPlayer->heroes[j]);
            for (int i = 0;; ++i) {
                int hasComponent = components.test(i);
                if (hasComponent) {
                    bool carriesComponent = h->HasArtifact(i);
                    if (!carriesComponent)
                        break;
                    if (--remaining == 0) {
                        playerWinner =
                            static_cast<signed char>(g_netLocalGamePos);
                        GameWon = 1;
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
unsigned char VictoryConditionStruct::CheckForTotalCreatures()
{
    if (Type == eVCAccumulateCreature) {
        long total = 0;
        if (g_currentPlayer && !gpGame->playerDead[g_netLocalGamePos]) {
            if (gpGame->is_human_ally(g_netLocalGamePos) || AppliesToComputer) {
                int i;
                for (i = 0; i < g_currentPlayer->numHeroes; ++i)
                    total += gpGame->GetHero(g_currentPlayer->heroes[i])
                        ->heroArmy.get_creature_total(CreatureType);
                for (i = 0; i < g_currentPlayer->numTowns; ++i)
                    total += gpGame->GetTown(g_currentPlayer->towns[i])
                        ->get_army().get_creature_total(CreatureType);
                if (total >= NumCreatures) {
                    playerWinner = static_cast<signed char>(g_netLocalGamePos);
                    GameWon = 1;
                    return 1;
                }
            }
        }
    }
    return 0;
}

VA(0x005f1c80, 0xB9)
DC_ADDRESS(0x18ff84, 0xb4)
MAC_ADDRESS(0x1fd9fc, 0x130)
unsigned char VictoryConditionStruct::CheckForTotalResources()
{
    if (Type == eVCAccumulateResource
        && g_currentPlayer
        && !gpGame->playerDead[g_netLocalGamePos]) {
        if (gpGame->is_human_ally(g_netLocalGamePos) || AppliesToComputer) {
            if (g_currentPlayer->resources[ResourceType] >= NumResources) {
                playerWinner = static_cast<signed char>(g_netLocalGamePos);
                GameWon = 1;
                return 1;
            }
        }
    }
    return 0;
}

VA(0x005f1d40, 0x1A4)
DC_ADDRESS(0x190038, 0xec)
MAC_ADDRESS(0x1fdb2c, 0x298)
unsigned char VictoryConditionStruct::CheckForUpgradedTown()
{
    if (Type != eVCUpgradeTown) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    unsigned char hallOk = 0;
    unsigned char castleOk = 0;
    town* checkedTown =
        gpGame->GetTown(gpGame->GetTownId(TownX, TownY, TownZ));
    signed char owner = checkedTown->playerOwner;
    if (owner == -1)
        return 0;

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
        GameWon = 1;
        playerWinner = owner;
        return 1;
    }
    return 0;
}

VA(0x005f1ef0, 0x203)
DC_ADDRESS(0x190124, 0x120)
MAC_ADDRESS(0x1fddc4, 0x2d0)
unsigned char VictoryConditionStruct::CheckForGrailBuildingWin()
{
    if (Type != eVCBuildHolyGrailStruct) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    // DC records the target and wildcard locals at the same outer lifetime.
    type_point anyTownLoc(-1, -1, -1);
    type_point grailTownLoc(TownX, TownY, TownZ);
    int player = 0;
    for (;;) {
        if (gpGame->OnSameTeam(player, g_netLocalGamePos)) {
            for (int j = 0; j < gpGame->player[player].numTowns; ++j) {
                town* thisTown = gpGame->GetTown(
                    gpGame->player[player].towns[j]);
                type_point thisTownLoc = thisTown->get_location();
                bool hasGrail = false;
                if (IsGrailTarget(thisTownLoc, grailTownLoc, anyTownLoc))
                    hasGrail = thisTown->HasBuilding(HOLY_GRAIL_ID, true);
                if (hasGrail) {
                    playerWinner = thisTown->playerOwner;
                    GameWon = 1;
                    return 1;
                }
            }
        }
        ++player;
        if (player >= kNumPlayers)
            return 0;
    }
}

VA(0x005f2100, 0x53)
DC_ADDRESS(0x190244, 0x80)
MAC_ADDRESS(0x1fe094, 0x90)
bool VictoryConditionStruct::CheckForHeroDefeatWin(
    const int winning_player, const hero* loser)
{
    if (Type == eVCDefeatHero
        && loser
        && g_currentPlayer
        && !gpGame->playerDead[g_netLocalGamePos]
        && loser->id == HeroID) {
        playerWinner = winning_player;
        GameWon = 1;
        return true;
    }
    return false;
}

VA(0x005f2160, 0xFD)
DC_ADDRESS(0x1902c4, 0x7a)
MAC_ADDRESS(0x1fe124, 0x184)
unsigned char VictoryConditionStruct::IsGrailTarget(town* thisTown)
{
    type_point any_town_loc(-1, -1, -1);
    type_point grail_town_loc(TownX, TownY, TownZ);
    type_point this_town_loc = thisTown->get_location();
    return IsGrailTarget(this_town_loc, grail_town_loc, any_town_loc);
}

VA(0x005f2260, 0x34)
DC_ADDRESS(0x190340, 0x3a)
MAC_ADDRESS(0x1fe2a8, 0x6c)
bool VictoryConditionStruct::IsTownCaptureTarget(town* thisTown)
{
    if (Type != eVCCaptureTown)
        return false;

    if (thisTown->id != gpGame->GetTownId(TownX, TownY, TownZ))
        return false;
    return true;
}

VA(0x005f22a0, 0xE6)
DC_ADDRESS(0x19037c, 0x8e)
MAC_ADDRESS(0x1fe314, 0x154)
unsigned char VictoryConditionStruct::CheckForTownCaptureWin()
{
    if (Type != eVCCaptureTown) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    if (!gpGame->is_human_ally(g_netLocalGamePos) && !AppliesToComputer)
        return 0;

    int townId = gpGame->GetTownId(TownX, TownY, TownZ);
    if (townId < 0)
        return 0;

    town* capturedTown = gpGame->GetTown(townId);
    playerWinner = capturedTown->playerOwner;
    GameWon = 1;
    return 1;
}

VA(0x005f2390, 0x267)
DC_ADDRESS(0x19040c, 0x7a)
MAC_ADDRESS(0x1fe468, 0x3a8)
bool VictoryConditionStruct::CheckForDefeatedMonsterWin(
    const hero* thisHero, const type_point monster_loc)
{
    if (Type == eVCDefeatAllMonsters) {
        type_point pos;
        for (pos.z = 0; pos.z < gpGame->GetNumMapLevels(); ++pos.z) {
            for (pos.y = 0; pos.y < MAP_HEIGHT; ++pos.y) {
                for (pos.x = 0; pos.x < MAP_WIDTH; ++pos.x) {
                    NewmapCell* cell = gpGame->get_cell(pos);
                    if (cell->is_trigger && cell->type == MONSTER) {
                        if (!(pos == monster_loc))
                            return false;
                    }
                }
            }
        }
        GameWon = 1;
        return true;
    }
    if (Type == eVCDefeatMonster
        && g_currentPlayer
        && !gpGame->playerDead[g_netLocalGamePos]) {
        type_point pos(MonsterX, MonsterY, MonsterZ);
        if (monster_loc == pos) {
            playerWinner = thisHero->playerOwner;
            GameWon = 1;
            return true;
        }
    }
    return false;
}

VA(0x005f2600, 0x117)
DC_ADDRESS(0x190488, 0xb0)
MAC_ADDRESS(0x1fe810, 0x194)
unsigned char VictoryConditionStruct::CheckForFlaggedGeneratorWin()
{
    if (Type != eVCFlagAllCreatureGenerators) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    if (!gpGame->is_human_ally(g_netLocalGamePos) && !AppliesToComputer)
        return 0;

    for (unsigned int i = 0; i < gpGame->generatorPool.size(); ++i) {
        int owner = gpGame->generatorPool[i].get_owner();
        if (!gpGame->OnSameTeam(owner, g_netLocalGamePos))
            return 0;
    }
    playerWinner = static_cast<signed char>(g_netLocalGamePos);
    GameWon = 1;
    return 1;
}

VA(0x005f2720, 0xEB)
DC_ADDRESS(0x190538, 0xe6)
MAC_ADDRESS(0x1fe9a4, 0x190)
unsigned char VictoryConditionStruct::CheckForFlaggedMineWin()
{
    if (Type != eVCFlagAllMines) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    if (!gpGame->is_human_ally(g_netLocalGamePos) && !AppliesToComputer)
        return 0;

    for (unsigned int i = 0; i < gpGame->minePool.size(); ++i) {
        int owner = gpGame->GetMine(i)->playerOwner;
        if (!gpGame->OnSameTeam(owner, g_netLocalGamePos))
            return 0;
    }
    playerWinner = static_cast<signed char>(g_netLocalGamePos);
    GameWon = 1;
    return 1;
}

VA(0x005f2810, 0x45)
MAC_ADDRESS(0x1feb34, 0x6c)  // hd-crossbuild
unsigned char VictoryConditionStruct::checkForTimeSurvival()
{
    if (Type == eVCSurviveTime) {
        short days = gpGame->get_current_turn();
        if (days > m_numDays) {
            GameWon = 1;
            return 1;
        }
    }
    return 0;
}

// DC lines448..458 retain the positive point-match scope.
VA(0x005f2860, 0x1DE)
DC_ADDRESS(0x190620, 0xb2)
MAC_ADDRESS(0x1feba0, 0x2bc)
unsigned char VictoryConditionStruct::CheckForArtifactTransportWin(
    const hero* thisHero, const type_point town_loc)
{
    if (Type != eVCTransportArtifact) {
        return 0;
    }
    if (!g_currentPlayer || gpGame->playerDead[g_netLocalGamePos])
        return 0;

    if (gpGame->is_human_ally(g_netLocalGamePos) || AppliesToComputer) {
        type_point target(TownX, TownY, TownZ);
        if (target == town_loc) {
            if (thisHero->HasArtifact(ArtifactNum)) {
                playerWinner = thisHero->playerOwner;
                GameWon = 1;
                return 1;
            }
            int comboIdx = akArtifactTraits[ArtifactNum].m_comboType;
            if (comboIdx == -1)
                return 0;

            const std::bitset<kNumArtifacts>& components =
                g_combinationArtifacts[comboIdx].m_components;
            int remaining = components.count();
            for (int i = 0;; ++i) {
                if (components.test(i)) {
                    if (!thisHero->HasArtifact(i))
                        return 0;
                    if (--remaining == 0) {
                        playerWinner = static_cast<signed char>(g_netLocalGamePos);
                        GameWon = 1;
                        return 1;
                    }
                }
            }
        }
    }
    return 0;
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
static const int g_map2 = 2;
static const int g_map3 = 3;
static const int g_map4 = 4;
static const int g_map5 = 5;
static const int g_map6 = 6;
static const int g_map7 = 7;
static const int g_map8 = 8;
static const int g_map9 = 9;
static const int g_map10 = 10;
static const int g_map11 = 11;

// Campaign rules protect specific heroes and carried quest artifacts; the
// ordinary lose-hero condition applies after those rules. DC's older body
// writes the loss state here; Complete delegates those writes to heroKilled.
// Original DC public CheckForDefeatedHeroLoss@@QAA_NPBVhero@@@Z proves bool
// and const hero*. Keep that interface and the const HasArtifact calls.
//
// Maps 3 and 4 are compared after the map-2 arm, with the map value kept
// across the artifact calls. The final explicit ID branch and constant
// returns are ordinary Boolean control flow, also present in DC lines
// 488..491; Complete separates checking from recording the loss.
// E:\gamedcs\victorylossconditions.cpp:463
VA(0x005f2a40, 0x3C8)
DC_ADDRESS(0x1906d4, 0x78)
MAC_ADDRESS(0x1fee5c, 0x448)  // anchor-global
bool LossConditionStruct::CheckForDefeatedHeroLoss(const hero* loser)
{
    if (gbInCampaign) {
        int map;
        const SCampaign& campaign = gpGame->sCampaign;
        switch (campaign.iCurrentCampaign) {
        case CAMPAIGN_GOOD3:
            if (campaign.iCurMap == g_map2
                && (loser->id == eHeroLordHaart
                    || loser->portrait == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_AB:
            if ((campaign.iCurMap == g_map6
                 || campaign.iCurMap == g_map7)
                && (loser->id == eHeroGelu || loser->id == eHeroRoland
                    || loser->id == eHeroCatherine))
                return true;
            break;
        case CAMPAIGN_FESTIVAL:
            if (loser->id == eHeroKilgor)
                return true;
            if ((campaign.iCurMap == 1
                 || campaign.iCurMap == g_map2)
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
            if (map == g_map2) {
                if (loser->HasArtifact(eArtifactOrbOfTheFirmament)
                    || loser->HasArtifact(eArtifactOrbOfDrivingRain)
                    || loser->HasArtifact(eArtifactOrbOfSilt)
                    || loser->HasArtifact(eArtifactOrbOfTempestuousFire)
                    || loser->HasArtifact(eArtifactOrbOfInhibition)
                    || loser->HasArtifact(eArtifactSwordOfHellfire))
                    return true;
            }
            if (map == g_map2 || map == g_map3 || map == g_map4) {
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
            if (map == 1 && loser->id == eHeroClancy)
                return true;
            if (map == g_map2
                && (loser->id == eHeroClancy
                    || loser->HasArtifact(eArtifactVampiresCowl)))
                return true;
            if (map == g_map3
                && (loser->id == eHeroClancy
                    || loser->HasArtifact(eArtifactDeadMansBoots)))
                return true;
            break;
        case CAMPAIGN_SANDRO:
            if ((campaign.iCurMap == g_map2
                 || campaign.iCurMap == g_map3)
                && (loser->id == eHeroSandro || loser->id == eHeroThant))
                return true;
            break;
        case CAMPAIGN_FINAL:
            map = campaign.iCurMap;
            if (map == g_map4) {
                if (loser->id == eHeroYog)
                    return true;
            } else if (map == g_map5) {
                if (loser->id == eHeroGelu)
                    return true;
            } else if (map == g_map8) {
                if (loser->id == eHeroGem || loser->id == eHeroGelu)
                    return true;
            } else if (map == g_map9) {
                if (loser->id == eHeroYog || loser->id == eHeroCragHack)
                    return true;
            } else if (map == g_map10 || map == g_map11) {
                if (loser->id == eHeroGem || loser->id == eHeroGelu
                    || loser->id == eHeroCragHack
                    || loser->id == eHeroYog)
                    return true;
            }
            break;
        case CAMPAIGN_SECRET:
            if ((campaign.iCurMap == 0
                 || campaign.iCurMap == g_map2)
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
unsigned char LossConditionStruct::heroKilled(const hero* loser)
{
    if (CheckForDefeatedHeroLoss(loser)) {
        Type = eLCLoseHero;
        HeroID = loser->id;
        GameLost = true;
        return 1;
    }
    return 0;
}

// The early type guard, the returned-location temporary as the equality
// operand and the stored loss member as the result. Original DC public
// CheckForDefeatedTownLoss@@QAA_NHPBVtown@@@Z proves bool and const town*.
// Dreamcast 510/511 store the loser and flag in place (no recordLoss).
VA(0x005f2e40, 0xD9)
DC_ADDRESS(0x19074c, 0x70)
MAC_ADDRESS(0x1ff304, 0x140)
bool LossConditionStruct::CheckForDefeatedTownLoss(
    const int old_owner, const town* lost_town)
{
    if (Type != eLCLoseTown)
        return false;

    type_point target(TownX, TownY, TownZ);
    if (target == lost_town->get_location()) {
        recordLoss(static_cast<signed char>(old_owner));
        return GameLost;
    }
    return false;
}

VA(0x005f2f20, 0x50)
DC_ADDRESS(0x1907bc, 0xa0)
MAC_ADDRESS(0x1ff444, 0x78)
// Original DC public ?CheckForTimeLimitExpired@LossConditionStruct@@QAA_NXZ
// proves bool despite the lowered byte debug primitive.
bool LossConditionStruct::CheckForTimeLimitExpired()
{
    if (Type == eLCTimeExpires) {
        // The full unsigned calendar expression; get_current_turn() returns a
        // short and would narrow it.
        int days = (static_cast<unsigned short>(gpGame->month) * 4
            + static_cast<unsigned short>(gpGame->week) - 5) * 7
          + gpGame->day;
        if (days > NumDays) {
            recordLoss(static_cast<signed char>(g_netLocalGamePos));
            return true;
        }
    }
    return false;
}

// COMDAT pairing: basic_string<char>::basic_string(const char*, const
// allocator&), this object's one string constructor.
VA_COMPGEN(0x0048b370, 0xC1, CLASS_CTOR, basic_string)
