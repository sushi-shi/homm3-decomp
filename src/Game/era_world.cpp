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
#include "mapformat.h"
#include "misc.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_sale.h"
#include "era_store.h"
#include "era_repairs.h"
#include "era_difficulty.h"
#include "era_machines.h"
#include "era_fate.h"
#include "era_profile.h"
#include "era_maps.h"
#include "era_options.h"
#include "era_rules.h"
#include "era_garrison.h"
#include "era_balance.h"
#include "era_dwellings.h"
#include "era_forest.h"
#include "era_input.h"
#include "era_gear.h"
#include "era_calendar.h"
#include "era_roamers.h"
#include "era_skills.h"
#include "era_specialty.h"
#include "era_classes.h"
#include "era_magic.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_hooks.h"
#include "era_occasion.h"
#include "era_world_api.h"
#include "era_factions.h"
#include "era_creatures.h"
#include "era_emissary.h"
#include "bridge.h"
#include "era_rule_host.h"
#include "state.h"
#include "era_actor.h"
#include "savegame.h"

#include <limits.h>
#include <map>

namespace Era {
int townUpgrade(const town* site, int unit, int ordinary)
{
    if (!site || !handles(onTrainingOffered) || !unitAvailable(unit))
        return ordinary;
    // 174 wog:23-30 uses the creature's level (MA:L), even in another town.
    const int tier = akCreatureTypeTraits[unit].level;
    const bool built = tier >= 0 && tier < kNumCreatureTypesPerTown &&
                       site->HasBuilding(DWELLING_0_UPG_ID + tier, true);
    TrainingOffered e = { site->id, unit, built };
    TrainingOfferedResult r = { ordinary };
    return emit(e, r) && unitAvailable(r.target) ? r.target : ordinary;
}

typedef std::map<unsigned, int> State;
static State g_state;

// A number is kept under its field in the highest byte and an index below it.
enum { FieldShift = 24, LastIndex = 0xffffff };

static unsigned key(Field field, int index)
{
    return (unsigned(field) << FieldShift) | unsigned(index);
}

enum { Signature = 0x4c415245, Version = 1, RulesVersion = 4, MaxEntries = 524288,
       MapActor = 0, FirstPlayer = 1, FirstHero = 9 };
// The kinds of machines that a hero can own more than one of, see era_machines.cpp.
// The words before the saved numbers.
enum { SignatureWord, VersionWord, CountWord, HeaderWords };
typedef char CheckLayout[sizeof(int) == 4 && sizeof(unsigned) == 4 && LastField <= 256 &&
    FirstPlayer + kNumPlayers == FirstHero ? 1 : -1];

static State s_beforeBattle;
static unsigned s_mapEpoch, s_epoch;
static bool s_memoryReady, s_haveBattle;
static bool s_dayOpens;

static void resetMemory()
{
    restoreDimensionDoor();
    s_dayOpens = false;
    ++s_epoch;
    s_memoryReady = s_haveBattle = false;
    s_beforeBattle.clear();
}

void startMemory()
{
    if (!s_memoryReady && running() && !network()) {
        s_mapEpoch = ++s_epoch;
        s_memoryReady = true;
    }
}

MemoryActor::MemoryActor(int actor, int owner)
    : m_actor(actor), m_owner(owner), m_mapEpoch(s_mapEpoch), m_epoch(s_epoch) {}

MemoryActor MemoryActor::forMap()
{
    return MemoryActor(MapActor, NO_PLAYER);
}

MemoryActor MemoryActor::forPlayer(int seat)
{
    return MemoryActor(unsigned(seat) < kNumPlayers ? FirstPlayer + seat : -1, seat);
}

MemoryActor MemoryActor::forHero(int id, int owner)
{
    return MemoryActor(unsigned(id) < kNumHeroes && unsigned(owner) < kNumPlayers ? FirstHero + id : -1, owner);
}

bool MemoryActor::sameMap() const
{
    return m_mapEpoch == s_mapEpoch && s_memoryReady && gpGame && !network() && running();
}

bool MemoryActor::current() const
{
    if (m_epoch != s_epoch || !sameMap() || m_actor < 0 || (m_owner >= 0 && gpGame->playerDead[m_owner]))
        return false;
    if (m_actor < FirstHero)
        return true;
    const hero* h = gpGame->GetHero(THeroID(m_actor - FirstHero));
    return h && h->id == m_actor - FirstHero && h->playerOwner == m_owner;
}

bool fitsState(int change)
{
    const __int64 size = __int64(g_state.size()) + change;
    return size >= 0 && size <= MaxEntries;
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
        unsigned first = key(BattleBookmark, 0), last = key(BattleBookmark, LastIndex);
        kept.erase(kept.lower_bound(first), kept.upper_bound(last));
        for (State::const_iterator it = g_state.lower_bound(first); it != g_state.end() && it->first <= last; ++it)
            kept.insert(*it);
        g_state = kept;
        Store::keep(true);
        ++s_epoch;
    } else {
        s_beforeBattle = g_state;
        Store::keep(false);
        s_haveBattle = true;
    }
}

void clearState()
{
    resetMemory();
    g_state.clear();
    Store::clear();
}

void clearMapState()
{
    resetMemory();
    Store::clearMap();
    // A campaign can change maps in memory or save after the victory screen.
    // Keep only the values captured with its pool of returning heroes.
    for (State::iterator it = g_state.begin(); it != g_state.end();) {
        const unsigned field = it->first >> FieldShift;
        if (field == CarriedMachine || field == CarriedEmissary)
            ++it;
        else
            g_state.erase(it++);
    }
}

void carryHero(const hero& source)
{
    if (!running() || unsigned(source.id) >= kNumHeroes)
        return;
    Store::depart(source.id);
    carryEmissary(source.id);
    carryMachines(source);
}

void transferHero(const hero& recipient, int owner)
{
    // A hero reserved for a later chapter can still be waiting for an owner.
    if (running() && unsigned(recipient.id) < kNumHeroes && unsigned(owner) < kNumPlayers) {
        Store::arrive(recipient.id);
        loadSpecialty(recipient.id);
    }
}

enum { TileSpan = 1024 };       // more than any map is wide

int tile(const type_point& point)
{
    return (point.z * TileSpan + point.y) * TileSpan + point.x;
}

int read(Field field, int index)
{
    State::const_iterator it = g_state.find(key(field, index));
    return it != g_state.end() ? it->second : 0;
}

void store(Field field, int index, int value)
{
    if (index < 0 || index > LastIndex)
        return;
    if (value)
        g_state[key(field, index)] = value;
    else
        g_state.erase(key(field, index));
}

// The ordinary save has a byte for each outdoor dwelling slot and for
// the victory creature. Keep their wider values in the scenario's own
// state. Entry zero is the victory condition. Others follow generatorPool.
static void saveWideCreatures()
{
    g_state.erase(g_state.lower_bound(key(WideCreature, 0)), g_state.upper_bound(key(WideCreature, LastIndex)));
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    if (win.Type == eVCAccumulateCreature && win.CreatureType >= CREATURE_ID_NONE_BYTE)
        store(WideCreature, 0, win.CreatureType);
    if (unitLimit() <= CREATURE_ID_NONE_BYTE)
        return;
    int index = 0;
    for (unsigned i = 0; i < gpGame->generatorPool.size(); ++i)
        for (int slot = 0; slot < GENERATOR_CREATURE_SLOTS; ++slot) {
            const TCreatureType type = gpGame->generatorPool[i].type[slot];
            ++index;
            if (type >= CREATURE_ID_NONE_BYTE)
                store(WideCreature, index, type);
        }
}

static bool loadWideCreatures(const State& data)
{
    VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    const State::const_iterator last = data.upper_bound(key(WideCreature, LastIndex));
    for (State::const_iterator it = data.lower_bound(key(WideCreature, 0)); it != last; ++it) {
        const unsigned index = it->first & LastIndex;
        const int unit = it->second;
        if (unit < CREATURE_ID_NONE_BYTE || !unitAvailable(unit))
            return false;
        if (index == 0) {
            if (win.Type != eVCAccumulateCreature)
                return false;
            win.CreatureType = TCreatureType(unit);
        } else {
            const unsigned site = (index - 1) / GENERATOR_CREATURE_SLOTS;
            const unsigned slot = (index - 1) % GENERATOR_CREATURE_SLOTS;
            if (site >= gpGame->generatorPool.size())
                return false;
            gpGame->generatorPool[site].type[slot] = TCreatureType(unit);
        }
    }
    return true;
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
    if (Rules::active())
        saveWideCreatures();
    unsigned header[HeaderWords] = { Signature, Rules::active() ? RulesVersion : Version, g_state.size() };
    if (header[CountWord] > MaxEntries) {
        report("The script data exceeds the saved game capacity.");
        return false;
    }
    if (out->write(header, sizeof(header)) != sizeof(header))
        return false;
    for (State::const_iterator it = g_state.begin(); it != g_state.end(); ++it) {
        if (out->write(&it->first, 4) != 4 || out->write(&it->second, 4) != 4)
            return false;
    }
    return !Rules::active() || (Rules::writeMark(out) && Store::write(out));
}

static bool validStateValue(Field field, int value)
{
    switch (field) {
    case ForestFire:
        return validFire(value);
    default:
        return true;
    }
}


// The seats are given out after a load, in the window that began it. Until then the rules see the people who
// played when the game was saved. Nobody can answer them yet.
class SavedPeople {
public:
    SavedPeople()
    {
        for (int color = 0; color < kNumPlayers; ++color) {
            m_human[color] = gpGame->player[color].isHuman;
            gpGame->player[color].isHuman = g_wasHuman[color] != 0;
        }
    }
    ~SavedPeople()
    {
        for (int color = 0; color < kNumPlayers; ++color)
            gpGame->player[color].isHuman = m_human[color];
    }

private:
    bool m_human[kNumPlayers];
};

bool loadState(TAbstractFile* in, bool allowModules)
{
    unsigned header[HeaderWords];
    unsigned count = in->read(header, sizeof(header));
    if (network()) {
        if (count == sizeof(header) && header[SignatureWord] == Signature)
            report("The data of the scripts in this saved game is not used in a network game.");
        return true;
    }
    if (Rules::active() && allowModules && (!count || (count == sizeof(header) && header[VersionWord] != RulesVersion))) {
        report("The saved scenario is missing its rule state");
        return false;
    }
    if (!count) {
        clearWeek();
        endSale();
        clearState();
        startMemory();
        return true;
    }
    if (count != sizeof(header) || header[SignatureWord] != Signature ||
        header[VersionWord] != (Rules::active() && allowModules ? RulesVersion : Version) || header[CountWord] > MaxEntries)
        return false;
    State next;
    unsigned previous = 0;
    for (unsigned i = 0; i < header[CountWord]; ++i) {
        unsigned id;
        int value;
        if (in->read(&id, 4) != 4 || in->read(&value, 4) != 4 ||
            id <= previous || !(id >> FieldShift) || (id >> FieldShift) >= LastField || !value)
            return false;
        if (!validStateValue(Field(id >> FieldShift), value))
            return false;
        if ((id >> FieldShift) == Fates && !validFateEntry(id & LastIndex, value))
            return false;
        if ((id >> FieldShift) == CurseItem && !validSealedItem(id & LastIndex, value))
            return false;
        if ((id >> FieldShift) == MachineStockpile) {
            unsigned slot = id & LastIndex;
            if (slot > StockedMachines*kNumHeroes || (slot==StockedMachines*kNumHeroes ? value!=1 : value<1 || value>=1000000))
                return false;
        }
        if ((id >> FieldShift) == ArtifactBans && (id != key(ArtifactBans, 0) || unsigned(value) >= (1u << ExtraBanCount)))
            return false;
        // Each stored site transfer requires at least a move and a site.
        if (id == key(SiteReplay, 0) && unsigned(value) > header[CountWord] / 2)
            return false;
        next[id] = value;
        previous = id;
    }
    if (header[VersionWord] == RulesVersion && (!Rules::readMark(in) || !Store::read(in) || !loadWideCreatures(next)))
        return false;
    if (header[VersionWord] != RulesVersion)
        Store::clear();
    clearWeek();
    endSale();
    resetMemory();
    g_state.swap(next);
    startMemory();
    // As on a new map, the tables of the scenario precede what rules changed
    // in them for good and the additions of the week.
    applyArtifactRules();
    World::restoreCatalog();
    loadArtifactLocks();
    loadGarrisons();
    {
        const SavedPeople people;
        scenarioReady(true);
    }
    loadWeek();
    loadSpecialties();
    return true;
}

// "!#" of the scripts: right after the map is read, before anything on it is drawn.
void readInstructions()
{
    const World::Questions open;
    for (int id = 0; id < kNumHeroes; ++id)
        store(UnsettledExperience, id, 0);
    Occasion rules(onMapRead);
    joinSkills(false);
    rules.before(9400);                // 78 wog, line 539
    rules.finish();
}

// PI and OnAfterErmInstructions: the numbers for skills change once the map is complete.
// Its heroes begin the first day with the movement that the game's own numbers give.
void mapComplete()
{
    joinSkills(true);
}

// The rules on MapPrepared run between these steps. The numbers are the
// places of the steps in the original order of the scripts.
static void beginMap()
{
    Occasion rules(onMapPrepared);
    reportOwnScripts();
    // gem_fixes.erm 386-395 writes the level cap with UN:J1. Training,
    // experience awards and the save header consult this same map field.
    gpGame->sMapHeader.m_maxHeroLevel = levelCap();
    mapComplete();
    startHeroes();
    rules.before(8700);
    restrictSources();
    organizeSkills();
    rules.before(8500);
    // 7 wog, lines 76-143. Option 769 has already put loot on the monsters
    // using the map's original classes. Merchants and chests use the new ones.
    applyArtifactRules();
    // OnAfterErmInstructions. The numbered ERA Scripts follow script 7.
    // 764 prices the machines before 771 can remove a hero's skills.
    rules.before(7700);                  // 771, 773
    plantTrees();
    // First Money and the Tyrant run on OnAfterErmInstructions, the question
    // who sees the map before the Tyrant. The replacements of script 78 run
    // later, on the first day's timer.
    rules.finish();
}

// CalledBeforeTurn1New of WoG (0x4F04F6), after "newday.wav" and before the events of the map.
void firstDay()
{
    gbInNewGameSetup = true;
    beginMap();
    newDay();
    gbInNewGameSetup = false;
    ready(false);
}

void refreshRoute()
{
    if (!plugins())
        return;
    gpAdvManager->ShowRoute(true, true, true);
    gpAdvManager->lastHoverX = -1;
    gpInputManager->ForceMouseMove();
}

// "wog native dialogs.era" (0x10020190, 0x10020200) keeps the best spell of the
// player until the next turn of that player (0x10020360).
//
//     (turn * SightSpan) + rank + 1, for each player and each of the two spells
enum { PlayerViews = 2, SightSpan = 8 };

int worldSight(int player, bool air)
{
    const int seen = read(WorldSight, PlayerViews * player + air);
    return seen / SightSpan == gpGame->get_current_turn() ? seen % SightSpan : 0;
}

void rememberSight(int player, bool air, int level)
{
    if (level + 1 > worldSight(player, air))
        store(WorldSight, PlayerViews * player + air, SightSpan * gpGame->get_current_turn() + level + 1);
}

bool opensDay()
{
    const bool first = s_dayOpens;
    s_dayOpens = false;
    return first;
}

// Before the first turn of a day, when the income of the day is paid already. The
// scripts answer from the one with the highest number down, then by name.
void newDay()
{
    s_dayOpens = true;
    Occasion rules(onDayStarted);
    if (!rules.before(5200))
        return;
    burnTrees();
    if (!rules.before(5100))
        return;
    planBands();
    rules.finish();
}
}
