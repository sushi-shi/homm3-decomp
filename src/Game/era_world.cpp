#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "abstractfile.h"
#include "game.h"
#include "global.h"
#include "advmgr.h"
#include "inputmgr.h"
#include "era_rematch.h"
#include "era_dwelling_types.h"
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
#include "era_dialog.h"
#include "era_commanders.h"
#include "era_beasts.h"
#include "era_festival.h"
#include "era_repairs.h"
#include "era_difficulty.h"
#include "era_career.h"
#include "era_field.h"
#include "era_machines.h"
#include "era_fate.h"
#include "era_conversion.h"
#include "era_profile.h"
#include "era_editor.h"
#include "era_maps.h"
#include "era_neutral.h"
#include "era_options.h"
#include "era_charter.h"
#include "era_town.h"
#include "era_garrison.h"
#include "era_start_options.h"
#include "era_balance.h"
#include "era_mithril.h"
#include "era_dwellings.h"
#include "era_forest.h"
#include "era_officers.h"
#include "era_night.h"
#include "era_input.h"
#include "era_henchmen.h"
#include "era_commanders.h"
#include "era_gear.h"
#include "era_calendar.h"
#include "era_freelancers.h"
#include "era_research.h"
#include "era_enhancement.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_mortality.h"
#include "era_classes.h"
#include "era_magic.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_ranks.h"
#include "era_randomizer.h"
#include "era_factions.h"
#include "era_creatures.h"
#include "era_emissary.h"
#include "bridge.h"
#include "era_rule_host.h"
#include "era_setup.h"
#include "era_turn_order.h"
#include "state.h"
#include "module_memory.h"

#include <limits.h>
#include <map>

namespace Era {
void startAI()
{
    if (!handles(onAIStart))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (unsigned(who->playerOwner) >= kNumPlayers || gpGame->playerDead[who->playerOwner] ||
            gpGame->IsHuman(who->playerOwner))
            continue;
        AIStart e = { gpGame->sSetup.difficulty, who->Level };
        AIStartResult r = {0};
        if (emit(e, r) && r.experience > 0)
            who->GiveExperience(r.experience, true, false);
    }
}

static AITownResult objective(const town& site, int player)
{
    const bool rival = !gpGame->playerDead[player] && !gpGame->IsHuman(player) &&
                       (site.playerOwner < 0 || !gpGame->OnSameTeam(site.playerOwner, player));
    AITown e = { site.playerOwner < 0,
        site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner), player, rival };
    AITownResult r = {0};
    if (rival)
        emit(e, r);
    return r;
}

void focusAI()
{
    if (!handles(onAITown))
        return;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        const town& site = gpGame->townPool[i];
        for (int player = 0; player < kNumPlayers; ++player) {
            const AITownResult r = objective(site, player);
            if (r.radius > 0)
                gpGame->SetVisibility(site.mapX, site.mapY, site.mapZ, player, r.radius, false);
        }
    }
}

int aiTownValue(int player, int townId)
{
    if (!handles(onAITown) || !mapExtra || unsigned(player) >= kNumPlayers ||
        unsigned(townId) >= gpGame->townPool.size())
        return 0;
    const town& site = gpGame->townPool[townId];
    if (!(GetMapExtra(site.get_location()) & (1 << player)))
        return 0;
    return objective(site, player).value;
}

// Each player's turn on a Monday caps the player's own towns and those
// without an owner.
void capTowns(int player)
{
    if (gpGame->day != 1 || gpGame->get_current_turn() <= 1 || !handles(onCityCapacity))
        return;
    for (int id = 0; id < gpGame->townPool.size(); ++id) {
        town& site = gpGame->townPool[id];
        if (site.playerOwner == player || site.playerOwner < 0)
            capTown(site);
    }
}

void capTown(town& site)
{
    const int slots = kNumCreatureTypesPerTown;
    if (site.townType < 0 || site.townType >= kNumTownTypes)
        return;
    CityCapacity e = {0};
    e.town = site.townType;
    e.difficulty = gpGame->sSetup.difficulty;
    e.computer = unsigned(site.playerOwner) < kNumPlayers && !gpGame->IsHuman(site.playerOwner);
    e.citadel = site.HasBuilding(CASTLE_CITADEL_ID, true);
    e.castle = site.HasBuilding(CASTLE_CASTLE_ID, true);
    e.horde = site.HasBuilding(HORDE_ID, true) || site.HasBuilding(HORDE_UPG_ID, true);
    e.secondHorde = site.HasBuilding(HORDE_2_ID, true) || site.HasBuilding(HORDE_2_UPG_ID, true);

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
        // An upgrade replaces the base supply. Some edited maps retain
        // both counts. Cap both and credit the larger surplus just once.
        e.population = max(0, int(site.population[i]));
        if (improved && site.population[slots + i] > e.population)
            e.population = site.population[slots + i];
        e.fight = akCreatureTypeTraits[type].baseFightValue;
        CityCapacityResult r = { 32767 };
        if (!emit(e, r))
            continue;
        if (r.wages && e.computer && haveWorkers() && e.population > r.limit) {
            const int current = read(Peons, site.id);
            store(Peons, site.id, current > INT_MAX - r.wages ? INT_MAX : current + r.wages);
        }
        if (site.population[i] > r.limit)
            site.population[i] = short(r.limit);
        if (improved && site.population[slots + i] > r.limit)
            site.population[slots + i] = short(r.limit);
    }
}

int townUpgrade(const town* site, int unit, int ordinary)
{
    if (!site || !handles(onTownUpgrade) || !unitAvailable(unit))
        return ordinary;
    // 174 wog:23-30 uses the creature's level (MA:L), even in another town.
    const int tier = akCreatureTypeTraits[unit].level;
    const bool built = tier >= 0 && tier < kNumCreatureTypesPerTown &&
                       site->HasBuilding(DWELLING_0_UPG_ID + tier, true);
    const int next = built && ordinary < 0 ?
        upgradedMonster(unit, UpgradedCreatureType(TCreatureType(unit)), false) : eCreatureNone;
    TownUpgrade e = { unit, next, tier, built, site->townType };
    TownUpgradeResult r = { ordinary };
    return emit(e, r) && unitAvailable(r.target) ? r.target : ordinary;
}

// Reserve every recruit before relinquishing control. The stock has
// four entries, but the defenders can use all seven army slots.
static bool defenders(const generator& site, armyGroup& next)
{
    next = site.guards;
    for (int i=0; i<GENERATOR_CREATURE_SLOTS; ++i) {
        const int count = site.population[i];
        if (!count)
            continue;
        if (count < 0 || !unitAvailable(site.type[i]))
            return false;
        int target = -1;
        for (int j=0; j<armyGroup::ARMY_GROUP_SLOT_COUNT; ++j) {
            if (next.numTroops[j] <= 0) {
                if (target < 0)
                    target = j;
            } else if (next.armies[j] == site.type[i] && next.numTroops[j] <= INT_MAX-count) {
                target = j;
                break;
            }
        }
        if (target < 0)
            return false;
        next.armies[target] = site.type[i];
        next.numTroops[target] = max(0,next.numTroops[target]) + count;
    }
    return true;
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
        if (site.mapX < MAP_WIDTH && site.mapY < MAP_HEIGHT && site.mapZ < gpGame->GetNumMapLevels() &&
            gpGame->worldMap.cell(site.mapX, site.mapY, site.mapZ) == trigger)
            break;
    }
    if (id == gpGame->generatorPool.size())
        return false;
    const generator site = gpGame->generatorPool[id];
    if (site.get_owner() != giCurPlayer || (site.genClass == CREATURE_GENERATOR_1 &&
        unsigned(site.genType-80) < 9 && !engine().normalDwellings))
        return false;
    Divest e = { site.genType, site.genClass == CREATURE_GENERATOR_4 };
    DivestResult r = {{0}};
    int i;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        e.creatures[i] = site.type[i];
        r.guards[i] = site.guards.armies[i];
        r.counts[i] = site.guards.numTroops[i];
        r.stock[i] = site.population[i];
    }
    if (!emit(e, r) || !r.prompt[0])
        return false;
    armyGroup guards;
    if (!defenders(site,guards)) {
        NormalDialog("The defending army has no room for all waiting recruits.",NORMAL_DIALOG_DEFAULT);
        return true;
    }
    std::string text = "{";
    text += dwellingName(site.genClass, site.genType);
    text += "}\n\n";
    text += gOwnedByColor[giCurPlayer];
    text += "\n\n";
    text += r.prompt;
    std::vector<type_dialog_resource> pictures;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i)
        if (site.type[i] >= 0)
            addPicture(pictures, RES_MONSTER, site.type[i] | int(site.population[i]) << 16);
    const MemoryActor actor = MemoryActor::forPlayer(giCurPlayer);
    if (!showPictures(text.c_str(),pictures,true) || !actor.current() || unsigned(id) >= gpGame->generatorPool.size())
        return true;
    generator& live = gpGame->generatorPool[id];
    if (live.get_owner() != giCurPlayer || live.genClass != site.genClass || live.genType != site.genType ||
        live.mapX != site.mapX || live.mapY != site.mapY || live.mapZ != site.mapZ)
        return true;
    for (i=0; i<GENERATOR_CREATURE_SLOTS; ++i)
        if (site.type[i] != live.type[i] || site.population[i] != live.population[i])
            return true;
    for (i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (site.guards.armies[i] != live.guards.armies[i] || site.guards.numTroops[i] != live.guards.numTroops[i])
            return true;
    live.guards = guards;
    for (i=0; i<GENERATOR_CREATURE_SLOTS; ++i)
        live.population[i] = 0;
    gpGame->ClaimGenerator(id,NO_PLAYER);
    return true;
}

typedef std::map<unsigned, int> State;
static State g_state;

static unsigned key(Field field, int index)
{
    return (unsigned(field) << 24) | unsigned(index);
}

// Optional v43 trailer. IDs are unsigned because field numbers use all
// eight high bits. A name and a value use the same twelve-bit module slot.
//
//  31      24 23        12 11      4 3   0
// +----------+------------+---------+-----+
// |ModuleName|    slot    | length  |word |
// |ModuleVal |    slot    | actor   |cell |
// +----------+------------+---------+-----+
enum { Signature = 0x4c415245, Version = 1, RulesVersion = 2, MaxEntries = 524288,
       ModuleSlots = 4096, FirstPlayer = 1, FirstHero = 9, FirstTown = 165, TownLimit = 72 };
typedef char CheckMemoryLayout[sizeof(int) == 4 && sizeof(unsigned) == 4 &&
    ModuleName == 227 && ModuleValue == 228 && LastField <= 256 &&
    FirstPlayer + kNumPlayers == FirstHero && FirstHero + kNumHeroes == FirstTown &&
    FirstTown + TownLimit <= 256 ? 1 : -1];

typedef std::map<std::string, int> ModuleSlotsByName;
static ModuleSlotsByName s_slots;
static State s_beforeBattle;
static ModuleSlotsByName s_beforeNames;
static unsigned s_mapEpoch, s_epoch, s_revision;
static bool s_memoryReady, s_haveBattle;

static void resetMemory()
{
    resetTurnOrder();
    ++s_epoch;
    ++s_revision;
    s_memoryReady = s_haveBattle = false;
    s_beforeBattle.clear();
    s_beforeNames.clear();
    s_slots.clear();
}

void startMemory()
{
    if (!s_memoryReady && running() && !network()) {
        s_mapEpoch = ++s_epoch;
        s_memoryReady = true;
    }
}

static bool nameByte(unsigned c)
{
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

static int nameLength(const char* name)
{
    int n = 0;
    while (n < 64 && nameByte(name[n]))
        ++n;
    return name[n] ? 0 : n;
}

static int memoryIndex(int slot, int actor, int cell)
{
    return (slot << 12) | (actor << 4) | cell;
}

// The trailer is sorted. Reconstruct the directory from complete names,
// including inactive modules and modules that cleared their last cell.
static bool directory(const State& data, ModuleSlotsByName& names, bool allow)
{
    State::const_iterator it = data.lower_bound(key(ModuleName, 0));
    if (it == data.end() || (it->first >> 24) > ModuleValue)
        return true;
    if (!allow)
        return false;
    unsigned char seen[ModuleSlots] = {0};
    while (it != data.end() && (it->first >> 24) == ModuleName) {
        const int slot = (it->first >> 12) & 4095;
        const int length = (it->first >> 4) & 255;
        if (!length || length > 64 || seen[slot])
            return false;
        char name[65];
        for (int word = 0; word * 4 < length; ++word, ++it) {
            if (it == data.end() || it->first != key(ModuleName, memoryIndex(slot, length, word)))
                return false;
            const unsigned bytes = unsigned(it->second);
            for (int j = 0; j < 4; ++j) {
                unsigned c = (bytes >> (j * 8)) & 255;
                if (word * 4 + j < length ? !nameByte(c) : c != 0)
                    return false;
                name[word * 4 + j] = char(c);
            }
        }
        name[length] = 0;
        if (names.find(name) != names.end())
            return false;
        names[name] = slot;
        seen[slot] = 1;
    }
    for (; it != data.end() && (it->first >> 24) == ModuleValue; ++it) {
        const int actor = (it->first >> 4) & 255;
        if (!seen[(it->first >> 12) & 4095] || actor >= FirstTown + TownLimit)
            return false;
        if (actor >= FirstTown && unsigned(actor - FirstTown) >= gpGame->townPool.size())
            return false;
    }
    return true;
}

MemoryActor::MemoryActor(int actor, int owner)
    : m_actor(actor), m_owner(owner), m_x(-1), m_y(-1), m_z(-1),
      m_mapEpoch(s_mapEpoch), m_epoch(s_epoch)
{
    if (actor >= FirstTown && gpGame && unsigned(actor - FirstTown) < gpGame->townPool.size()) {
        const town& site = gpGame->townPool[actor - FirstTown];
        m_x = site.mapX;
        m_y = site.mapY;
        m_z = site.mapZ;
    }
}

MemoryActor MemoryActor::forMap()
{
    return MemoryActor(0, -1);
}

MemoryActor MemoryActor::forPlayer(int seat)
{
    return MemoryActor(unsigned(seat) < kNumPlayers ? FirstPlayer + seat : -1, seat);
}

MemoryActor MemoryActor::forHero(int id, int owner)
{
    return MemoryActor(unsigned(id) < kNumHeroes && unsigned(owner) < kNumPlayers ? FirstHero + id : -1, owner);
}

MemoryActor MemoryActor::forTown(int id, int owner, bool neutral)
{
    const bool authorized = unsigned(owner) < kNumPlayers || (neutral && owner == -1);
    return MemoryActor(unsigned(id) < TownLimit && authorized ? FirstTown + id : -1, owner);
}

bool MemoryActor::sameMap() const
{
    return m_mapEpoch == s_mapEpoch && s_memoryReady && gpGame && !network() && running();
}

const char* MemoryActor::problem() const
{
    if (m_epoch != s_epoch || !sameMap())
        return "module memory belongs to a different or inactive map or battle attempt";
    if (m_actor < 0)
        return "invalid module memory actor or owner";
    if (m_owner >= 0 && gpGame->playerDead[m_owner])
        return "module memory owner is no longer active";
    if (m_actor >= FirstTown) {
        int id = m_actor - FirstTown;
        if (unsigned(id) >= gpGame->townPool.size())
            return "module memory town is missing";
        const town& site = gpGame->townPool[id];
        if (site.id != id || site.playerOwner != m_owner ||
            site.mapX != m_x || site.mapY != m_y || site.mapZ != m_z)
            return "module memory town or owner changed";
    } else if (m_actor >= FirstHero) {
        int id = m_actor - FirstHero;
        const hero* h = gpGame->GetHero(THeroID(id));
        if (!h || h->id != id || h->playerOwner != m_owner)
            return "module memory hero or owner changed";
    }
    return NULL;
}

static int moduleSlot(const char* name)
{
    ModuleSlotsByName::const_iterator it = s_slots.find(name);
    return it != s_slots.end() ? it->second : -1;
}

static int availableSlot()
{
    int slot = 0;
    for (State::const_iterator it = g_state.lower_bound(key(ModuleName, 0));
         it != g_state.end() && (it->first >> 24) == ModuleName; ++it) {
        int used = (it->first >> 12) & 4095;
        if (used > slot)
            break;
        slot = used + 1;
    }
    return slot;
}

static bool rejectMemory(const Listener& who, const char* reason)
{
    rejectRequest(who, reason);
    return false;
}

static bool rejectCell(const Listener& who, const char* reason, int cell)
{
    char message[100];
    sprintf(message, "%s at module memory cell %d", reason, cell);
    return rejectMemory(who, message);
}

// An existing rule can keep using its original save rows through private
// cells. No duplicate module value or subscription is needed to load them.
// A player preference follows the current owner, even on a hero walk.
struct HeroCell {
    const char* module;
    int cell;
    Field field;
    unsigned limit;
    enum Scope { Hero, Owner } scope;

    int index(int actor, int player) const
    {
        return scope == Owner ? player : actor - FirstHero;
    }
};

static const HeroCell s_heroCells[] = {
    {"estate_income", 0, EstateChoice, 15, HeroCell::Hero},
    {"estate_income", 1, EstateGift, 8, HeroCell::Hero},
    {"estate_income", 2, EstateTold, 1, HeroCell::Owner}
};

bool readMemory(const Listener& who, const MemoryActor& actor, int* cells)
{
    memset(cells, 0, 16 * sizeof(*cells));
    if (!activeListener(who) || !nameLength(who.module))
        return rejectMemory(who, "invalid module memory listener");
    const char* reason = actor.problem();
    if (reason)
        return rejectMemory(who, reason);
    int slot = moduleSlot(who.module);
    if (slot >= 0)
        for (int i = 0; i < 16; ++i)
            cells[i] = read(ModuleValue, memoryIndex(slot, actor.m_actor, i));
    if (actor.m_actor >= FirstHero && actor.m_actor < FirstTown)
        for (size_t j = 0; j < sizeof(s_heroCells) / sizeof(s_heroCells[0]); ++j) {
            const HeroCell& row = s_heroCells[j];
            if (!strcmp(who.module, row.module))
                cells[row.cell] = read(row.field, row.index(actor.m_actor, actor.m_owner));
        }
    return true;
}

bool fitsState(int ordinaryDelta, int memoryDelta)
{
    const __int64 ordinary = __int64(g_state.size()) + ordinaryDelta;
    return ordinaryDelta >= -MaxEntries && ordinaryDelta <= MaxEntries && ordinary >= 0 &&
           ordinary + memoryDelta >= 0 && ordinary + memoryDelta <= MaxEntries;
}

bool prepareMemory(const Listener& who, const MemoryActor& actor, const int* cells,
                   const MemoryEdit* edits, PendingMemory& pending, int ordinaryDelta)
{
    pending.m_edits = 0;
    int live[16];
    if (!readMemory(who, actor, live))
        return false;
    unsigned changed = 0;
    int delta = 0;
    for (int i = 0; i < 16; ++i) {
        if (cells[i] != live[i])
            return rejectCell(who, "snapshot changed", i);
        if (unsigned(edits[i].write) > 1)
            return rejectCell(who, "invalid write flag", i);
        if (edits[i].write && edits[i].value != live[i]) {
            changed |= 1u << i;
            pending.m_values[i] = edits[i].value;
            delta += (edits[i].value != 0) - (live[i] != 0);
        }
    }
    unsigned unbound = changed;
    if (changed && actor.m_actor >= FirstHero && actor.m_actor < FirstTown)
        for (size_t j = 0; j < sizeof(s_heroCells) / sizeof(s_heroCells[0]); ++j) {
            const HeroCell& row = s_heroCells[j];
            const unsigned bit = 1u << row.cell;
            if (!(changed & bit) || strcmp(who.module, row.module))
                continue;
            if (unsigned(pending.m_values[row.cell]) > row.limit)
                return rejectCell(who, "value outside the saved field", row.cell);
            pending.m_keys[row.cell] = key(row.field, row.index(actor.m_actor, actor.m_owner));
            unbound &= ~bit;
        }
    int slot = moduleSlot(who.module);
    if (slot < 0 && unbound) {
        slot = availableSlot();
        if (slot >= ModuleSlots)
            return rejectMemory(who, "no free module memory slot");
        delta += (nameLength(who.module) + 3) / 4;
    }
    if (!fitsState(ordinaryDelta, delta))
        return rejectMemory(who, "module memory would exceed the saved game capacity");
    if (changed) {
        strcpy(pending.m_module, who.module);
        pending.m_slot = slot;
        for (int cell = 0; cell < 16; ++cell)
            if (unbound & (1u << cell))
                pending.m_keys[cell] = key(ModuleValue, memoryIndex(slot, actor.m_actor, cell));
        pending.m_revision = s_revision;
        pending.m_edits = changed;
    }
    return true;
}

void commitMemory(PendingMemory& pending)
{
    const unsigned changed = pending.m_edits;
    pending.m_edits = 0;
    if (!changed || pending.m_revision != s_revision || network() || !running())
        return;
    ++s_revision;
    const int slot = pending.m_slot;
    if (slot >= 0 && moduleSlot(pending.m_module) < 0) {
        const int length = nameLength(pending.m_module);
        for (int word = 0; word * 4 < length; ++word) {
            unsigned bytes = 0;
            for (int j = 0; j < 4 && word * 4 + j < length; ++j)
                bytes |= unsigned(pending.m_module[word * 4 + j]) << (j * 8);
            g_state[key(ModuleName, memoryIndex(slot, length, word))] = int(bytes);
        }
        s_slots[pending.m_module] = slot;
    }
    for (int i = 0; i < 16; ++i)
        if (changed & (1u << i)) {
            const unsigned id = pending.m_keys[i];
            int value = pending.m_values[i];
            if (value)
                g_state[id] = value;
            else
                g_state.erase(id);
        }
}

// The rules' memory before a battle that may be fought again.
void keepState(bool restore)
{
    if (restore) {
        if (!s_haveBattle)
            return;
        State& kept = s_beforeBattle;
        // The player's spell slots belong to the interface. In ERA they are
        // saved separately by BattleSpellsPanel, outside the rules' memory.
        // Keep both new assignments and slots cleared during this attempt.
        unsigned first = key(BattleBookmark, 0), last = key(BattleBookmark, 0xffffff);
        kept.erase(kept.lower_bound(first), kept.upper_bound(last));
        for (State::const_iterator it = g_state.lower_bound(first); it != g_state.end() && it->first <= last; ++it)
            kept.insert(*it);
        g_state = kept;
        s_slots = s_beforeNames;
        ++s_epoch;
        ++s_revision;
    } else {
        s_beforeBattle = g_state;
        s_beforeNames = s_slots;
        s_haveBattle = true;
    }
}

void reportPath(char* path,int size)
{
    const char* dir=profileDirectory();
    _snprintf(path,size-1,"%s\\ermvardump.txt",dir ? dir : ".");
    path[size-1]=0;
}

// The dump of the cheat menu ("1 wog - cheat menu.erm" 512). The original numbers
// its lines and writes each variable that is not 0. Here these are the values that
// the scripts keep in the save, with the number of the field from era/state.h.
bool exportState()
{
    char path[MAX_PATH];
    reportPath(path,sizeof(path));
    FILE* out=fopen(path,"wt");
    if (!out) {
        report("The dump of the script values could not be written.");
        return false;
    }
    fprintf(out,"[Variable Dump]\n");
    int line=0;
    for (State::const_iterator it=g_state.begin();it!=g_state.end();++it)
        if (it->second && (it->first >> 24) != ModuleName && (it->first >> 24) != ModuleValue)
            fprintf(out,"%d=s%u[%u] = %d\n",++line,it->first>>24,it->first&0xffffff,it->second);
    return fclose(out)==0;
}

void clearState()
{
    resetMemory();
    resetSecretClasses();
    g_state.clear();
}

void clearMapState()
{
    resetMemory();
    resetSecretClasses();
    // A campaign can change maps in memory or save after the victory screen.
    // Keep only the values captured with its pool of returning heroes.
    for (State::iterator it = g_state.begin(); it != g_state.end();) {
        if ((it->first >> 24) == CarriedCredit || (it->first >> 24) == CarriedScholar ||
            (it->first >> 24) == CarriedReborn || (it->first >> 24) == CarriedCommander ||
            (it->first >> 24) == CarriedHench || (it->first >> 24) == CarriedMachine ||
            (it->first >> 24) == CarriedCareer || (it->first >> 24) == OfficerUnlock ||
            (it->first >> 24) == CarriedEmissary)
            ++it;
        else
            g_state.erase(it++);
    }
}

static void moveCampaignValues(bool arriving, Field live, Field saved, int first, int count)
{
    for (int i = first; i < first+count; ++i)
        store(arriving ? live : saved, i, read(arriving ? saved : live, i));
}

// The old seat may be vacant for an off-map story hero. The destination
// must be a live hero in the assigned player's roster, even if a rule is
// interested only in equipment handed over later in map initialization.
bool campaignActor(CampaignActor& actor, const hero& source, const hero* recipient, int owner)
{
    if (!running() || unsigned(source.id) >= kNumHeroes ||
        (unsigned(owner) >= kNumPlayers && (recipient || owner != NO_PLAYER)) ||
        (recipient && (recipient->id != source.id || gpGame->GetHero(source.id) != recipient)))
        return false;
    actor.hero = source.id;
    actor.owner = owner;
    actor.human = owner >= 0 && gpGame->IsHuman(owner);
    actor.localPlayer = actor.human && gpGame->IsLocalHuman(owner);
    actor.arriving = recipient != NULL;
    return true;
}

// The script selects parts of the record but cannot change the recipient,
// supply quantities or reach module memory.
static void campaignHero(const hero& source, const hero* recipient, int owner)
{
    CampaignHero e = {{0}};
    if (!handles(onCampaignHero) || !campaignActor(e.actor,source,recipient,owner))
        return;
    const int id = e.actor.hero;
    const bool arriving = e.actor.arriving != 0;
    henchSettings(id,e.hench);
    e.banner = read(arriving ? CarriedHench : HenchState,id*8+4);
    CampaignHeroResult r = {0};
    if (!emit(e,r))
        return;

    if (!arriving) {
        carryEmissary(id);
        carryMachines(source);
        if (r.reborn)
            store(CarriedReborn, id, read(RebornDraws, id));
    }
    if (r.mastery)
        moveCareer(id,arriving);
    if (r.henchman && e.hench.campaign)
        carryHench(e,r.banner != 0);
    if (r.commander)
        moveCampaignValues(arriving, CommanderState, CarriedCommander, id*32, CommanderFields);
    if (r.primary)
        moveCampaignValues(arriving, PrimaryCredit, CarriedCredit, id, 1);
    if (r.scholar)
        moveCampaignValues(arriving, ScholarPool, CarriedScholar, id, 1);
}

void carryHero(const hero& source)
{
    campaignHero(source,NULL,source.playerOwner);
}

void transferHero(const hero& source, const hero& recipient, int owner)
{
    campaignHero(source,&recipient,owner);
}

int tile(const type_point& point)
{
    return (point.z * 1024 + point.y) * 1024 + point.x;
}

int read(Field field, int index)
{
    State::const_iterator it = g_state.find(key(field, index));
    return it != g_state.end() ? it->second : 0;
}

void store(Field field, int index, int value)
{
    // Only commitMemory can publish a module name and its cells.
    if (field == ModuleName || field == ModuleValue || index < 0 || index > 0xffffff)
        return;
    if (value)
        g_state[key(field, index)] = value;
    else
        g_state.erase(key(field, index));
}

// Two map levels fill the first 0x200000 MonsterLoot keys. After a
// resolved encounter, overflow follows the player, never a new band at
// the old square. Identical undelivered prizes share one count.
static int heldSpoils(int player)
{
    return 0x200000 + player*kNumArtifacts;
}

void holdSpoils(int player, int artifact)
{
    const int row = heldSpoils(player) + artifact;
    store(MonsterLoot,row,read(MonsterLoot,row)+1);
}

int claimSpoils(hero& visitor)
{
    const int first = heldSpoils(visitor.playerOwner);
    const unsigned start = key(MonsterLoot,first);
    State::const_iterator it = g_state.lower_bound(start);
    for (; it != g_state.end() && it->first-start < kNumArtifacts; ++it) {
        const int id = it->first-start;
        if (id < eArtifactCentaursAxe || it->second <= 0 ||
            (visitor.get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY &&
             !visitor.can_equip_artifact(TArtifact(id),eArtifactSlotAny)))
            continue;
        const int count = it->second;
        store(MonsterLoot,first+id,count-1);
        if (visitor.GiveArtifact(type_artifact(TArtifact(id)),true,true))
            return id;
        store(MonsterLoot,first+id,count);
        break;
    }
    return eArtifactNone;
}

// Optional trailer after recorded events. A stock save ends at this boundary.
// Little-endian 32-bit words. Write sorted keys for reproducible saves.
bool saveState(TAbstractFile* out)
{
    if (network())
        return true;
    saveTeams();
    if (g_state.empty() && !Rules::active())
        return true;
    unsigned header[3] = { Signature, Rules::active() ? RulesVersion : Version, g_state.size() };
    if (header[2] > MaxEntries) {
        report("The script data exceeds the saved game capacity.");
        return false;
    }
    if (out->write(header, sizeof(header)) != sizeof(header))
        return false;
    for (State::const_iterator it = g_state.begin(); it != g_state.end(); ++it) {
        if (out->write(&it->first, 4) != 4 || out->write(&it->second, 4) != 4)
            return false;
    }
    return !Rules::active() || Rules::writeState(out);
}

static bool validStateValue(Field field, int value)
{
    switch (field) {
    case AISearchRadius:
        return value >= 1 && value <= 65536;
    case ForestFire:
        return validFire(value);
    case CaveTreasure:
        // One byte per unclaimed trail artifact, stored as its index plus one.
        return (value & 255) <= kNumArtifactTypes && (unsigned(value) >> 8) <= kNumArtifactTypes;
    // Player and hero references are one-based. A missing entry denotes
    // none. Old saves can also announce a newly founded kingdom.
    case TyrantPlayer:
    case Outlaws:
    case InvaderTeam:
        return value >= 1 && value <= kNumPlayers;
    case WantedNotice:
    case BanditHero:
        if (field == WantedNotice && value < 0)
            return value <= KingdomNotice && value > KingdomNotice - kNumPlayers;
        return value >= 1 && value <= kNumHeroes;
    default:
        return true;
    }
}

// Each slot has a type row and up to four associated values. Skip the
// unoccupied parts of all pools and keep banner orders independent.
static void restoreStackRecords()
{
    if (!beginRankRestore())
        return;
    const Field fields[] = {StackType, StackCount, StackXP, StackBanner, BannerCount};
    for (int i=0; i<sizeof(fields)/sizeof(fields[0]); ++i) {
        const Field field = fields[i];
        State::iterator it = g_state.lower_bound(key(field,0));
        while (it != g_state.end() && (it->first >> 24) == field) {
            const unsigned id = it->first;
            const int slot = id & 0xffffff;
            if (field == StackType) {
                // A stale type may erase its own row and the next field.
                restoreRank(slot);
                it = g_state.lower_bound(id+1);
            } else if (!read(StackType, slot)) {
                g_state.erase(it++);
            } else {
                ++it;
            }
        }
    }
}

bool loadState(TAbstractFile* in, bool allowModules)
{
    unsigned header[3];
    unsigned count = in->read(header, sizeof(header));
    if (network()) {
        if (count == sizeof(header) && header[0] == Signature)
            report("The data of the scripts in this saved game is not used in a network game.");
        return true;
    }
    if (Rules::active() && allowModules && (!count || (count == sizeof(header) && header[1] != RulesVersion))) {
        report("The saved scenario is missing its rule state");
        return false;
    }
    if (!count) {
        clearWeek();
        resetSpecies();
        resetCharter();
        Rules::resetRosterValues();
        clearState();
        startMemory();
        restoreStackRecords();
        return true;
    }
    if (count != sizeof(header) || header[0] != Signature ||
        header[1] != (Rules::active() && allowModules ? RulesVersion : Version) || header[2] > MaxEntries)
        return false;
    State next;
    unsigned previous = 0;
    for (unsigned i = 0; i < header[2]; ++i) {
        unsigned id;
        int value;
        if (in->read(&id, 4) != 4 || in->read(&value, 4) != 4 ||
            id <= previous || !(id >> 24) || (id >> 24) >= LastField || !value)
            return false;
        const unsigned field = id >> 24;
        if ((field == RuleDawn || field == RuleDusk) &&
            (!Rules::active() || value < 1 || value > 32767 || (id & 0xffffff) >= kNumPlayers))
            return false;
        if (field == ArtifactWeek && (!Rules::active() || value < 2 || value > 32767 ||
            (id & 0xffffff) >= 2*kNumPlayers))
            return false;
        if (field == AsmodeusPower && (!Rules::active() || value < 1 || value > 82 || (id & 0xffffff)))
            return false;
        if ((field == RuleCredits || field == RulePractice) &&
            (!Rules::active() || value < 1 || (id & 0xffffff) >= kNumHeroes))
            return false;
        if (!validStateValue(Field(id >> 24), value))
            return false;
        if ((id >> 24) == Fates && !validFateEntry(id & 0xffffff, value))
            return false;
        if ((id >> 24) == CurseItem && !validSealedItem(id & 0xffffff, value))
            return false;
        if ((id >> 24) == MachineStockpile) {
            unsigned slot = id & 0xffffff;
            if (slot > 3*kNumHeroes || (slot==3*kNumHeroes ? value!=1 : value<1 || value>=1000000))
                return false;
        }
        if ((id >> 24) == ArtifactBans && (id != key(ArtifactBans, 0) || unsigned(value) >= (1u << ExtraBanCount)))
            return false;
        // Each stored site transfer requires at least a move and a site.
        if (id == key(SiteReplay, 0) && unsigned(value) > header[2] / 2)
            return false;
        next[id] = value;
        previous = id;
    }
    ModuleSlotsByName names;
    if (!directory(next, names, allowModules && running()))
        return false;
    if (header[1] == RulesVersion && !Rules::readState(in))
        return false;
    clearWeek();
    resetSpecies();
    resetCharter();
    Rules::resetRosterValues();
    resetSecretClasses();
    resetMemory();
    g_state.swap(next);
    loadMachineStockpiles();
    s_slots.swap(names);
    startMemory();
    restoreSearchDistance();
    // As on a new map, the base roster precedes variations, charter
    // effects, dated creature bonuses and the current player's discount.
    Rules::loadRosterValues();
    restoreGrowth();
    configureGear(true);
    applyArtifactRules();
    loadArtifactLocks();
    // Take the map's original snapshot first, then reconstruct the full
    // price and finally apply the current player's discount.
    loadCharter();
    loadGarrisons();
    restoreStackRecords();
    if (!TurnOrder(TurnPhaseRestore, -1, false).finish())
        return false;
    charterPrices(giCurPlayer);
    loadClassOptions();
    loadSpecies();
    loadWeek();
    loadHeroes();
    return true;
}

void setupTown(town& site)
{
    int owner = site.playerOwner;
    StartingTown e = { owner, owner >= 0 && gpGame->player[owner].IsHuman(), site.townType };
    StartingTownResult r = {0};
    if (emit(e, r) && r.removeForts) {
        // A scenario objective can depend on the exact starting defenses.
        // Leave those towns and irreplaceable fortifications untouched.
        const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
        const LossConditionStruct& lose = gpGame->sMapHeader.m_lossCondition;
        if ((win.Type == eVCCaptureTown || win.Type == eVCUpgradeTown ||
             win.Type == eVCBuildHolyGrailStruct || win.Type == eVCTransportArtifact) &&
            site.mapX == win.TownX && site.mapY == win.TownY && site.mapZ == win.TownZ)
            return;
        if (lose.Type == eLCLoseTown && site.mapX == lose.TownX &&
            site.mapY == lose.TownY && site.mapZ == lose.TownZ)
            return;
        if (!site.HasBuilding(CASTLE_FORT_ID, true))
            return;
        for (int id = CASTLE_FORT_ID; id <= CASTLE_CASTLE_ID; ++id)
            if (site.HasBuilding(id, true) && !site.is_legal_building(type_building_id(id)))
                return;
        site.demolish(CASTLE_CASTLE_ID);
        site.demolish(CASTLE_CITADEL_ID);
        site.demolish(CASTLE_FORT_ID);
        gpGame->ConvertObject(gpGame->get_cell(site.get_location()));
    }
}

// Rules that the original asks about every object, from the first square of
// the map to the last, before WoGification replaces any of them.
static void setupObjects(SiteStageNames stage)
{
    const SiteScan scan(stage);
    const bool towns = stage == SiteStageReplace && handles(onStartingTown);
    if (stage != SiteStageReplace && scan.empty())
        return;
    int interval[2] = {0};
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (!cell->is_trigger)
                    continue;
                type_point point(x, y, z);
                // A visiting hero hides the town's type and pool index,
                // but the entrance retains its place in the shared scan.
                if (towns && (cell->type == TOWN || (cell->type == HERO && canUncover(cell) &&
                        cell->get_map_object() == TOWN && cell->cell_is_trigger()))) {
                    const unsigned id = cell->get_map_extraInfo();
                    if (id < gpGame->townPool.size())
                        setupTown(gpGame->townPool[id]);
                } else if (stage == SiteStageReplace && (cell->type == RESOURCE || cell->type == CAMPFIRE))
                    seedMithril(cell, point, interval);
                else
                    scan.visit(*cell,point);
            }
}

// "!#" of the scripts: right after the map is read, before anything on it is drawn.
void readInstructions()
{
    joinWarfare(false);
    // Numbered instructions run highest first, then the unnumbered
    // Advanced Classes greetings (lines 110 and 119) and portraits.
    chooseTrainingRates();             // 78 wog, line 539
    postGuards();                      // 36 wog, line 860
    assignSiteSpells();                // 35 wog, line 55
    greetings();
    chooseClassPictures();
    prepareHeroes(true);
    presetHeroes();
    classSetup();
    randomSkills();
}

// PI and OnAfterErmInstructions: the numbers for skills change once the map is complete.
// Its heroes begin the first day with the movement that the game's own numbers give.
void mapComplete()
{
    joinWarfare(true);
    careerRates();
}

static void beginMap()
{
    reportOwnScripts();
    // gem_fixes.erm 386-395 writes the level cap with UN:J1. Training,
    // experience awards and the save header consult this same map field.
    gpGame->sMapHeader.m_maxHeroLevel = levelCap();
    mapComplete();
    startHeroes();
    startMessages();
    changeNeutralTowns();
    restrictSources();
    startCalendar();
    organizeSkills();
    replaceSailingLessons();
    setupObjects(SiteStageReplace);
    // ES_OnIterateAllMapObjects follows the WoG pass. Its scholars get
    // their numbers here, between the original monster loot draws.
    setupObjects(SiteStageConvert);
    // 7 wog, lines 76-143. Option 769 has already put loot on the monsters
    // using the map's original classes. Merchants and chests use the new ones.
    configureGear(false);
    applyArtifactRules();
    lateClasses();
    // OnAfterErmInstructions. The numbered ERA Scripts follow script 7.
    // 764 prices the machines before 771 can remove a hero's skills.
    initMines();                         // 755
    if (handles(onStartingArmy))
        for (int h = 0; h < kNumHeroes; ++h)
            prepareArmy(gpGame->GetHero(THeroID(h)), false);
    varyMap();                           // 771
    replaceNavigators();                 // 773
    // Night merchants draw after monster loot and before WoG's chests.
    SiteScan(SiteStageScatter).scatter();
    plantTrees();
    // OnAfterErmInited, before the scripts of the first day.
    recallEnhancements();
    startResearch();
    // First Money and the Tyrant run on OnAfterErmInstructions. The
    // replacements of script 78 run later, on the first day's timer.
    newGame();
    foundKingdom();
    // Option 882 also runs on OnAfterErmInstructions.
    const SiteScan supply(SiteStageStock);
    if (supply.selected(DEAD_GUY)) {
        type_point at(-1, 0, 0);
        NewmapCell* cell;
        while ((cell = nextObject(DEAD_GUY, -1, at)) != NULL)
            supply.visit(*cell,at);
    }
    convertWorld(true);
    if (advancedClasses())
        for (int c=0; c<kNumHeroes; ++c) {
            hero* who=gpGame->GetHero(THeroID(c));
            if (who->id==c && who->playerOwner>=0)
                reviewCareer(who,false);
        }
    if (handles(onMapSite) || handles(onSettlement))
        setupSettlements();
    // Roll every disposition before the first change in strength.
    // The diplomacy rule sees the resulting stacks.
    setupObjects(SiteStageMood);
    setupObjects(SiteStageStrength);
    setupObjects(SiteStageDiplomacy);
}

// CalledBeforeTurn1New of WoG (0x4F04F6), after "newday.wav" and before the events of the map.
void firstDay()
{
    gbInNewGameSetup = 1;
    godsStart();
    beginMap();
    startCharter(true);
    newDay();
    disguiseHeroes();
    finishRecovery();
    gbInNewGameSetup = 0;
    ready(false);
}

void refreshRoute()
{
    if (!plugins())
        return;
    gpAdvManager->ShowRoute(1, 1, 1);
    gpAdvManager->lastHoverX = -1;
    gpInputManager->ForceMouseMove();
}

// "wog native dialogs.era" (0x10020190, 0x10020200) keeps the best spell of the
// player until the next turn of that player (0x10020360).
int worldSight(int player, bool air)
{
    const int seen = read(WorldSight, 2 * player + air);
    return seen / 8 == gpGame->get_current_turn() ? seen % 8 : 0;
}

void rememberSight(int player, bool air, int level)
{
    if (level + 1 > worldSight(player, air))
        store(WorldSight, 2 * player + air, 8 * gpGame->get_current_turn() + level + 1);
}

// The scripts that run once a day (timerOnce) belong to the turn of its first player.
// AI taverns roll at the start of their turn, including the first Monday.
void tavernArmies(int player)
{
    if (gpGame->day != 1 || player < 0 || player >= kNumPlayers)
        return;
    int i;
    if (handles(onStartingArmy))
        for (i = 0; i < 2; ++i) {
            const int id = gpGame->player[player].recruits[i];
            if (id >= 0 && id < kNumHeroes)
                prepareArmy(gpGame->GetHero(THeroID(id)), true);
        }
}

// Before the first turn of a day, when the income of the day is paid already. The
// scripts answer from the one with the highest number down, then by name.
void newDay()
{
    beginDay();
    TurnOrder day(TurnPhaseDay, -1, true);
    const bool monday = gpGame->day == 1, later = gpGame->get_current_turn() > 1;
    if (!day.before(5200))
        return;
    burnTrees();
    if (!day.before(5100))
        return;
    planBands();
    if (!day.before(5000))
        return;
    beastDay();
    if (!day.before(4800))
        return;
    gateDay();
    if (!day.before(4700))
        return;
    charterDay();
    if (!day.before(4600))
        return;
    reopenLandmarks();
    if (!day.before(4500))
        return;
    if (monday && later)
        expireSkills();
    if (!day.before(4400))
        return;
    // OnEveryDay runs in decreasing script number. On Mondays the six
    // freelance companies are picked between the two schools' lessons.
    prepareLessons(32);                   // 62, Battle Academy
    if (!day.before(4300))
        return;
    if (monday)
        drawCompanies();                 // 57
    if (!day.before(4200))
        return;
    prepareLessons(62);                   // 50, School of Wizardry
    if (!day.before(4100))
        return;
    if (!later)
        startSites();                    // 48, Adventure Cave
    if (!day.before(3900))
        return;
    if (!later)
        fillGarrisons();
    else if (monday)
        growGuards();
    if (!day.before(3600))
        return;
    mondayMachines();
    if (!day.before(3500))
        return;
    nobleWeek();
    if (!day.before(3400))
        return;
    if (!later) {
        // On the first day the owner is already selected. On later days
        // the replay still belongs to the previous turn until startTurn.
        repairMonsters();
        if (!day.before(3300))
            return;
        festivalDay(false,false);
        if (!day.before(3200))
            return;
        challengeDay();
    }
    day.finish();
}
}
