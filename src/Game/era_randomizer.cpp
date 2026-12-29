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
#include "era_balance.h"
#include "era_cells.h"
#include "era_fate.h"
#include "era_randomizer.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

void startingSkills(hero* who)
{
    if (who->id < 0 || who->id >= kNumHeroes || gbInCampaign ||
        gpGame->heroExtraPool[who->id].bCustomSecondarySkills ||
        gpGame->heroAllocInfo[who->id]==hero::HERO_AVAILABILITY_PRISON)
        return;
    const THeroSpecificAbility& specialty = akHeroSpecificAbilities[who->id];
    int type = specialty.m_type;
    int subject = specialty.m_subject;
    int creature = type == eHeroAbilityCreatureUpgrade ? specialty.m_upgradeResult : subject;
    StartSkills e = { who->id, who->hero_class / 2, type, subject, creature };
    if (type == eHeroAbilitySpell && subject >= 0 && subject < kNumSpells)
        e.schools = akSpellTraits[subject].m_school;
    if (creature >= 0 && creature < kNumCreatureAndSiegeWeaponTypes) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[creature];
        e.attack = t.attackSkill;
        e.defense = t.defenseSkill;
        e.ranged = (t.attributes & creatureShootingArmy) != 0;
    }
    StartSkillsResult r = { -1, -1 };
    if (!emit(e, r) || unsigned(r.first)>=kNumSecSkills || unsigned(r.second)>=kNumSecSkills)
        return;
    if (gpGame->m_ssDisabled[r.first])
        r.first=r.second;
    if (gpGame->m_ssDisabled[r.first])
        return;
    if (gpGame->m_ssDisabled[r.second])
        r.second=r.first;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    // Only the same skill twice becomes Advanced. Two machine skills, which option 193 joins,
    // stay at Basic.
    const int level = r.first == r.second ? 2 : 1;
    who->SetSS(r.first, level);
    who->SetSS(r.second, level);
    if (r.book && (r.first==eSecSkillMagicScholar || r.second==eSecSkillMagicScholar) &&
            !who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(eArtifactSpellbook, false, false);
}

// ES_771_Initialization runs while the scripts load: before the heroes of the map
// rise to their levels and before the taverns show anybody.
void randomSkills()
{
    if (!handles(onStartSkills))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i)
            startingSkills(who);
    }
}

static void varyTown(town& site)
{
    if (site.townType < 0 || site.townType >= kNumTownTypes || gbInCampaign)
        return;
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (win.Type==eVCAccumulateCreature ||
        ((win.Type==eVCUpgradeTown || win.Type==eVCBuildHolyGrailStruct ||
          win.Type==eVCCaptureTown || win.Type==eVCTransportArtifact) &&
         (win.TownX<0 || (win.TownX==site.mapX && win.TownY==site.mapY && win.TownZ==site.mapZ))))
        return;
    __int64 disabled = 0;
    int i;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (!site.is_legal_building(type_building_id(i)))
            disabled |= bitNumber[i];
    TownBan e = { site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner),
                  gpGame->sSetup.difficulty, site.townType };
    TownBanResult r = { -1 };
    if (emit(e, r) && unsigned(r.building)<MAX_BUILDING_TYPE &&
            !(disabled & bitNumber[r.building]) && !site.HasBuilding(r.building,true))
        site.set_legal_buildings(disabled | bitNumber[r.building]);
}

static void defend(mine& site)
{
    if (site.type < 0 || site.type >= NUM_RESOURCES || site.is_abandoned ||
            site.playerOwner>=0 || site.m_guards.HasCreatures())
        return;
    MineGuard e = { site.type, MAP_WIDTH, gpGame->GetNumMapLevels() };
    MineGuardResult r = { { -1, -1, -1 } };
    int i;
    if (!emit(e, r))
        return;
    for (i = 0; i < 3; ++i)
        if (r.counts[i] && !unitAvailable(r.units[i]))
            return;
    for (i = 0; i < 3; ++i)
        if (r.counts[i]) {
            site.m_guards.armies[i] = TCreatureType(r.units[i]);
            site.m_guards.numTroops[i] = r.counts[i];
        }
}

// Repeated restrictions follow the same renewal rules as all other curses.
static void restrictHero(hero* who)
{
    if (gbInCampaign || (who->playerOwner<0 && gpGame->heroAllocInfo[who->id]!=hero::HERO_AVAILABILITY_FREE))
        return;
    Hindrance e = { who->playerOwner >= 0 && who->belongs_to_human(), gpGame->sSetup.difficulty };
    HindranceResult r = {0};
    if (emit(e, r) && r.kind)
        setFate(who, r.kind, r.value, r.days);
}

void restoreGrowth()
{
    if (!handles(onVaryGrowth))
        return;
    for (int id = 0; id < kNumCreatureAndSiegeWeaponTypes; ++id) {
        int value = read(Variation, id);
        if (value >= 1 && value <= 1001 && unitAvailable(id))
            creatureTable[id].growthRate = value - 1;
    }
}

static void varyGrowth()
{
    bool paired = false;
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        VaryGrowth e = { i, creatureTable[i].growthRate };
        VaryGrowthResult r = { e.growth };
        if (emit(e, r)) {
            store(Variation, i, r.growth + 1);
            if (r.paired)
                paired = true;
        }
    }
    if (paired)
        for (int faction = 0; faction < kNumTownTypes; ++faction)
            for (int tier = 0; tier < kNumCreatureTypesPerTown; ++tier) {
                int base = gDwellingType[faction][tier];
                int upgrade = gDwellingType[faction][tier + kNumCreatureTypesPerTown];
                if (unitAvailable(base) && unitAvailable(upgrade))
                    store(Variation, upgrade, read(Variation, base));
            }
    restoreGrowth();
}

// Three rounds of hindrances, then paired growth and optional mine guards.
void varyMap()
{
    int i, pass;
    unsigned id;
    NewmapCell* cell;
    if (handles(onHindrance))
        for (pass = 0; pass < 3; ++pass)
            for (i = 0; i < kNumHeroes; ++i) {
                hero* who = gpGame->GetHero(THeroID(i));
                if (who->id == i)
                    restrictHero(who);
            }
    if (handles(onTownBan))
        for (pass = 0; pass < 3; ++pass) {
            type_point at(-1, 0, 0);
            while ((cell = nextObject(TOWN, -1, at)) != NULL) {
                id = cell->get_map_extraInfo();
                if (id < gpGame->townPool.size())
                    varyTown(gpGame->townPool[id]);
            }
        }
    if (handles(onVaryGrowth))
        varyGrowth();
    if (handles(onMineGuard)) {
        type_point at(-1, 0, 0);
        while ((cell = nextObject(MINE, -1, at)) != NULL) {
            id = cell->get_map_extraInfo();
            if (id < gpGame->minePool.size())
                defend(gpGame->minePool[id]);
        }
    }
}
}
