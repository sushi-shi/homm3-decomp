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
#include "inputmgr.h"
#include "soundmgr.h"
#include "message.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spelldefs.h"
#include "textresource.h"
#include "font.h"
#include "widget.h"
#include "window.h"
#include "era.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_commanders.h"
#include "era_hooks.h"
#include "era_conversion.h"
#include "era_difficulty.h"
#include "era_neutral.h"
#include "era_factions.h"
#include "era_ranks.h"
#include "era_store.h"
#include "era_troops.h"
#include "era_rule_combat.h"
#include "era_strikes.h"
#include "era_changes.h"
#include "era_world_impl.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "era_rank_window.h"
#include "era_language.h"
#include "era_window.h"
#include "era_editor.h"
#include "era_repairs.h"
#include "era_talents.h"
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
    loadTalents();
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

static std::string bannerMark(int banners, const font& letters)
{
    if (!banners)
        return "";
    const std::string mark = letters.LetterText(0x19 + min(3, banners - 1));
    return banners == 1 ? mark : "{" + mark + "}";
}

// Exp2String (0x717340) and Exp2String2 (0x71744D) both use CrLimit
// (0x727C70). The two gold swords start at rank ten, before the reserve.
static std::string rankMark(int rank, const font& letters)
{
    enum { Chevrons = 0x13, Sword = 0x18 };
    const std::string sword = letters.LetterText(Sword);
    if (rank >= 10)
        return "{" + sword + sword + "}";
    std::string line;
    if (rank >= 5) {
        line = "{" + sword + "}";
        rank -= 5;
    }
    return rank > 0 ? line + letters.LetterText(Chevrons + rank) : line;
}

// The hero screen, town and garrison counts use the same marks (0x764C2C).
static std::string marks(Formation f, const font& letters)
{
    const StackProfileResult now = profile(f);
    return bannerMark(f.standard ? f.banners : 0, letters)
        + rankMark(now.rank, letters);
}

StackSelection::StackSelection(const armyGroup* group, int slot)
    : m_group(group), m_slot(slot), m_key(-1), m_owner(-1), m_generation(0)
{
    m_before = formation(-1, eCreatureNone, 0);
    if (!group || unsigned(slot) >= 7 || !plugins())
        return;
    TroopSlot army[7];
    if (!snapshotArmy(army, *group)) {
        m_generation = -1;
        return;
    }
    const int first = firstSlot(*group);
    m_key = first < 0 ? -1 : first + slot;
    const TroopSlot& offer = army[slot];
    m_owner = offer.owner;
    m_generation = offer.generation;
    const Formation before = {group->armies[slot], group->numTroops[slot], offer.experience,
                              offer.banner + 1, offer.banners};
    m_before = before;
}

// Re-read even an empty destination after the modal loop. A hero can
// change hands or a stack be replaced with identical troops meanwhile.
bool StackSelection::current(const armyGroup* group, int slot, bool sameTraining) const
{
    if (!plugins())
        return true;
    if (!group || group != m_group || slot != m_slot || unsigned(slot) >= 7 || m_generation < 0 ||
        (m_key >= 0 && firstSlot(*group) != m_key - slot))
        return false;
    const StackSelection live(group, slot);
    if (m_key != live.m_key || m_owner != live.m_owner || m_generation != live.m_generation ||
        m_before.type != live.m_before.type || m_before.count != live.m_before.count)
        return false;
    return !sameTraining || (m_before.xp == live.m_before.xp && m_before.standard == live.m_before.standard &&
                             m_before.banners == live.m_before.banners);
}

SplitHint::SplitHint(const armyGroup& source, int from, const armyGroup& target, int to)
    : m_left(&source, from), m_right(&target, to), m_from(Troops::look(source, from)), m_to(Troops::look(target, to))
{
}

bool SplitHint::confirm(armyGroup& source, int from, armyGroup& target, int to, int right) const
{
    if (!plugins())
        return true;
    return m_left.current(&source, from) && m_right.current(&target, to) &&
           Troops::transfer(source, from, target, to, right);
}

bool SplitHint::project(int left, int right, Formation after[2]) const
{
    Troops::Load loads[2];
    if (!Troops::split(m_from, m_to, left, right, m_left.m_before.type, false, loads))
        return false;
    for (int i=0; i<2; ++i) {
        const Formation f = {loads[i].unit, loads[i].count, Troops::valueOf(loads[i], s_points),
                             Troops::valueOf(loads[i], s_standard), Troops::valueOf(loads[i], s_banners)};
        after[i] = f;
    }
    return (m_left.m_key>=0 || !after[0].banners) && (m_right.m_key>=0 || !after[1].banners);
}

void SplitHint::preview(int left, int right, int& leftXP, int& rightXP) const
{
    Formation after[2];
    const bool allowed = project(left, right, after);
    leftXP = allowed ? after[0].xp : m_left.m_before.xp;
    rightXP = allowed ? after[1].xp : m_right.m_before.xp;
}

void SplitHint::show(heroWindow& window, int label, int left, int right) const
{
    if (!plugins())
        return;
    Formation after[2];
    if (!project(left, right, after)) {
        window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, label, int(""));
        return;
    }
    const int first = rankOf(m_left.m_before.type, after[0].xp);
    const int second = rankOf(m_left.m_before.type, after[1].xp);
    font* letters = ResourceManager::GetFont("smalfont.fnt");
    if (!letters)
        return;
    const std::string text = bannerMark(after[0].banners, *letters) + rankMark(first, *letters)
        + "  <=>  " + rankMark(second, *letters) + bannerMark(after[1].banners, *letters);
    ResourceManager::Dispose(letters);
    window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, label, int(text.c_str()));
}

static void markCount(heroWindow& window,int label,const Formation* f,char* text)
{
    enum { LineHeight = 16, OneLine = 24 };
    widget* at=window.GetWidget(label);
    font* letters=at ? ResourceManager::GetFont("Verd10B.fnt") : NULL;
    if (!letters)
        return;
    // Exp2String (crexpo.cpp:53) ends even a rank-zero line with LF.
    // ShowNumberMid raises the label by 16, but Verd10B has 17 rows.
    // The following line therefore sits one pixel below an unmarked
    // single-line count, for every stack size.
    const std::string line=f ? marks(*f,*letters)+"\n" : "";
    ResourceManager::Dispose(letters);
    const bool tall=at->height>OneLine;
    if (tall==line.empty()) {
        at->y+=tall ? LineHeight : -LineHeight;
        at->height+=tall ? -LineHeight : LineHeight;
    }
    if (!line.empty())
        strcpy(text,(line+text).c_str());
}

void showCount(heroWindow& window,int label,const armyGroup& group,int slot,char* text)
{
    if (!g_enabled)
        return;
    const int key=slotKey(group,slot);
    if (key<0) {
        markCount(window,label,NULL,text);
        return;
    }
    const Formation f=formation(key,group.armies[slot],group.numTroops[slot]);
    markCount(window,label,&f,text);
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

// A hero may take one banner, or recover all copies before a voluntary
// dismissal. Check the actual holes as well as the saved backpack count.
static bool stowBanners(const armyGroup& group, int slot, bool all)
{
    const int key = slotKey(group, slot);
    if (key < 0)
        return all;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    if (!f.standard)
        return all;
    const int leader = Troops::heroOf(key);
    if (leader < 0)
        return false;
    hero* who = gpGame->GetHero(THeroID(leader));
    const int count = all ? f.banners : 1;
    if (!who || &who->heroArmy != &group || !canReceiveArtifact(who, eArtifactWarlordsBanner, true) ||
        count > HERO_BACKPACK_CAPACITY - who->get_number_in_backpack(true))
        return false;
    int space = 0;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type == eArtifactNone)
            ++space;
    if (count > space)
        return false;
    // Inserting in a free slot raises no dialogs or callbacks.
    for (int n = 0; n < count; ++n)
        who->add_to_backpack(type_artifact(eArtifactWarlordsBanner), -1);
    f.banners -= count;
    if (!f.banners)
        f.standard = 0;
    save(key, f);
    return true;
}

bool releaseBanners(const armyGroup& group, int slot)
{
    return stowBanners(group, slot, true);
}

bool releaseBanners(hero* who, int slot)
{
    return who && releaseBanners(who->heroArmy, slot);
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

// What the window with the details of a stack shows.
static bool subjectOf(const RankSubject& subject, Formation& f)
{
    if (!g_enabled && !(subject.fighter && battleRanks()))
        return false;
    if (subject.fighter) {
        // era/rules/battle/stack_ranks.luau keeps these for each stack.
        const int stack = stackHandle(subject.fighter);
        f = formation(-1, rankCreature(*subject.fighter), 1);
        f.count = subject.fighter->numTroops;
        f.xp = stack > 0 ? Store::get("ranks.points", Store::ScopeStack, stack) : 0;
        f.standard = stack > 0 ? Store::get("ranks.banner", Store::ScopeStack, stack) : 0;
        f.banners = f.standard > 0;
    } else if (subject.group) {
        if (unsigned(subject.slot) >= 7)
            return false;
        f = formation(slotKey(*subject.group, subject.slot), subject.group->armies[subject.slot],
                      subject.group->numTroops[subject.slot]);
    } else
        f = formation(-1, subject.unit, 1);
    return unitAvailable(f.type);
}

static void fillSheet(Formation f, RankSheet& s)
{
    f.count = max(f.count, 1);
    // Legacy tavern shares can fill all 32 bits.
    s.points = unsigned(f.xp);
    const StackProfileResult now = profile(f);
    s.unit = s.rankUnit = f.type;
    s.count = f.count;
    s.rank = min(int(now.rank), int(RankSheet::Ranks) - 1);
    s.tenth = now.steps[10];
    s.reserve = now.steps[11] - s.tenth;
    s.single = now.single;
    s.share = now.share;
    s.banner = f.standard - 1;
    s.banners = f.standard ? f.banners : 0;
    s.bearer = -1;
    for (int i = 0; i <= RankSheet::Ranks; ++i)
        s.steps[i] = now.steps[i];
}

bool rankSheet(const RankSubject& subject, RankSheet& s)
{
    Formation f;
    if (!subjectOf(subject, f))
        return false;
    fillSheet(f, s);
    if (subject.fighter)
        s.unit = subject.fighter->armyType;
    else if (subject.group) {
        s.bearer = Troops::heroOf(firstSlot(*subject.group));
    }
    return true;
}

bool upgradedSheet(const RankSheet& sheet, int unit, RankSheet& s)
{
    if (!unitAvailable(unit))
        return false;
    // An upgrade costs a quarter of the experience, see save().
    Formation f = {unit, sheet.count, int(sheet.points * __int64(75) / 100), sheet.banner + 1, sheet.banners};
    fillSheet(f, s);
    s.bearer = sheet.bearer;
    return true;
}

void changeBanner(const RankSubject& subject, int kind)
{
    const int key = subject.group ? slotKey(*subject.group, subject.slot) : -1;
    if (key >= 0 && Troops::get(key, s_standard) && unsigned(kind) < 9)
        Troops::set(key, s_standard, kind + 1);
}

void showMarks(heroWindow& window, int label, const RankSubject& subject)
{
    Formation f;
    if (!window.GetWidget(label) || !subjectOf(subject, f))
        return;
    char text[256];
    sprintf(text, "%d", f.count);
    markCount(window, label, &f, text);
    window.BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, label, reinterpret_cast<int>(text));
}

bool takeBanner(hero* who, int slot)
{
    return who && stowBanners(who->heroArmy, slot, false);
}

bool returnBanner(const RankSubject& subject, bool upgraded)
{
    // Only the hero's own army has a slot in the hero part of the ledger.
    const int key = !upgraded && !subject.fighter && subject.group ? slotKey(*subject.group, subject.slot) : -1;
    if (Troops::heroOf(key) < 0) {
        NormalDialog(rankText(454).c_str(), NORMAL_DIALOG_DEFAULT);
        return false;
    }
    const StackSelection before(subject.group, subject.slot);
    hero* who = gpGame->GetHero(THeroID(Troops::heroOf(key)));
    Inventory inventory;
    snapshotInventory(inventory, *who);
    NormalDialog(dialogText(102, "Pass this Artifact to the Hero?"), NORMAL_DIALOG_YESNO, -1, -1, RES_ARTIFACT,
                 eArtifactWarlordsBanner, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return false;
    return before.current(subject.group, subject.slot) && matchesInventory(inventory, *who) &&
           takeBanner(who, subject.slot);
}

} // namespace Era
