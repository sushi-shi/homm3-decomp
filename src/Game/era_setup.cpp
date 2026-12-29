#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "seerhut.h"
#include "creature_bank_types.h"
#include "era.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_setup.h"
#include "era_difficulty.h"
#include "era_night.h"
#include "state.h"
#include "misc.h"
#include <limits.h>
#include <string.h>

namespace Era {

bool SiteScan::Rule::wants(int kind) const
{
    for (int i = 0; i < request.count; ++i)
        if (request.kinds[i] == kind)
            return true;
    return false;
}

SiteScan::SiteScan(SiteStageNames stage) : m_stage(stage)
{
    MapScan e = {stage};
    e.land = landMap();
    if (stage == SiteStageStrength)
        challenge(e.options);
    m_options = e.options;
    if (stage == SiteStageScatter)
        e.squares = MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels();
    Rule rule;
    for (bool site = firstListener(onMapSite,rule.who); site; site = nextListener(rule.who)) {
        Listener query;
        bool scan = firstListener(onMapScan,query);
        while (scan && strcmp(query.module,rule.who.module))
            scan = nextListener(query);
        if (!scan) {
            rejectRequest(rule.who,"missing onMapScan selection");
            continue;
        }
        memset(&rule.request,0,sizeof(rule.request));
        if (!emitOne(query,e,rule.request))
            continue;
        if (rule.request.scatter > e.squares || (stage == SiteStageScatter && rule.request.count)) {
            rejectRequest(query,"a placement pass takes only a bounded number of random squares");
            continue;
        }
        rule.comparison = -1;
        if (stage == SiteStageStrength && unitAvailable(rule.request.compare))
            rule.comparison = akCreatureTypeTraits[rule.request.compare].baseFightValue;
        if (rule.request.count || rule.request.scatter)
            m_rules.push_back(rule);
    }
}

bool SiteScan::selected(int kind) const
{
    for (unsigned i = 0; i < m_rules.size(); ++i)
        if (m_rules[i].wants(kind))
            return true;
    return false;
}

static bool validGuards(const Gift* army, bool requireTroops)
{
    int total = 0;
    for (int i = 0; i < 7; ++i) {
        if (army[i].unit < 0) {
            if (army[i].count)
                return false;
        } else {
            if (!unitAvailable(army[i].unit) || !army[i].count || army[i].count > INT_MAX-total)
                return false;
            total += army[i].count;
        }
    }
    return total != 0 || !requireTroops;
}

static bool validResidents(const MapSiteResult& r)
{
    if (r.recruits[0].unit < 0 || !validGuards(r.guards,false))
        return false;
    for (int i = 0; i < 4; ++i) {
        const Gift& slot = r.recruits[i];
        if (slot.count > SHRT_MAX || (slot.unit < 0 ? slot.count != 0 : !unitAvailable(slot.unit)))
            return false;
    }
    return true;
}

static bool allowedSiteAction(const MapSite& e, const MapSiteResult& r)
{
    const NightSite& s = r.site;
    if (s.kind || s.resource || s.quantity || s.unit || s.other || s.subtype || s.variant)
        return false;
    if ((r.count && r.action != SiteActionStrength) || (r.mood && r.action != SiteActionMood))
        return false;
    switch (e.stage) {
    case SiteStageMood:
    case SiteStageDiplomacy:
        return e.object == MONSTER && r.action == SiteActionMood;
    case SiteStageStrength:
        return e.object == MONSTER && r.action == SiteActionStrength;
    case SiteStageSeed:
        return e.object == OBELISK && r.action == SiteActionRune && r.spell && e.allowed[r.spell];
    case SiteStageConvert:
        if (e.object == MONSTER)
            return e.artifact < 0 && r.action == SiteActionArtifact &&
                   r.quality != SiteQualityNone && r.quality != SiteQualityCommon;
        return e.object == OBELISK && r.action == SiteActionScholar;
    case SiteStageStock:
        return e.object == DEAD_GUY && r.action == SiteActionArtifact && r.quality && r.quality <= SiteQualityMajor;
    case SiteStageSettle:
        return e.object == CREATURE_GENERATOR_1 && r.action == SiteActionDwelling && validResidents(r);
    case SiteStageReplace:
        switch (r.action) {
        case SiteActionDarkness:
        case SiteActionMarket:
            return e.object == CARTOGRAPHER || e.object == DEFENSE_TOWER ||
                   e.object == RALLY_FLAG || e.object == CREATURE_BANK;
        case SiteActionChest:
            return e.object == TREASURE_CHEST && r.gold > 0 && r.gold % 500 == 0;
        case SiteActionDwelling:
            return e.object == CREATURE_GENERATOR_1 && validResidents(r);
        case SiteActionBank:
            return e.object == DRAGON_CITY && validGuards(r.guards,true);
        }
    }
    return false;
}

const MapScanResult* SiteScan::choose(MapSite& site, MapSiteResult& result) const
{
    for (unsigned i = 0; i < m_rules.size(); ++i) {
        const Rule& rule = m_rules[i];
        if (!rule.wants(site.object))
            continue;
        site.monster.comparison = rule.comparison;
        MapSiteResult r = result;
        if (!emitOne(rule.who,site,r) || r.action == SiteActionNone)
            continue;
        if (!allowedSiteAction(site,r)) {
            rejectRequest(rule.who,"incompatible setup action, guards or stock");
            continue;
        }
        result = r;
        return &rule.request;
    }
    return NULL;
}

// A second call at this square is reserved for the result of an
// artifact draw. A listener cannot substitute a different item or
// request another roll. Other encounters never touch the artifact pool.
static bool validPlacement(const MapSite& e, const MapSiteResult& r)
{
    if (r.spell || r.lesson || r.gold)
        return false;
    for (int i = 0; i < 7; ++i)
        if (r.guards[i].unit || r.guards[i].count || r.loot[i] ||
            (i < 4 && (r.recruits[i].unit || r.recruits[i].count)))
            return false;
    const NightSite& s = r.site;
    if (r.count || r.mood)
        return false;
    if (r.action == SiteActionArtifact)
        return e.artifact < 0 && r.quality == SiteQualityCommon && !s.kind && !s.resource &&
               !s.quantity && !s.unit && !s.other && !s.subtype && !s.variant;
    if (r.action != SiteActionEncounter || r.quality)
        return false;
    if (e.artifact >= 0)
        return s.kind == HiddenMerchant && s.subtype == e.artifact;
    switch (s.kind) {
    case HiddenStash: return unitAvailable(s.unit) && s.subtype > 0;
    case HiddenInstructor: return unsigned(s.subtype) < 4 && unsigned(s.variant) < 5 && s.quantity <= 1;
    case HiddenMentor: return unsigned(s.subtype) < kNumPrimarySkills && s.variant >= 1 && s.variant <= 3;
    case HiddenGhost: return s.quantity > 0 && s.quantity <= 5;
    case HiddenNecromancer: return unsigned(s.subtype) < 4 && unsigned(s.variant) < 3 && s.quantity <= 3;
    case HiddenHoarder: return s.quantity > 0;
    case HiddenConflict: return unitAvailable(s.unit) && unitAvailable(s.other) && s.quantity > 0;
    case HiddenAssassins: return s.subtype > 0 && s.subtype <= 1000000;
    }
    return false;
}

static bool scatterSquares(const Listener& rule, int attempts)
{
    if (strcmp(rule.module,"night_patrols") || !activeListener(rule)) {
        rejectRequest(rule,"the stored encounters belong to a different module");
        return false;
    }
    MapSite e = {0};
    e.stage = SiteStageScatter;
    e.object = NOTHING;
    e.width = MAP_WIDTH;
    e.levels = gpGame->GetNumMapLevels();
    e.day = gpGame->get_current_turn();
    e.land = true;
    if (e.width <= 0 || MAP_HEIGHT <= 0 || e.levels <= 0)
        return false;
    for (int town = 0; town < kNumTownTypes; ++town)
        for (int i = 0; i < 14; ++i) {
            int type = gDwellingType[town][i % 7 + (i >= 7 ? kNumCreatureTypesPerTown : 0)];
            e.troops[14*town+i] = unitAvailable(type) ? type : -1;
        }
    for (int attempt = 0; attempt < attempts; ++attempt) {
        // FU7916 draws inclusive coordinates. A blocked square uses the
        // attempt without a kind roll, including on the opening day.
        e.x = Random(0,e.width-1);
        e.y = Random(0,MAP_HEIGHT-1);
        e.z = Random(0,e.levels-1);
        const type_point point(e.x,e.y,e.z);
        if (!freeLand(point) || read(NightEvents,tile(point)*8))
            continue;
        e.terrain = gpGame->get_cell(point)->GroundSet;
        e.artifact = -1;
        e.rarity = 0;
        for (int pass = 0; pass < 2; ++pass) {
            MapSiteResult r = {0};
            if (!emitOne(rule,e,r) || r.action == SiteActionNone)
                break;
            if (!validPlacement(e,r)) {
                rejectRequest(rule,"invalid hidden encounter or placement fields");
                return false;
            }
            if (r.action == SiteActionEncounter) {
                plantNight(point,r.site);
                break;
            }
            e.artifact = randomArtifact(ArtifactClassTreasure | ArtifactClassMinor);
            if (unsigned(e.artifact) >= kNumArtifacts)
                break;
            e.rarity = akArtifactTraits[e.artifact].m_class;
        }
    }
    return true;
}

void SiteScan::scatter() const
{
    if (m_stage != SiteStageScatter)
        return;
    for (unsigned i = 0; i < m_rules.size(); ++i)
        scatterSquares(m_rules[i].who,m_rules[i].request.scatter);
}

bool scatterSite(const Listener& owner)
{
    Listener rule;
    for (bool more = firstListener(onMapSite,rule); more; more = nextListener(rule))
        if (owner.generation == rule.generation && !strcmp(owner.module,rule.module))
            return scatterSquares(rule,1);
    rejectRequest(owner,"missing matching onMapSite listener");
    return false;
}

static void readGuards(Gift* slots, const armyGroup& army)
{
    for (int i = 0; i < 7; ++i) {
        if (army.armies[i] < 0 || !army.numTroops[i])
            slots[i].unit = -1;
        else {
            slots[i].unit = army.armies[i];
            slots[i].count = army.numTroops[i];
        }
    }
}

static void writeGuards(armyGroup& army, const Gift* slots)
{
    for (int i = 0; i < 7; ++i) {
        army.armies[i] = TCreatureType(slots[i].unit);
        army.numTroops[i] = slots[i].count;
    }
}

// Keep sources of creatures needed for victory or a seer's task.
static bool requiredRecruit(int base)
{
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (win.Type==eVCAccumulateCreature && win.CreatureType==base)
        return true;
    const std::vector<type_quest*>& quests=gpGame->worldMap.m_quests;
    for (int i=0; i<quests.size(); ++i) {
        if (quests[i]->get_type()!=eQuestBringCreatures)
            continue;
        const type_creature_quest* quest=static_cast<const type_creature_quest*>(quests[i]);
        for (int j=0; j<quest->m_types.size(); ++j)
            if (quest->m_types[j]==base)
                return true;
    }
    return false;
}

void SiteScan::residents(generator& home, MapSite& e) const
{
    const int base=home.type[0];
    if (!unitAvailable(base) || home.get_owner()>=0)
        return;
    // Resolve the live upgrade after faction changes. Remapped sites have
    // already had their promotion roll in setupSettlements.
    e.expanded=unitAvailable(eCreatureDracolich);
    const int next=upgradedMonster(base,UpgradedCreatureType(TCreatureType(base)),true);
    e.level=akCreatureTypeTraits[base].level;
    e.upgrade=unitAvailable(next) && !requiredRecruit(base) ? next : -1;
    e.upgradeLevel=e.upgrade<0 ? -1 : akCreatureTypeTraits[next].level;
    e.upgradeFight=e.upgrade<0 ? 0 : akCreatureTypeTraits[next].baseFightValue;
    MapSiteResult r = {0};
    int i;
    for (i = 0; i < 4; ++i) {
        r.recruits[i].unit = home.type[i];
        r.recruits[i].count = home.type[i] < 0 ? 0 : home.population[i];
    }
    readGuards(r.guards,home.guards);
    if (!choose(e,r))
        return;
    for (i = 0; i < 4; ++i) {
        home.type[i] = TCreatureType(r.recruits[i].unit);
        home.population[i] = short(r.recruits[i].count);
    }
    writeGuards(home.guards,r.guards);
}

void SiteScan::residents(generator& home) const
{
    if (home.genClass != CREATURE_GENERATOR_1 || !selected(home.genClass))
        return;
    MapSite e = {home.genClass,home.genType,home.mapX,home.mapY,home.mapZ,
                 -1,MAP_WIDTH,gpGame->GetNumMapLevels(),m_stage};
    residents(home,e);
}

void SiteScan::visit(NewmapCell& cell, const type_point& point) const
{
    if (!selected(cell.type))
        return;
    if (cell.type==TREASURE_CHEST && (cell.objectIndex!=0 || cell.TreasureIsArtifact() ||
            cell.treasure_info.gold_amount>4))
        return;
    MapSite e = {cell.type,cell.objectIndex,point.x,point.y,point.z,
                 cell.GroundSet,MAP_WIDTH,gpGame->GetNumMapLevels(),m_stage};
    if (cell.type == CREATURE_GENERATOR_1) {
        if (cell.extraInfo < gpGame->generatorPool.size())
            residents(gpGame->generatorPool[cell.extraInfo],e);
        return;
    }
    MapSiteResult r = {0};
    if (cell.type == DRAGON_CITY) {
        if (cell.creature_bank_info.empty || cell.creature_bank_info.index >= gpGame->creature_banks.size())
            return;
        e.expanded = unitAvailable(eCreatureDracolich);
        const type_creature_bank& bank = cell.get_creature_bank();
        readGuards(r.guards,bank.guards);
        for (int i = 0; i < NUM_RESOURCES; ++i)
            r.loot[i] = bank.resources[i];
    }
    if (cell.type == MONSTER) {
        SiteMonster& band = e.monster;
        band.count = cell.monster_info.qty;
        band.mood = monsterMood(cell);
        band.locked = cell.monster_info.dont_grow ||
            (cell.IsCustomized() && (m_stage == SiteStageStrength || m_stage == SiteStageMood));
        band.options = m_options;
        if (m_stage == SiteStageStrength || m_stage == SiteStageConvert) {
            if (!unitAvailable(cell.objectIndex))
                return;
            const TCreatureTypeTraits& t = akCreatureTypeTraits[cell.objectIndex];
            band.gold = t.cost[GOLD];
            band.fight = t.baseFightValue;
            band.tier = t.level;
        }
        e.artifact = eArtifactNone;
        if (m_stage == SiteStageConvert && cell.IsCustomized()) {
            const unsigned index = cell.monster_info.index;
            if (index >= gpGame->worldMap.CustomMonsterList.size())
                return;
            e.artifact = gpGame->worldMap.CustomMonsterList[index].Artifact;
        }
    }
    e.land = landMap();
    const MapScanResult* request = choose(e,r);
    if (!request)
        return;
    switch (r.action) {
    case SiteActionMood:
        cell.monster_info.disposition = r.mood;
        break;
    case SiteActionStrength:
        cell.monster_info.qty = r.count;
        break;
    case SiteActionDarkness:
    case SiteActionMarket: {
        const int kind=r.action==SiteActionDarkness ? COVER_OF_DARKNESS : PYRAMID;
        const int subtype=r.action==SiteActionDarkness ? 0 : 51;
        type_point corner;
        if (fitsSite(cell,point,kind,subtype,cell.GroundSet,corner))
            placeSite(&cell,corner,kind,subtype,cell.GroundSet,0,EraseAndPlace);
        break;
    }
    case SiteActionScholar: {
        // Preserve the last puzzle visit. At the object limit multiple
        // physical obelisks can share a single visit bit, so leave those
        // maps intact. The remaining entrances keep their rune indices.
        const unsigned slot = cell.extraInfo;
        if (gpGame->numObelisks <= 1 || gpGame->numObelisks >= MAX_OBELISKS_ON_MAP ||
            slot >= MAX_OBELISKS_ON_MAP || gpGame->obeliskPool[slot])
            break;
        ExtraInfoUnion info;
        info.extraInfo = 0;
        bool primary = r.lesson < 4;
        info.SetScholar(primary ? const_scholar_primary_skill : const_scholar_secondary_skill,
                        TPrimarySkill(primary ? r.lesson : 0),
                        TSecondarySkill(primary ? 0 : r.lesson - 4),SpellID(0));
        if (replaceSite(&cell,point,SCHOLAR,0,info.extraInfo,EraseAndPlace)) {
            --gpGame->numObelisks;
            store(RuneSpell,slot,0);
        }
        break;
    }
    case SiteActionChest:
        cell.treasure_info.gold_amount = r.gold / 500;
        if (unsigned(cell.object_type_index)<gpGame->worldMap.Objects.size())
            gpGame->worldMap.Objects[cell.object_type_index].extraInfo=cell.extraInfo;
        break;
    case SiteActionArtifact: {
        const int quality = r.quality == SiteQualityRelic ? ArtifactClassRelic : 1 << r.quality;
        const int id = siteArtifact(quality,request->excluded);
        if (id == eArtifactNone)
            break;
        if (cell.type == MONSTER)
            store(MonsterLoot,tile(point),id+1);
        else
            cell.SetSkeleton(cell.GetItemId(),true,TArtifact(id));
        break;
    }
    case SiteActionBank: {
        type_creature_bank& bank = cell.get_creature_bank();
        writeGuards(bank.guards,r.guards);
        for (int i = 0; i < NUM_RESOURCES; ++i)
            bank.resources[i] = r.loot[i];
        break;
    }
    }
}
}
