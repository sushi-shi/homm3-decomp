#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "mapcell.h"
#include "seerhut.h"
#include "spelldefs.h"
#include "era.h"
#include "era_balance.h"
#include "era_career.h"
#include "era_skills.h"
#include "bridge.h"

#include <string.h>

namespace Era {
// Path search visits thousands of cells. Resolve these tables once when
// opening a profile and use the same entries for movement and AI planning.
static TerrainCostResult g_costs[13];
static bool g_costSet[13];
static NavigationResult g_sea[4][2];
static bool g_seaSet[4][2];
static MapRulesResult g_water;

bool landMap() { return g_water.land != 0; }

// Each surface keeps the most recent traveler projection. The key is
// the complete input, so switching specialties or mastery invalidates it.
static TerrainCost s_guide[13];
static TerrainCostResult s_guideCosts[13];

void configureMovement()
{
    memset(&g_water, 0, sizeof(g_water));
    for (int i = 0; i < 13; ++i) {
        TerrainCost e = { i, -1, 0, -1, -1 };
        memset(&g_costs[i], 0, sizeof(g_costs[i]));
        g_costSet[i] = handles(onTerrainCost) && emit(e, g_costs[i]);
        s_guide[i] = e;
        s_guideCosts[i] = g_costs[i];
    }
    for (int rank = 0; rank <= 3; ++rank) {
        for (int spec = 0; spec < 2; ++spec) {
            Navigation e = { rank, spec };
            NavigationResult r = { -1, 100, 100 };
            g_seaSet[rank][spec] = handles(onNavigation) && emit(e, r);
            g_sea[rank][spec] = r;
        }
    }
}

int terrainCost(int surface, int mastery, int ordinary, const hero* traveler)
{
    if (unsigned(surface) >= 13 || unsigned(mastery) >= 4 || !g_costSet[surface])
        return ordinary;
    const TerrainCostResult* table = &g_costs[surface];
    if (traveler && unsigned(traveler->id) < kNumHeroes) {
        const THeroSpecificAbility& a = akHeroSpecificAbilities[traveler->id];
        TerrainCost e = {surface, traveler->Level, traveler->SSLevel[eSecSkillPathfinding],
                         a.m_type, a.m_subject};
        if (!memcmp(&s_guide[surface], &e, sizeof(e))) {
            table = &s_guideCosts[surface];
        } else {
            TerrainCostResult r = {{0}};
            if (emit(e, r)) {
                s_guideCosts[surface] = r;
                s_guide[surface] = e;
                table = &s_guideCosts[surface];
            }
        }
    }
    int cost = table->cost[mastery];
    return cost || !ordinary ? cost : ordinary;
}

int seaMovement(int rank, int ordinary, int base, int specialty)
{
    const int spec = specialty != 0;
    if (unsigned(rank) >= 4 || !g_seaSet[rank][spec])
        return ordinary + specialty;
    const NavigationResult& rule = g_sea[rank][spec];
    return ordinary - (ordinary - base) * (100 - rule.seaPercent) / 100 +
           specialty * rule.specialtyPercent / 100;
}

int board(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    int spec = a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillNavigation;
    const int rank = who->SSLevel[eSecSkillNavigation];
    if (unsigned(rank) >= 4 || !g_seaSet[rank][spec])
        return 0;
    int cost = g_sea[rank][spec].board;
    return cost >= 0 && who->currMobility > cost ? who->currMobility - cost : 0;
}

static bool storyArtifact(int item)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    if ((win.Type == eVCAquireArtifact || win.Type == eVCTransportArtifact) && win.ArtifactNum == item)
        return true;
    const std::vector<type_quest*>& quests = gpGame->worldMap.m_quests;
    for (unsigned i = 0; i < quests.size(); ++i) {
        if (!quests[i] || quests[i]->get_type() != eQuestBringArtifacts)
            continue;
        const type_artifact_quest* quest = static_cast<const type_artifact_quest*>(quests[i]);
        for (unsigned j = 0; j < quest->m_artifacts.size(); ++j)
            if (quest->m_artifacts[j] == item)
                return true;
    }
    return false;
}

void waterRules(int surface, int water)
{
    MapRules e = { surface, water };
    MapRulesResult r = {0};
    if (!emit(e, r))
        return;
    // Restrict the pools used by the generator. Explicit pickups and
    // spells already given to heroes stay in place. A narrow scenario
    // pool needs at least one legal prize and four University subjects.
    int i;
    bool otherPrize = false;
    for (i = 0; i < kNumArtifacts; ++i) {
        if (!r.disableArtifacts[i] && !gpGame->reservedArtifactInfo[i] &&
            !akArtifactTraits[i].m_disabled && akArtifactTraits[i].m_class > ArtifactClassSpecial)
            otherPrize = true;
    }
    if (otherPrize)
        for (i = 0; i < kNumArtifacts; ++i)
            if (r.disableArtifacts[i] && !storyArtifact(i))
                gpGame->reservedArtifactInfo[i] = true;
    for (i = 0; i < kNumSpells; ++i) {
        if (!r.disableSpells[i])
            continue;
        for (int j = 0; j < kNumSpells; ++j)
            if (!r.disableSpells[j] && !gpGame->m_spellDisabledInfo[j] &&
                akSpellTraits[j].m_level == akSpellTraits[i].m_level &&
                akSpellTraits[j].m_school != const_invalid_school) {
                gpGame->m_spellDisabledInfo[i] = gpGame->spellAllocInfo[i] = true;
                break;
            }
    }
    int eligible = 0;
    for (i = 0; i < kNumSecSkills; ++i)
        if (!r.disableSkills[i] && !gpGame->m_ssDisabled[i])
            ++eligible;
    if (eligible >= 4)
        for (i = 0; i < kNumSecSkills; ++i)
            if (r.disableSkills[i])
                gpGame->m_ssDisabled[i] = true;
    g_water = r;
}

static int replacement(SailingSkill e)
{
    for (int i = 0; i < kNumSecSkills; ++i)
        if (gpGame->m_ssDisabled[i] || g_water.disableSkills[i])
            e.known[i] = eMasteryExpert;
    SailingSkillResult r = { -1 };
    return emit(e, r) && unsigned(r.replace) < kNumSecSkills && !e.known[r.replace] ? r.replace : -1;
}

static void landBonuses(bool loading)
{
    if (!landMap())
        return;
    // A save already owns the learned ranks. Specialties belong to the
    // shared hero table and are re-established whenever the map opens.
    SailingSkill empty = {{0}};
    const int talent = replacement(empty);
    int i;
    for (i = 0; i < kNumHeroes; ++i) {
        if (!loading)
            landSkills(gpGame->GetHero(THeroID(i)));
        const THeroSpecificAbility& a = akHeroSpecificAbilities[i];
        if (a.m_type != eHeroAbilitySecondarySkill || a.m_skill != eSecSkillNavigation)
            continue;
        if (talent == eSecSkillLogistics)
            changeNavigation(i, g_water.logisticsText);
        else if (talent >= 0)
            adoptSkillSpecialty(i, talent);
    }
}

// A shore with a second reachable water tile is enough for sailing.
// Check every map level and ignore isolated decorative ponds. Using
// terrain here keeps the profile stable as boats and heroes move.
static bool sailingRoute(int x, int y, int z)
{
    if (gpGame->worldMap.cell(x, y, z)->GroundSet != eTerrainWater)
        return false;
    bool shore = false, channel = false;
    for (int row = max(0, y-1); row <= min(MAP_HEIGHT-1, y+1); ++row)
        for (int col = max(0, x-1); col <= min(MAP_WIDTH-1, x+1); ++col) {
            if (row == y && col == x)
                continue;
            const TTerrainType terrain = gpGame->worldMap.cell(col, row, z)->GroundSet;
            if (terrain == eTerrainWater)
                channel = true;
            else if (terrain != eTerrainRock)
                shore = true;
        }
    return shore && channel;
}

void mapRules(bool loading)
{
    if (!handles(onMapRules))
        return;
    bool water = false;
    for (int z = 0; !water && z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; !water && y < MAP_HEIGHT; ++y)
            for (int x = 0; !water && x < MAP_WIDTH; ++x)
                water = sailingRoute(x, y, z);
    waterRules(MAP_HEIGHT * MAP_WIDTH * gpGame->GetNumMapLevels(), water);
    if (loading)
        landBonuses(true);
}

void landSkills(hero* who)
{
    if (!landMap() || !who->SSLevel[eSecSkillNavigation])
        return;
    SailingSkill e = {{0}};
    for (int i = 0; i < kNumSecSkills; ++i)
        e.known[i] = who->SSLevel[i];
    int skill = replacement(e);
    if (skill < 0 || skill == eSecSkillNavigation)
        return;
    int rank = e.known[skill] + e.known[eSecSkillNavigation];
    setSkill(who, eSecSkillNavigation, 0);
    setSkill(who, skill, rank > eMasteryExpert ? eMasteryExpert : rank);
}

// OnAfterErmInstructions, after option 771. Starting movement has already
// been calculated with the Navigation skill and specialty.
void replaceNavigators()
{
    landBonuses(false);
}

// ES_OnIterateAllMapObjects visits the lessons before option 771 runs.
void replaceSailingLessons()
{
    if (!landMap())
        return;
    for (int i = 0; i < gpGame->university_pool.size(); ++i) {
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
