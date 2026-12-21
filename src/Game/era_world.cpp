#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "abstractfile.h"
#include "game.h"
#include "global.h"
#include "advmgr.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "misc.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_festival.h"
#include "era_difficulty.h"
#include "era_career.h"
#include "era_mixed.h"
#include "era_conversion.h"
#include "era_profile.h"
#include "era_editor.h"
#include "era_neutral.h"
#include "era_options.h"
#include "era_charter.h"
#include "era_town.h"
#include "era_garrison.h"
#include "era_balance.h"
#include "era_mithril.h"
#include "era_henchmen.h"
#include "era_gear.h"
#include "era_calendar.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_mortality.h"
#include "era_classes.h"
#include "era_magic.h"
#include "era_sites.h"
#include "era_ranks.h"
#include "era_randomizer.h"
#include "era_factions.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <map>

namespace Era {
void startAI()
{
    if (!handles(onAIStart))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner < 0 || gpGame->IsHuman(who->playerOwner))
            continue;
        AIStart e = { gpGame->sSetup.difficulty, who->Level };
        AIStartResult r = {0};
        if (emit(e, r) && r.experience && who->experience <= INT_MAX - r.experience)
            who->GiveExperience(r.experience, true, false);
    }
}

void focusAI()
{
    if (!handles(onAITown))
        return;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        const town& site = gpGame->townPool[i];
        for (int player = 0; player < kNumPlayers; ++player) {
            if (gpGame->playerDead[player] || gpGame->IsHuman(player))
                continue;
            AITown e = { site.playerOwner < 0,
                site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner),
                gpGame->OnSameTeam(site.playerOwner, player) };
            AITownResult r = {0};
            if (emit(e, r)) {
                store(AITarget, player * 256 + i, r.value);
                if (r.radius)
                    gpGame->SetVisibility(site.mapX, site.mapY, site.mapZ, player, r.radius, false);
            }
        }
    }
}

int aiTownValue(int player, int townId)
{
    return handles(onAITown) ? read(AITarget, player * 256 + townId) : 0;
}

void capTown(town& site)
{
    const int slots = kNumCreatureTypesPerTown;
    if (site.townType < 0 || site.townType >= kNumTownTypes)
        return;
    CityCapacity e = {0};
    e.town = site.townType;
    e.citadel = site.HasBuilding(CASTLE_CITADEL_ID, true);
    e.castle = site.HasBuilding(CASTLE_CASTLE_ID, true);
    e.horde = site.HasBuilding(HORDE_ID, true) || site.HasBuilding(HORDE_UPG_ID, true);
    e.secondHorde = site.HasBuilding(HORDE_2_ID, true) || site.HasBuilding(HORDE_2_UPG_ID, true);
    e.ai = site.playerOwner >= 0 && !gpGame->IsHuman(site.playerOwner);
    e.difficulty = gpGame->sSetup.difficulty;
    e.workers = *workerButton() != 0;

    for (int i = 0; i < slots; ++i) {
        if (!site.HasBuilding(DWELLING_0_ID + i, true))
            continue;
        int base = gDwellingType[e.town][i];
        bool improved = site.HasBuilding(DWELLING_0_UPG_ID + i, true);
        int type = improved ? gDwellingType[e.town][slots + i] : base;
        if (!unitAvailable(base) || !unitAvailable(type))
            continue;
        e.tier = i;
        e.growth = akCreatureTypeTraits[base].growthRate;
        e.fight = akCreatureTypeTraits[type].baseFightValue;
        e.basic = site.population[i];
        e.upgraded = improved ? site.population[slots + i] : 0;
        CityCapacityResult r = { 32767 };
        if (!emit(e, r))
            continue;
        if (e.basic > r.limit)
            site.population[i] = short(r.limit);
        if (improved && e.upgraded > r.limit)
            site.population[slots + i] = short(r.limit);
        if (r.income) {
            int existing = read(Peons, site.id);
            if (r.income <= 1000000 - existing)
                store(Peons, site.id, existing + r.income);
        }
    }
}

int townUpgrade(const town* site, int unit, int ordinary)
{
    if (!site || !handles(onTownUpgrade) || !unitAvailable(unit))
        return ordinary;
    // A replacement may occupy a different dwelling from its creature
    // level. Diamond Dragons, for example, use the upgraded Dragon Cliffs.
    int tier = akCreatureTypeTraits[unit].level;
    if (unsigned(site->townType) < kNumTownTypes) {
        const TCreatureType* roster = gDwellingType[site->townType];
        for (int i = 0; i < TOWN_DWELLING_SLOTS; ++i)
            if (roster[i] == unit) {
                tier = i % kNumCreatureTypesPerTown;
                break;
            }
    }
    TownUpgrade e = { unit, UpgradedCreatureType(TCreatureType(unit)), tier,
        tier >= 0 && tier < kNumCreatureTypesPerTown && site->HasBuilding(DWELLING_0_UPG_ID + tier, true), site->townType };
    TownUpgradeResult r = { ordinary };
    return emit(e, r) && unitAvailable(r.target) ? r.target : ordinary;
}

bool divest(NewmapCell* cell)
{
    if (!handles(onDivest) || !gpCurPlayer->IsLocalHuman() ||
        gpCurPlayer != gpGame->GetLocalPlayer())
        return false;
    NewmapCell* trigger = cell->get_trigger_cell();
    if (!trigger)
        trigger = cell;
    if (trigger->type != CREATURE_GENERATOR_1 && trigger->type != CREATURE_GENERATOR_4)
        return false;
    int id;
    for (id = 0; id < gpGame->generatorPool.size(); ++id) {
        const generator& site = gpGame->generatorPool[id];
        if (gpGame->worldMap.cell(site.mapX, site.mapY, site.mapZ) == trigger)
            break;
    }
    if (id == gpGame->generatorPool.size())
        return false;
    generator& site = gpGame->generatorPool[id];
    if (site.get_owner() != giCurPlayer)
        return false;
    Divest e = { site.genType, site.genClass == CREATURE_GENERATOR_4 };
    DivestResult r = {{0}};
    int i;
    for (i = 0; i < 4; ++i) {
        e.creatures[i] = site.type[i];
        r.guards[i] = site.guards.armies[i];
        r.counts[i] = site.guards.numTroops[i];
        r.stock[i] = site.population[i];
    }
    if (!emit(e, r) || !r.prompt[0])
        return false;
    for (i = 0; i < 4; ++i) {
        if ((r.guards[i] >= 0 && !unitAvailable(r.guards[i])) ||
            r.counts[i] + r.stock[i] != site.guards.numTroops[i] + site.population[i])
            return false;
    }
    NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
        gpGame->ClaimGenerator(id, -1);
        for (i = 0; i < 4; ++i) {
            site.population[i] = short(r.stock[i]);
            site.guards.armies[i] = TCreatureType(r.guards[i]);
            site.guards.numTroops[i] = r.counts[i];
        }
    }
    return true;
}

typedef std::map<unsigned, int> State;
static State g_state;

bool exportState()
{
    char path[MAX_PATH];
    const char* dir=profileDirectory();
    if (dir && strlen(dir)+22>=MAX_PATH)
        return false;
    sprintf(path,"%s\\era-state.tsv",dir ? dir : ".");
    FILE* out=fopen(path,"wt");
    if (!out)
        return false;
    fprintf(out,"field\tindex\tvalue\n");
    for (State::const_iterator it=g_state.begin();it!=g_state.end();++it)
        fprintf(out,"%u\t%u\t%d\n",it->first>>24,it->first&0xffffff,it->second);
    return fclose(out)==0;
}

void clearState()
{
    g_state.clear();
}

void clearMapState()
{
    // A campaign can change maps in memory or save after the victory screen.
    // Keep only the values captured with its pool of returning heroes.
    for (State::iterator it = g_state.begin(); it != g_state.end();) {
        if ((it->first >> 24) == CarriedCredit || (it->first >> 24) == CarriedScholar ||
            (it->first >> 24) == CarriedReborn || (it->first >> 24) == CarriedCommander ||
            (it->first >> 24) == CarriedHench || (it->first >> 24) == CarriedMachine ||
            (it->first >> 24) == CarriedCareer || (it->first >> 24) == OfficerUnlock)
            ++it;
        else
            g_state.erase(it++);
    }
}

void carryHero(int id)
{
    moveCareer(id,false);
    carryHench(id,false);
    for (int j=3*id; j<3*id+3; ++j)
        store(CarriedMachine,j,read(MachineLevel,j));
    for (int i = 0; i < 24; ++i)
        store(CarriedCommander, id*32+i, read(CommanderState, id*32+i));
    store(CarriedReborn, id, read(Reborn, id));
    store(CarriedCredit, id, read(PrimaryCredit, id));
    store(CarriedScholar, id, read(ScholarPool, id));
}

void transferHero(int id)
{
    moveCareer(id,true);
    carryHench(id,true);
    for (int j=3*id; j<3*id+3; ++j)
        store(MachineLevel,j,read(CarriedMachine,j));
    for (int i = 0; i < 24; ++i)
        store(CommanderState, id*32+i, read(CarriedCommander, id*32+i));
    store(Reborn, id, read(CarriedReborn, id));
    loadHero(id);
    store(PrimaryCredit, id, read(CarriedCredit, id));
    store(ScholarPool, id, read(CarriedScholar, id));
}

int tile(const type_point& point)
{
    return (point.z * 1024 + point.y) * 1024 + point.x;
}

static unsigned key(Field field, int index)
{
    return (unsigned(field) << 24) | unsigned(index);
}

int read(Field field, int index)
{
    State::const_iterator it = g_state.find(key(field, index));
    return it != g_state.end() ? it->second : 0;
}

void store(Field field, int index, int value)
{
    if (index < 0 || index > 0xffffff)
        return;
    if (value)
        g_state[key(field, index)] = value;
    else
        g_state.erase(key(field, index));
}

// Optional trailer after recorded events. A stock save ends at this boundary.
// Little-endian 32-bit words. Write sorted keys for reproducible saves.
enum { Signature = 0x4c415245, Version = 1, MaxEntries = 524288 };

bool saveState(TAbstractFile* out)
{
    if (g_state.empty() || gpGame->IsMultiplayer())
        return true;
    unsigned header[3] = { Signature, Version, g_state.size() };
    if (header[2] > MaxEntries || out->write(header, sizeof(header)) != sizeof(header))
        return false;
    for (State::const_iterator it = g_state.begin(); it != g_state.end(); ++it) {
        if (out->write(&it->first, 4) != 4 || out->write(&it->second, 4) != 4)
            return false;
    }
    return true;
}

bool loadState(TAbstractFile* in)
{
    if (gpGame->IsMultiplayer())
        return true;
    unsigned header[3];
    unsigned count = in->read(header, sizeof(header));
    if (!count) {
        clearWeek();
        resetSpecies();
        resetCharter();
        clearState();
        return true;
    }
    if (count != sizeof(header) || header[0] != Signature ||
        header[1] != Version || header[2] > MaxEntries)
        return false;
    State next;
    unsigned previous = 0;
    for (unsigned i = 0; i < header[2]; ++i) {
        unsigned id;
        int value;
        if (in->read(&id, 4) != 4 || in->read(&value, 4) != 4 ||
            id <= previous || !(id >> 24) || (id >> 24) >= LastField || !value)
            return false;
        next[id] = value;
        previous = id;
    }
    clearWeek();
    resetSpecies();
    resetCharter();
    g_state.swap(next);
    restoreGrowth();
    configureGear(true);
    applyArtifactRules();
    mature(gpGame->get_current_turn());
    loadCharter();
    loadSpecies();
    loadWeek();
    loadHeroes();
    return true;
}

void shrine(hero* who, const type_point& point, int level)
{
    if (!handles(onShrine))
        return;
    int index = tile(point);
    Shrine e = { level, gpGame->get_current_turn(), read(ShrineDay, index),
                 who->mana, who->GetMaxMana() };
    ShrineResult r = {0};
    if (!emit(e, r))
        return;
    if (r.markVisited)
        store(ShrineDay, index, e.day);
    if (r.restore && e.mana + r.restore <= e.maximum && e.mana + r.restore <= SHRT_MAX)
        who->mana += r.restore;
}

bool useMonolith(int owner, bool human)
{
    if (!handles(onMonolith) || owner < 0 || owner >= kNumPlayers)
        return true;
    long& gold = gpGame->player[owner].resources[GOLD];
    Monolith e = { (gpGame->month - 1) * 4 + gpGame->week, gold, human };
    MonolithResult r = {0, 1};
    if (!emit(e, r))
        return true;
    if (human && r.prompt[0]) {
        NormalDialog(r.prompt, r.allow ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                     -1, -1, GOLD, r.toll, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    if (!r.allow || (r.toll && r.toll > gold))
        return false;
    gold -= r.toll;
    return true;
}

void treasure(NewmapCell* cell)
{
    Treasure e = { Random(0, 99) };
    TreasureResult r = {0};
    if (emit(e, r) && r.gold > 0 && r.gold % 500 == 0) {
        cell->treasure_info.is_artifact = 0;
        cell->treasure_info.gold_amount = r.gold / 500;
    }
}

void setupTown(town& site)
{
    int owner = site.playerOwner;
    StartingTown e = { owner, owner >= 0 && gpGame->player[owner].IsHuman(), site.townType };
    StartingTownResult r = {0};
    if (emit(e, r) && r.removeForts && site.IsCastle()) {
        __int64 structures = 0;
        for (int i = 0; i < MAX_BUILDING_TYPE; ++i) {
            if ((i < CASTLE_FORT_ID || i > CASTLE_CASTLE_ID) && site.HasBuilding(i, false))
                structures |= bitNumber[i];
        }
        site.set_mask(structures);
        gpGame->ConvertObject(gpGame->get_cell(site.get_location()));
    }
}

void setupDwelling(generator& site)
{
    if (site.genClass != CREATURE_GENERATOR_1 || site.type[0] < 0)
        return;
    int base = site.type[0];
    int next = UpgradedCreatureType(site.type[0]);
    Dwelling e = { base, next, akCreatureTypeTraits[base].level,
                   next < 0 ? -1 : akCreatureTypeTraits[next].level,
                   next < 0 ? 0 : akCreatureTypeTraits[next].baseFightValue, Random(0, 3) };
    DwellingResult r;
    int i;
    for (i = 0; i < 4; ++i) {
        r.creatures[i] = site.type[i];
        r.stock[i] = site.population[i];
        r.guards[i] = site.guards.armies[i];
        r.counts[i] = site.guards.numTroops[i];
    }
    if (!emit(e, r))
        return;
    for (i = 0; i < 4; ++i) {
        if ((r.creatures[i] >= 0 && !unitAvailable(r.creatures[i])) ||
            (r.guards[i] >= 0 && !unitAvailable(r.guards[i])))
            continue;
        if (r.creatures[i] >= 0) {
            site.type[i] = TCreatureType(r.creatures[i]);
            site.population[i] = short(r.stock[i]);
        }
        if (r.guards[i] >= 0 && r.counts[i]) {
            site.guards.armies[i] = TCreatureType(r.guards[i]);
            site.guards.numTroops[i] = r.counts[i];
        }
    }
}

void beginMap()
{
    configureGear(false);
    applyArtifactRules();
    startHeroes();
    setupHeroes();
    restrictSources();
    prepareRunes();
    startCalendar();
    organizeSkills();
    classSetup();
    if (advancedClasses())
        for (int c=0; c<kNumHeroes; ++c) {
            hero* who=gpGame->GetHero(THeroID(c));
            if (who->id==c && who->playerOwner>=0)
                reviewCareer(who,false);
        }
    replaceNavigators();
    varyMap();
    initMines();
    placeLandmarks();
    convertWorld(true);
    seedMithril();
    postGuards();
    if (handles(onStartingArmy))
        for (int h = 0; h < kNumHeroes; ++h)
            prepareArmy(gpGame->GetHero(THeroID(h)), false);
    if (handles(onStartingTown))
        for (int i = 0; i < gpGame->townPool.size(); ++i)
            setupTown(gpGame->townPool[i]);
    if (handles(onDwelling) || handles(onSettlement))
        for (int j = 0; j < gpGame->generatorPool.size(); ++j)
            if (!convertSettlement(gpGame->generatorPool[j],j) && handles(onDwelling))
                setupDwelling(gpGame->generatorPool[j]);
    if (handles(onTreasure) || handles(onCoffers) || handles(onMonsterSeed) || handles(onMixSeed) || !classicDiplomacy() || wildStacks() || seedSites()) {
        for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
            for (int y = 0; y < MAP_HEIGHT; ++y)
                for (int x = 0; x < MAP_WIDTH; ++x) {
                    NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                    if (!cell->is_trigger)
                        continue;
                    if (cell->type == OBELISK || cell->type == DEAD_GUY || handles(onMapSite))
                        seedSite(cell, type_point(x, y, z));
                    if ((cell->type == DRAGON_CITY || cell->type == CREATURE_BANK) && handles(onCreatureBank))
                        seedBank(cell, type_point(x, y, z));
                    if (cell->type == TREASURE_CHEST && handles(onCoffers))
                        seedChest(cell,type_point(x,y,z));
                    if (cell->type == TREASURE_CHEST && handles(onTreasure))
                        treasure(cell);
                    if (cell->type == MONSTER && handles(onMonsterSeed))
                        seedMonster(cell, type_point(x, y, z));
                    if (cell->type == MONSTER) {
                        wildStack(cell);
                        if (!classicDiplomacy() && cell->monster_info.disposition)
                            cell->monster_info.disposition=10;
                        seedMix(cell,type_point(x,y,z));
                    }
                }
    }
}

static void refill(TArtifact* offers, bool black)
{
    for (int slot = 0; slot < 7; ++slot) {
        if (offers[slot] != eArtifactNone)
            continue;
        Market e = { Random(0, 4), black };
        MarketResult r = {0};
        if (!emit(e, r) || !r.quality)
            continue;
        int category = 1 << r.quality;
        // A map can ban an entire class. The stock random picker assumes
        // there is at least one available artifact in the whole pool.
        for (int i = 0; i < kNumArtifacts; ++i) {
            const TArtifactTraits& t = akArtifactTraits[i];
            if (t.m_disabled || !(t.m_class & category) || t.m_cost <= 0 ||
                gpGame->reservedArtifactInfo[i])
                continue;
            for (int attempt = 0; attempt < kNumArtifacts; ++attempt) {
                TArtifact id = gpGame->GetRandomArtifactId(category);
                if (id >= 0 && id < kNumArtifacts && akArtifactTraits[id].m_cost > 0) {
                    offers[slot] = id;
                    break;
                }
            }
            break;
        }
    }
}

void growArmy(hero* who, int week)
{
    int rank = who->SSLevel[eSecSkillLeadership];
    if (rank <= 0)
        return;
    armyGroup& troops = who->heroArmy;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        int type = troops.armies[i];
        if (!unitAvailable(type) || troops.numTroops[i] <= 0)
            continue;
        WeekArmy e = { rank, type, (akCreatureTypeTraits[type].attributes & creatureAlive) != 0,
                       troops.numTroops[i], week };
        WeekArmyResult r = {0};
        if (emit(e, r) && r.growth <= INT_MAX - troops.numTroops[i])
            troops.numTroops[i] += r.growth;
    }
}

void transferRecruits(generator& source)
{
    int owner = source.get_owner();
    if (owner < 0 || owner >= kNumPlayers)
        return;
    playerData& player = gpGame->player[owner];
    for (int i = 0; i < 4; ++i) {
        int unit = source.type[i];
        int count = source.population[i];
        if (count < 1 || !unitAvailable(unit))
            continue;
        const TCreatureTypeTraits& t = akCreatureTypeTraits[unit];
        if (t.townType < 0 || t.level < 0 || t.level >= kNumCreatureTypesPerTown)
            continue;
        int tier = t.level;
        int upgraded = tier + kNumCreatureTypesPerTown;
        bool base = gDwellingType[t.townType][tier] == unit;
        bool upgrade = gDwellingType[t.townType][upgraded] == unit;
        for (int j = 0; j < player.numTowns; ++j) {
            town* target = gpGame->GetTown(player.towns[j]);
            MilitaryDuty e = { t.townType, tier, t.baseFightValue, upgrade, base || upgrade,
                               target->townType, target->HasBuilding(DWELLING_0_ID + tier, true),
                               target->HasBuilding(DWELLING_0_UPG_ID + tier, true) };
            MilitaryDutyResult r = {0};
            if (!emit(e, r) || !r.move)
                continue;
            short& population = target->population[r.upgrade ? upgraded : tier];
            if (population <= SHRT_MAX - count) {
                population += count;
                source.population[i] = 0;
            }
            break;
        }
    }
}

void morningArmy(hero* who)
{
    int faction = who->hero_class / 2;
    if (unsigned(faction) >= kNumTownTypes || !handles(onMorningArmy))
        return;
    MorningArmy e = { gpGame->day, gpGame->get_current_turn(), faction, neutralTown(),
                       gDwellingType[faction][0], gDwellingType[faction][7] };
    MorningArmyResult r = {0};
    int i;
    for (i = 0; i < 7; ++i)
        e.units[i] = r.units[i] = who->heroArmy.armies[i];
    if (!emit(e, r))
        return;
    for (i = 0; i < 7; ++i)
        if (r.units[i] != e.units[i] && (e.units[i] < 0 || !unitAvailable(r.units[i])))
            return;
    syncRanks(who->heroArmy);
    for (i = 0; i < 7; ++i)
        who->heroArmy.armies[i] = TCreatureType(r.units[i]);
    syncRanks(who->heroArmy);
}

void newDay()
{
    festivalDay(false,false);
    charterDay();
    challengeDay();
    guardDay();
    mature(gpGame->get_current_turn());
    moveWanderers();
    invaders();
    if (gpGame->day == 1 && gpGame->get_current_turn() > 1)
        expireSkills();
    estateDay();
    computerInvestments();
    if (handles(onMorningArmy))
        for (int h = 0; h < kNumHeroes; ++h) {
            hero* who = gpGame->GetHero(THeroID(h));
            if (who->id == h && who->playerOwner >= 0)
                morningArmy(who);
        }
    if (gpGame->day == 1 && handles(onStartingArmy))
        for (int p = 0; p < kNumPlayers; ++p) {
            if (gpGame->playerDead[p])
                continue;
            for (int i = 0; i < 2; ++i) {
                int id = gpGame->player[p].recruits[i];
                if (id >= 0 && id < kNumHeroes)
                    prepareArmy(gpGame->GetHero(THeroID(id)), true);
            }
        }
    if (gpGame->day == 1 && gpGame->get_current_turn() > 1) {
        growGuards();
        focusAI();
        if (handles(onCityCapacity))
            for (int id = 0; id < gpGame->townPool.size(); ++id)
                capTown(gpGame->townPool[id]);
    }
    if (gpGame->day==1 && advancedClasses())
        for (int site=0; site<gpGame->townPool.size(); ++site)
            if (gpGame->townPool[site].playerOwner>=0 && !gpGame->IsHuman(gpGame->townPool[site].playerOwner))
                nobleGuests(gpGame->townPool[site]);
    if (gpGame->day == 1 && handles(onWeekArmy)) {
        int week = (gpGame->month - 1) * 4 + gpGame->week;
        for (int i = 0; i < kNumHeroes; ++i) {
            hero* who = gpGame->GetHero(THeroID(i));
            if (who->playerOwner >= 0)
                growArmy(who, week);
        }
    }
    if (gpGame->day == 7 && handles(onMilitaryDuty)) {
        for (int i = 0; i < gpGame->generatorPool.size(); ++i)
            transferRecruits(gpGame->generatorPool[i]);
    }
    if (gpGame->day == 1 && handles(onMarket)) {
        refill(gpGame->marketArtifacts, false);
        for (int i = 0; i < gpGame->BlackMarkets.size(); ++i)
            refill(gpGame->BlackMarkets[i].artifacts, true);
    }
}
}
