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
#include "message.h"
#include "army.h"
#include "cmbtmgr.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "era.h"
#include "era_actions.h"
#include "era_conversion.h"
#include "era_hooks.h"
#include "era_ranks.h"
#include "era_store.h"
#include "era_troops.h"
#include "era_changes.h"
#include "era_world_impl.h"
#include "era_editor.h"
#include "era_repairs.h"
#include "era_creatures.h"
#include "era_rules.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <vector>

namespace Era {

static bool g_enabled;
// Ranks count in this battle, if only for the guards of the map.
bool battleRanks() { return g_enabled || Store::get("ranks.shown", Store::ScopeBattle, 0) != 0; }

void configureRanks(bool playing)
{
    Troops::newOccupants();
    g_enabled = playing && setting(World::SettingPersistentRanks);
}

// The numbers of stack experience, era/rules/battle/troop_training.luau,
// for the readers here that have not moved yet.
static const char* const s_points = "ranks.experience";
static const char* const s_standard = "ranks.banner";
static const char* const s_banners = "ranks.banners";

// Heroes, towns, garrisons and mines have veterans. A dwelling or a creature
// bank keeps the numbers of its guards too, but its guards never learn.
static int firstSlot(const armyGroup& group)
{
    const int first = Troops::place(group, 0);
    return first >= 0 && World::holderOf(first >> 3) <= World::HeldByMine ? first : -1;
}

static int generation(int key) { return Troops::occupant(key); }

// The troops of a place, seen with another creature or count.
static Formation formation(int key, int type, int count)
{
    Formation f = {type, count, 0, 0};
    if (key < 0 || !unitAvailable(type) || count <= 0)
        return f;
    f.xp = Troops::get(key, s_points);
    f.standard = Troops::get(key, s_standard);
    f.banners = f.standard ? Troops::get(key, s_banners) : 0;
    return f;
}

// A read never repairs or creates a persistent row. Scratch armies have
// no owner or generation, even when their troops match a hero exactly.
bool snapshotArmy(TroopSlot* slots, const armyGroup& group)
{
    const int first = firstSlot(group);
    const int id = first < 0 ? -1 : World::holderIndex(first >> 3);
    const int holder = first < 0 ? -1 : int(World::holderOf(first >> 3));
    int role = ArmyRoleNone, owner = -1;
    if (holder == World::HeldByMine) {
        role = ArmyRoleMine;
        owner = gpGame->minePool[id].playerOwner;
    } else if (holder == World::HeldByGarrison) {
        role = ArmyRoleGarrison;
        owner = gpGame->garrisonPool[id].playerOwner;
    } else if (holder == World::HeldByTown) {
        role = ArmyRoleTown;
        owner = gpGame->townPool[id].playerOwner;
    } else if (holder == World::HeldByHero) {
        role = ArmyRoleHero;
        owner = gpGame->heroPool[id].playerOwner;
        for (int t = 0; t < gpGame->townPool.size(); ++t)
            if (gpGame->townPool[t].garrisonHero == id) {
                role = ArmyRoleStationed;
                break;
            }
    }
    for (int i = 0; i < 7; ++i) {
        const int unit = group.armies[i], count = group.numTroops[i];
        const int key = first < 0 ? -1 : first + i;
        TroopSlot& view = slots[i];
        view.role = role;
        view.owner = owner;
        view.army = id;
        view.slot = i;
        view.generation = generation(key);
        view.unit = view.level = view.faction = view.banner = -1;
        view.count = view.experience = view.banners = 0;
        view.living = false;
        if (unit < 0 || count <= 0)
            continue;
        if (!unitAvailable(unit))
            return false;
        const TCreatureTypeTraits& type = akCreatureTypeTraits[unit];
        view.unit = unit;
        view.count = count;
        view.living = (type.attributes & creatureAlive) != 0;
        view.level = type.level;
        view.faction = type.townType;
        const Formation f = formation(g_enabled ? key : -1, unit, count);
        view.experience = f.xp;
        view.banner = f.standard - 1;
        view.banners = f.banners;
    }
    return true;
}

static void save(int key, const Formation& f)
{
    static const Store::Share average = {Store::ShareAverage, 0, 75}, first = {Store::ShareFirst, 0, 100},
                              total = {Store::ShareTotal, 4, 100};
    if (key < 0)
        return;
    Store::share(s_points, average);
    Store::share(s_standard, first);
    Store::share(s_banners, total);
    Troops::set(key, s_points, f.xp);
    Troops::set(key, s_standard, f.banners ? f.standard : 0);
    Troops::set(key, s_banners, f.standard ? f.banners : 0);
}

static int slotKey(const armyGroup& group, int slot)
{
    if (!g_enabled || slot < 0 || slot >= 7 || group.numTroops[slot] < 1 || !unitAvailable(group.armies[slot]))
        return -1;
    int first = firstSlot(group);
    return first < 0 ? -1 : first + slot;
}

static bool inRank(const StackProfileResult& p, int rank, int points)
{
    if (rank == 11)
        return points == p.steps[11];
    if (rank == 10)
        return unsigned(points) >= unsigned(p.steps[10]) && points != p.steps[11];
    return unsigned(rank) < 10 && points >= p.steps[rank] && points < p.steps[rank + 1];
}

// Each listener refines the last consistent schedule. A malformed table
// cannot change the cap, corrupt the UI or hide a working earlier result.
static StackProfileResult profile(const Formation& f, int original = -1)
{
    StackProfileResult accepted = {{0}};
    if (!battleRanks() || !unitAvailable(f.type))
        return accepted;
    const StackProfile e = {f.type, akCreatureTypeTraits[f.type].level, original,
                            unitAvailable(original) ? akCreatureTypeTraits[original].level : -1, f.xp};
    Listener listener;
    for (bool more=firstListener(onStackProfile, listener); more; more=nextListener(listener)) {
        StackProfileResult r = accepted;
        if (!emitOne(listener, e, r))
            continue;
        if (!accepted.steps[11] && !memcmp(&r, &accepted, sizeof(r)))
            continue;
        bool valid = !r.steps[0] && r.single <= r.steps[11] && inRank(r, r.rank, f.xp);
        for (int i=1; i<=11; ++i)
            if (r.steps[i]<=r.steps[i-1])
                valid=false;
        if (valid)
            accepted = r;
        else
            rejectRequest(listener, "inconsistent stack rank thresholds");
    }
    return accepted;
}

// FixAllDblHeroes (crexpo.cpp 4300, 0x7258DF) runs before the experience
// options are checked. The records of mobile heroes, taverns and town
// occupants can disagree after a change of owner.
static void repairMobileHero(hero& who, THeroID id)
{
    for (int p = 0; p < kNumPlayers; ++p) {
        playerData& player = gpGame->player[p];
        if (gpGame->playerDead[p] || unsigned(player.numHeroes) > playerData::HERO_SLOT_COUNT)
            continue;
        const bool owned = who.playerOwner != NO_PLAYER;
        const bool ours = owned && player.color == who.playerOwner;
        if (owned) {
            for (int offer = 0; offer < playerData::TAVERN_RECRUIT_COUNT; ++offer)
                if (player.recruits[offer] == id)
                    player.recruits[offer] = eHeroNone;
        }
        bool found = false;
        for (int slot = 0; slot < player.numHeroes; ++slot) {
            if (player.heroes[slot] != id)
                continue;
            if (ours && !found) {
                found = true;
                continue;
            }
            for (int i = slot + 1; i < player.numHeroes; ++i)
                player.heroes[i - 1] = player.heroes[i];
            player.heroes[--player.numHeroes] = eHeroNone;
            --slot;
            if (!owned || ours)
                who.restore_cell();
        }
        if (!ours || found)
            continue;
        // A garrison hero belongs to a town. Keep checking later seats
        // for stale mobile entries and tavern offers for this hero.
        for (int cityIndex = 0; cityIndex < gpGame->townPool.size(); ++cityIndex) {
            const town& city = gpGame->townPool[cityIndex];
            if (city.playerOwner == who.playerOwner && city.garrisonHero == id) {
                found = true;
                break;
            }
        }
        if (found)
            continue;
        if (player.numHeroes < playerData::HERO_SLOT_COUNT) {
            player.heroes[player.numHeroes++] = id;
        } else {
            who.playerOwner = NO_PLAYER;
            who.restore_cell();
            p = -1; // Check the lists again as an unowned hero.
        }
    }
}

static int rosterTeam(int player)
{
    return unsigned(player) < kNumPlayers ? gpGame->GetTeam(player) : -1;
}

void repairHeroLists()
{
    if (!plugins())
        return;
    int i, j;
    for (i = 0; i < kNumHeroes; ++i) {
        const THeroID id = THeroID(i);
        hero& who = gpGame->heroPool[i];
        repairMobileHero(who, id);
        for (j = 0; j < gpGame->townPool.size(); ++j) {
            town& city = gpGame->townPool[j];
            if (city.garrisonHero != id && city.occupyingHero != id)
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner != who.playerOwner &&
                    rosterTeam(city.playerOwner) == rosterTeam(who.playerOwner))
                continue;
            if (who.playerOwner != NO_PLAYER && city.playerOwner == who.playerOwner &&
                    city.get_location() == who.get_location()) {
                if (city.garrisonHero == city.occupyingHero) {
                    city.occupyingHero = eHeroNone;
                    who.restore_cell();
                }
                continue;
            }
            if (city.garrisonHero == id)
                city.garrisonHero = eHeroNone;
            if (city.occupyingHero == id) {
                city.occupyingHero = eHeroNone;
                who.restore_cell();
            }
        }
    }
    for (i = 0; i < kNumPlayers; ++i) {
        playerData& player = gpGame->player[i];
        if (!gpGame->playerDead[i] && player.numHeroes >= 0)
            for (j = player.numHeroes; j < playerData::HERO_SLOT_COUNT; ++j)
                player.heroes[j] = eHeroNone;
    }
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.mapX >= MAP_WIDTH || city.mapY >= MAP_HEIGHT || city.mapZ >= gpGame->GetNumMapLevels())
            continue;
        NewmapCell& tile = *gpGame->get_cell(city.get_location());
        if (tile.type != HERO || unsigned(tile.GetHeroId()) >= kNumHeroes ||
                gpGame->heroPool[tile.GetHeroId()].get_location() == city.get_location())
            continue;
        tile.type = TOWN;
        tile.extraInfo = i;
        tile.is_trigger = true;
        city.occupyingHero = eHeroNone;
    }
}

// For the tools of developers: set or add points, or go to a rank.
bool editTraining(hero* who,int slot,int value,bool ranks,bool assign,bool& changedRank)
{
    changedRank=false;
    if (!g_enabled || !who)
        return false;
    bool changed=false;
    for (int i=0;i<7;++i) {
        const int key=slot<0 || slot==i ? slotKey(who->heroArmy,i) : -1;
        if (key<0)
            continue;
        Formation f=formation(key,who->heroArmy.armies[i],who->heroArmy.numTroops[i]);
        const StackProfileResult p=profile(f);
        if (!p.steps[11])
            continue;
        const int rank=max(0,min(11,value+(assign ? 0 : int(p.rank))));
        const __int64 xp=ranks ? p.steps[rank] : assign ? __int64(value) : __int64(f.xp)+value;
        changedRank=changedRank || (ranks && rank!=p.rank);
        f.xp=int(max(__int64(0),min(xp,__int64(p.steps[11]))));
        save(key,f);
        changed=true;
    }
    return changed;
}

int training(const armyGroup& group, int slot, int& maximum)
{
    maximum = 0;
    int key = slotKey(group, slot);
    if (key < 0)
        return 0;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    maximum = profile(f).steps[11];
    return f.xp;
}

int rankTen(armyGroup& group, int slot)
{
    int key = slotKey(group, slot);
    if (key < 0)
        return 0;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    return profile(f).steps[10];
}

int slotRank(armyGroup& group, int slot)
{
    if (!battleRanks() || unsigned(slot)>=7 || !unitAvailable(group.armies[slot]))
        return -1;
    int key = slotKey(group, slot);
    if (key < 0)
        return 0;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    return max(0, min(10, int(profile(f).rank)));
}

void setTraining(armyGroup& group,int slot,int experience)
{
    int key = slotKey(group,slot);
    if (key < 0)
        return;
    Formation f = formation(key,group.armies[slot],group.numTroops[slot]);
    f.xp = experience;
    save(key,f);
}

// The rank, 0 to 10, of a creature with this experience.
int rankOf(int unit,int experience)
{
    if (!battleRanks() || !unitAvailable(unit))
        return 0;
    Formation f = formation(-1,unit,1);
    f.xp = experience;
    return min(10,int(profile(f).rank));
}

} // namespace Era
