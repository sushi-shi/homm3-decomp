#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_factions.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

int vacantColor()
{
    for (int i = kNumPlayers - 1; i >= 0; --i) {
        const playerData& p = gpGame->player[i];
        if (gpGame->playerDead[i] && !p.IsHuman() && !p.numHeroes && !p.numTowns)
            return i;
    }
    return -1;
}

int freeTeam()
{
    for (int team = kNumPlayers - 1; team >= 0; --team) {
        int i;
        for (i = 0; i < kNumPlayers; ++i)
            if (!gpGame->playerDead[i] && gpGame->sMapHeader.teamInfo[i] == team)
                break;
        if (i == kNumPlayers)
            return team;
    }
    return -1;
}

static bool available(int id)
{
    const hero* who = gpGame->GetHero(id);
    if (who->id != id || who->playerOwner >= 0 || who->mapX >= 0 ||
        gpGame->heroAllocInfo[id] == hero::HERO_AVAILABILITY_PRISON)
        return false;
    for (int i = 0; i < kNumPlayers; ++i)
        if (gpGame->player[i].recruits[0] == id || gpGame->player[i].recruits[1] == id)
            return false;
    return true;
}

int availableHero(int first, int last)
{
    int pool[kNumHeroes];
    int count = 0;
    for (int i = first; i <= last && i < kNumHeroes; ++i)
        if (available(i))
            pool[count++] = i;
    return count ? pool[Random(0, count - 1)] : -1;
}

static void activate(int color, int team, const Bonus& grant, int days)
{
    playerData& p = gpGame->player[color];
    gpGame->playerDead[color] = false;
    if (!gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeComputer &&
        !gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeHuman &&
        gpGame->sMapHeader.numPlayers < kNumPlayers)
        ++gpGame->sMapHeader.numPlayers;
    gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeComputer = true;
    gpGame->sMapHeader.PlayerSlotAttributes[color].CanBeHuman = false;
    gpGame->sMapHeader.PlayerSlotAttributes[color].legal_alignments = (1 << kNumTownTypes) - 1;
    gpGame->sMapHeader.teamInfo[color] = char(team);
    if (gpGame->sMapHeader.numTeams <= team)
        gpGame->sMapHeader.numTeams = char(team + 1);
    p.color = (signed char)color;
    p.personality = Random(0, 2);
    p.isHuman = false;
    p.isLocal = true;
    p.iDeathCountDown = (signed char)(days > 127 ? 127 : days);
    p.currHero = p.currTown = -1;
    int resources[] = { grant.wood, grant.mercury, grant.ore, grant.sulfur,
                        grant.crystal, grant.gems, grant.gold };
    for (int i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] = resources[i];
}

void placeHero(hero* who, int owner, type_point point)
{
    who->PlaceInMap(owner, point, true);
    gpGame->SetVisibility(point.x, point.y, point.z, owner, who->GetVisibility(), false);
    playerData& p = gpGame->player[owner];
    if (p.currHero == -1)
        p.currHero = who->id;
}

// Use a free AI seat. ClaimTown normally dismisses a conquered garrison.
// An unopposed transfer keeps it and adds a visiting hero at the gate.
void foundKingdom(bool announce)
{
    if (!handles(onTyrant))
        return;
    int color = vacantColor(), team = freeTeam();
    if (color < 0 || team < 0)
        return;
    Tyrant e = { gpGame->sSetup.difficulty, 0, maxHeroes() };
    if (gColors[color])
        strncpy(e.name, gColors[color], sizeof(e.name) - 1);
    int i;
    for (i = 0; i < gpGame->townPool.size(); ++i)
        if (gpGame->townPool[i].playerOwner == -1)
            ++e.towns;
    TyrantResult r = {0};
    playerData& p = gpGame->player[color];
    if (!e.towns || e.towns > sizeof(p.towns) || !emit(e, r) || !r.take)
        return;
    activate(color, team, r.resources, -1);
    store(TyrantPlayer, 0, color + 1);
    for (i = eHeroSirMullich; i < kNumHeroes; ++i) {
        if (available(i)) {
            gpGame->m_heroPoolMap[i].reset();
            gpGame->m_heroPoolMap[i].set(color);
            gpGame->heroAllocInfo[i] = -1;
        }
    }
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        town& site = gpGame->townPool[i];
        if (site.playerOwner != -1)
            continue;
        armyGroup garrison = site.get_army();
        gpGame->ClaimTown(i, color, false, false);
        site.get_army() = garrison;
        if (p.currTown < 0)
            p.currTown = site.id;
        if (!site.HasBuilding(TAVERN_ID, false) && r.taverns && site.can_ever_build(TAVERN_ID))
            site.create_building(TAVERN_ID);
        if (!site.HasBuilding(TAVERN_ID, false) || p.numHeroes >= r.heroes ||
            p.numHeroes >= e.limit || site.occupyingHero >= 0 ||
            gpGame->get_cell(site.get_location())->type != TOWN)
            continue;
        int id = availableHero(eHeroSirMullich, kNumHeroes - 1);
        if (id < 0)
            continue;
        hero* who = gpGame->GetHero(id);
        if (!who->heroArmy.HasCreatures())
            gpGame->SetRandomHeroArmies(id, false, false);
        placeHero(who, color, site.get_location());
        site.occupyingHero = who->id;
    }
    if (r.mines)
        for (i = 0; i < gpGame->minePool.size(); ++i)
            if (gpGame->minePool[i].playerOwner == -1 && gpGame->minePool[i].type >= 0 &&
                gpGame->minePool[i].type < NUM_RESOURCES)
                gpGame->ClaimMine(i, color, const_initialization_action);
    if (r.unguarded)
        for (i = 0; i < gpGame->generatorPool.size(); ++i) {
            generator& site = gpGame->generatorPool[i];
            if (site.get_owner() == -1 && !site.guards.HasCreatures()) {
                site.set_owner(color);
                gpGame->SetVisibility(site.mapX, site.mapY, site.mapZ, color, 3, false);
            }
        }
    p.startingNumHeroes = p.numHeroes;
    if (announce && r.message[0])
        NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1, -1, RES_COLOR, color,
                     -1, 0, -1, 0, -1, 0);
}

// Last open square in the original left-to-right scan below the gate.
//         . . T . .
//         + + + + +
//         + + + + +
//         + + + + +
bool stageArmy(const town& site, type_point& destination)
{
    bool found = false;
    for (int y = site.mapY + 1; y <= site.mapY + 3 && y < MAP_HEIGHT; ++y)
        for (int x = site.mapX - 2; x <= site.mapX + 2 && x < MAP_WIDTH; ++x) {
            if (x < 0)
                continue;
            const NewmapCell* cell = gpGame->worldMap.cell(x, y, site.mapZ);
            if (cell->GroundSet < eTerrainWater && cell->Passable && !cell->IsBlocked &&
                !cell->is_trigger && cell->type == NOTHING) {
                destination = type_point(x, y, site.mapZ);
                found = true;
            }
        }
    return found;
}

static void equip(hero* who, const RaidResult& raid)
{
    if (!who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(eArtifactSpellbook, false, false);
    int choices[kNumArtifacts], count = 0;
    for (int i = 10; i <= 69 && i < kNumSpells; ++i)
        if (!gpGame->m_spellDisabledInfo[i] && akSpellTraits[i].m_level <= raid.maxLevel)
            choices[count++] = i;
    for (i = 0; i < raid.spells && count; ++i)
        who->AddSpell(SpellID(choices[Random(0, count - 1)]));
    if (raid.equipment) {
        count = 0;
        for (i = 7; i <= 122; ++i) {
            const TArtifactTraits& t = akArtifactTraits[i];
            if (!t.m_disabled && !gpGame->reservedArtifactInfo[i] &&
                t.m_class >= ArtifactClassTreasure && t.m_class <= ArtifactClassMinor &&
                t.m_comboType < 0)
                choices[count++] = i;
        }
        if (count)
            who->GiveArtifact(TArtifact(choices[Random(0, count - 1)]), false, false);
    }
    who->mana = short(who->GetMaxMana());
}

static bool armyFor(const hero& who, const RaidResult& raid, armyGroup& troops)
{
    int faction = who.hero_class / 2;
    if (faction < 0 || faction >= kNumTownTypes)
        return false;
    RaiderArmy e = { raid.weeks, raid.tier };
    RaiderArmyResult r = {0};
    for (int i = 0; i < 7; ++i) {
        e.base[i] = gDwellingType[faction][i];
        e.upgrades[i] = gDwellingType[faction][7 + i];
        e.upgraded[i] = Random(0, 1);
        int id = e.upgraded[i] ? e.upgrades[i] : e.base[i];
        if (!unitAvailable(id))
            return false;
        e.growth[i] = akCreatureTypeTraits[id].growthRate;
        e.rolls[i] = Random(0, 32767);
        r.creatures[i] = -1;
    }
    if (!emit(e, r))
        return false;
    troops.Initialize();
    for (i = 0; i < 7; ++i) {
        if (!r.counts[i])
            continue;
        if (!unitAvailable(r.creatures[i]))
            return false;
        troops.armies[i] = TCreatureType(r.creatures[i]);
        troops.numTroops[i] = r.counts[i];
    }
    return troops.HasCreatures();
}

void invaders()
{
    if (!handles(onRaid) || gpGame->day != 1 || gpGame->month <= 1)
        return;
    int color = vacantColor();
    int team = read(InvaderTeam, 0) - 1;
    if (team < 0)
        team = freeTeam();
    if (color < 0 || team < 0 || team >= kNumPlayers)
        return;
    playerData& p = gpGame->player[color];
    int day = gpGame->get_current_turn();
    for (int i = 0; i < gpGame->townPool.size() && p.numHeroes < maxHeroes(); ++i) {
        town& site = gpGame->townPool[i];
        Raid e = { day, site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner),
                   site.HasBuilding(CASTLE_FORT_ID, true), gpGame->sSetup.difficulty, Random(0, 99) };
        RaidResult raid = {0};
        type_point point;
        if (!emit(e, raid) || !raid.invade || !stageArmy(site, point))
            continue;
        int id = availableHero(0, kNumHeroes - 1);
        if (id < 0)
            break;
        hero* who = gpGame->GetHero(id);
        armyGroup troops;
        if (!armyFor(*who, raid, troops))
            continue;
        if (gpGame->playerDead[color]) {
            activate(color, team, raid.resources, raid.days);
            store(InvaderTeam, 0, team + 1);
        }
        who->heroArmy = troops;
        placeHero(who, color, point);
        if (raid.experience)
            who->GiveExperience(raid.experience, true, false);
        equip(who, raid);
        who->currMobility = who->maxMobility = who->GetMobility();
    }
}
}
