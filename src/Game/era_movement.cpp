#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "mapcell.h"
#include "era.h"
#include "bridge.h"

#include <string.h>

namespace Era {
// Path search visits thousands of cells. Resolve these tables once when
// opening a profile and use the same entries for movement and AI planning.
static TerrainCostResult g_costs[13];
static bool g_costSet[13];
static NavigationResult g_sea[4][2];
static bool g_land;

bool landMap() { return g_land; }

void configureMovement()
{
    g_land = false;
    for (int i = 0; i < 13; ++i) {
        TerrainCost e = { i };
        memset(&g_costs[i], 0, sizeof(g_costs[i]));
        g_costSet[i] = handles(onTerrainCost) && emit(e, g_costs[i]);
    }
    for (int rank = 0; rank <= 3; ++rank) {
        for (int spec = 0; spec < 2; ++spec) {
            Navigation e = { rank, spec };
            NavigationResult r = { -1, 100 };
            if (handles(onNavigation))
                emit(e, r);
            g_sea[rank][spec] = r;
        }
    }
}

int terrainCost(int surface, int mastery, int ordinary)
{
    if (!g_costSet[surface])
        return ordinary;
    int cost = g_costs[surface].cost[mastery];
    return cost || !ordinary ? cost : ordinary;
}

int seaMovement(int rank, int ordinary, int base)
{
    if (g_sea[rank][0].board < 0)
        return ordinary;
    int bonus = ordinary - base;
    return ordinary - bonus * (100 - g_sea[rank][0].seaPercent) / 100;
}

int board(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    int spec = a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillNavigation;
    int cost = g_sea[who->SSLevel[eSecSkillNavigation]][spec].board;
    return cost >= 0 && who->currMobility > cost ? who->currMobility - cost : 0;
}

void waterRules(int surface, int water)
{
    MapRules e = { surface, water };
    MapRulesResult r = {0};
    if (!emit(e, r))
        return;
    int i;
    for (i = 0; i < kNumArtifacts; ++i) {
        if (r.disableArtifacts[i])
            gpGame->artifactAllocInfo[i] = gpGame->reservedArtifactInfo[i] = true;
    }
    for (i = 0; i < kNumSpells; ++i) {
        if (r.disableSpells[i])
            gpGame->spellAllocInfo[i] = gpGame->m_spellDisabledInfo[i] = true;
    }
    for (i = 0; i < kNumSecSkills; ++i)
        if (r.disableSkills[i])
            gpGame->m_ssDisabled[i] = true;
    g_land = r.land != 0;
    if (g_land)
        for (i = 0; i < kNumHeroes; ++i)
            changeNavigation(i, r.logisticsText);
}

void mapRules()
{
    if (!handles(onMapRules))
        return;
    int water = 0;
    for (int y = 0; y < MAP_HEIGHT; ++y)
        for (int x = 0; x < MAP_WIDTH; ++x)
            if (gpGame->worldMap.cell(x, y, 0)->GroundSet == eTerrainWater)
                ++water;
    waterRules(MAP_HEIGHT * MAP_WIDTH, water);
}

static int replacement(const SailingSkill& e)
{
    SailingSkillResult r = { -1 };
    return emit(e, r) ? r.replace : -1;
}

void landSkills(hero* who)
{
    if (!g_land || !who->SSLevel[eSecSkillNavigation])
        return;
    SailingSkill e = {{0}};
    for (int i = 0; i < kNumSecSkills; ++i)
        e.known[i] = who->SSLevel[i];
    int skill = replacement(e);
    if (skill < 0 || skill == eSecSkillNavigation)
        return;
    int rank = e.known[skill] + e.known[eSecSkillNavigation];
    who->SetSS(eSecSkillNavigation, 0);
    who->SetSS(skill, rank > eMasteryExpert ? eMasteryExpert : rank);
}

void replaceNavigators()
{
    if (!g_land)
        return;
    int i;
    for (i = 0; i < kNumHeroes; ++i)
        landSkills(gpGame->GetHero(THeroID(i)));
    for (i = 0; i < gpGame->university_pool.size(); ++i) {
        type_university& school = gpGame->university_pool[i];
        SailingSkill offered = {{0}};
        int slot;
        for (slot = 0; slot < 4; ++slot)
            if (school.skills[slot] >= 0 && school.skills[slot] < kNumSecSkills)
                offered.known[school.skills[slot]] = 1;
        if (!offered.known[eSecSkillNavigation])
            continue;
        offered.university = true;
        int skill = replacement(offered);
        if (skill >= 0)
            for (slot = 0; slot < 4; ++slot)
                if (school.skills[slot] == eSecSkillNavigation)
                    school.skills[slot] = TSecondarySkill(skill);
    }
    SailingSkill empty = {{0}};
    int skill = replacement(empty);
    if (skill < 0)
        return;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (!cell->is_trigger)
                    continue;
                if (cell->type == WITCH_HUT && cell->get_witch_skill() == eSecSkillNavigation)
                    cell->set_witch_skill(TSecondarySkill(skill));
                if (cell->type == SCHOLAR && cell->GetScholarAward() == const_scholar_secondary_skill &&
                    cell->GetScholarSecondarySkill() == eSecSkillNavigation)
                    cell->SetScholar(const_scholar_secondary_skill, cell->GetScholarPrimarySkill(),
                                     TSecondarySkill(skill), cell->GetScholarSpell());
            }
}
}
