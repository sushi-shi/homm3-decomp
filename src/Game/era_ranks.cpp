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
#include "era_commanders.h"
#include "era_conversion.h"
#include "era_difficulty.h"
#include "era_neutral.h"
#include "era_factions.h"
#include "era_charter.h"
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

struct Training {
    army* stack;
    int key, rank, generation;
    Formation f;
    // The values that the stack came with. Its gains are worked out from them.
    bool based;
    StackStats base;
    StackStats applied;
};
// Seven stacks of an army, its henchman, then ranks given to guards, which have
// them even when creatures gain no experience.
enum { HENCHMAN = 7, GUARDS = 8 };


// A blow can hit several stacks. Its counterattacks have a different
// source even though all are part of the same order.
struct Blow {
    int side, index, generation, place;
    __int64 points;
};
struct Loss {
    int generation, type, survivors;
};
struct StackMerit {
    int key, generation, type, earned, initial, survivors;
};

// All borrowed forms, temporary guards and pending awards have the same
// lifetime. A nested battle gets a fresh frame, then restores its parent.
struct TrainingFrame {
    TrainingFrame* parent;
    bool watched, temporary;
    hero* owners[2];
    BattleOrigin origins[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES+1];
    Training rows[2][GUARDS+combatManager::MAX_COMBAT_ARMIES];
    StackMerit merits[2][7];
    Blow blows[2];
    Loss losses[2][combatManager::MAX_COMBAT_ARMIES+1];
};
static TrainingFrame s_idle;
static TrainingFrame* s_frame = &s_idle;

BattleOrigin* battleOrigin(const army& stack)
{
    if (!plugins() || !gpCombatManager || unsigned(stack.group)>=combatManager::NUM_SIDES ||
        unsigned(stack.index)>combatManager::MAX_COMBAT_ARMIES ||
        &gpCombatManager->Armies[stack.group][stack.index]!=&stack || stack.armyType==eCreatureNone)
        return NULL;
    return &s_frame->origins[stack.group][stack.index];
}

static bool g_enabled, g_guardRules;
// Script 21 turns on option 900 only for this fight. Its ranked stacks
// have no map record and the hero's experience does not train the army.
bool battleRanks() { return g_enabled || s_frame->temporary; }

// Where the troops of a side learn in battle. Only a person's do.
enum LessonSource { NoLessons, HeroLessons, ActionLessons };
static LessonSource battleLessons(bool human)
{
    if (!g_enabled || !human)
        return NoLessons;
    return setting(World::SettingTrainActions) ? ActionLessons : setting(World::SettingTrainHero) ? HeroLessons : NoLessons;
}

static bool dailyLessons(int owner)
{
    return g_enabled && unsigned(owner) < kNumPlayers && !gpGame->IsHuman(owner) && setting(World::SettingTrainDaily);
}

static TSpreadsheetResource* g_sheet;
void configureRanks(bool playing)
{
    resetRanks();
    delete g_sheet;
    Troops::newOccupants();
    g_enabled = playing && setting(World::SettingPersistentRanks);
    g_guardRules = playing && setting(World::SettingTemporaryRanks);
    g_sheet = g_enabled || g_guardRules ? ResourceManager::ExpansionSheet("crexpbon.txt") : NULL;
    loadTalents(g_sheet, playing && setting(World::SettingBasicRanks));
}

// The numbers of the stack experience library, era/rules/battle/ranks.luau,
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

void trainingRates(TrainingPolicy& rates)
{
    TrainingRates e = {gpGame->sSetup.difficulty};
    TrainingRatesResult r = {{0}};
    emit(e, r);
    rates = r.rates;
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

// Editor, trainer, ordinary hero experience, AI awards and script grants
// use the same validated profile as the rank window and battlefield.
static bool train(Formation& f, StackTraining& e, bool* changed=NULL)
{
    e.profile = profile(f);
    e.experience = f.xp;
    e.unit = f.type;
    e.count = max(0, f.count);
    e.banner = f.standard - 1;
    if (!e.profile.steps[11])
        return false;
    bool accepted = false;
    StackTrainingResult result = {f.xp};
    Listener listener;
    for (bool more=firstListener(onStackTraining, listener); more; more=nextListener(listener)) {
        StackTrainingResult r = result;
        if (!emitOne(listener, e, r))
            continue;
        // A temporary copy may include unsigned legacy points above the
        // recipient's reserve. No permanent grant can create such a value.
        const unsigned cap = e.mode == TrainShare ? unsigned(e.value) : unsigned(e.profile.steps[11]);
        if (e.mode == TrainGuard && r.experience == f.xp && !inRank(e.profile, e.value, r.experience))
            continue;
        if ((r.experience != f.xp && unsigned(r.experience) > cap) ||
            (e.mode == TrainGuard && !inRank(e.profile, e.value, r.experience)) ||
            (e.mode == TrainSettle && (unsigned(r.experience) < (cap < unsigned(f.xp) ? cap : unsigned(f.xp)) ||
             (__int64)unsigned(r.experience) - unsigned(f.xp) > e.value))) {
            rejectRequest(listener, "invalid stack training award");
            continue;
        }
        accepted = true;
        result = r;
    }
    if (e.mode == TrainSettle && result.experience == f.xp)
        return false;
    if (accepted) {
        f.xp = result.experience;
        if (changed && result.changedRank)
            *changed = true;
    }
    return accepted;
}

static bool train(Formation& f, int mode, int value, bool* changed=NULL)
{
    StackTraining e = {mode};
    e.value = value;
    return train(f, e, changed);
}

static void fightValues(BattleExperience& e)
{
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
        e.fight[i] = akCreatureTypeTraits[i].baseFightValue;
}

static BattleExperienceResult award(Formation& f, int troops, __int64 defeated, bool human,
                                    int original = -1, bool garrison = false)
{
    BattleExperienceResult result = {0};
    if (troops<=0 || defeated<=0 || s_frame->temporary)
        return result;
    const StackProfileResult p = profile(f, original);
    if (!p.steps[11] || unsigned(f.xp)>=unsigned(p.steps[11]))
        return result;
    // Keep the entire remainder even when a blow's value is too large
    // to send through an integer event field.
    const __int64 each = defeated / troops;
    const int shares = each > INT_MAX ? INT_MAX : int(each);
    BattleExperience e = {f.type, akCreatureTypeTraits[f.type].level, troops, int(defeated % troops),
                          human, garrison, f.xp, f.standard - 1, shares, BattleCreditAward, -1};
    trainingRates(e.rates);
    fightValues(e);
    e.profile = p;
    result.experience = f.xp;
    result.rank = p.rank;
    Listener listener;
    for (bool more=firstListener(onBattleExperience, listener); more; more=nextListener(listener)) {
        BattleExperienceResult r = result;
        if (!emitOne(listener, e, r))
            continue;
        if (r.experience < f.xp || r.experience > p.steps[11] || !inRank(p, r.rank, r.experience) ||
            bool(r.promoted) != (min(10, int(r.rank)) > min(10, int(p.rank)))) {
            rejectRequest(listener, "invalid stack experience award");
            continue;
        }
        result = r;
    }
    f.xp = result.experience;
    return result;
}

FieldTraining::FieldTraining(hero* left, hero* right, town* city, bool human)
    : m_frame(NULL), m_city(city)
{
    if (!plugins())
        return;
    m_frame = new TrainingFrame;
    memset(m_frame, 0, sizeof(*m_frame));
    m_frame->parent = s_frame;
    m_frame->watched = battleLessons(human) == ActionLessons;
    m_frame->owners[0] = left;
    m_frame->owners[1] = right;
    s_frame = m_frame;
    prepared();
}

// Capture the original army owners. DoCombat refreshes their eligible
// slots after paid preparations and before substituting any combat losses.
void FieldTraining::prepared()
{
    if (!m_frame || !g_enabled || !m_frame->watched)
        return;
    memset(m_frame->merits, 0, sizeof(m_frame->merits));
    for (int side=0; side<2; ++side) {
        const armyGroup* group = m_frame->owners[side] ? &m_frame->owners[side]->heroArmy :
                                  side && m_city ? &m_city->defenders() : NULL;
        for (int i=0; group && i<7; ++i) {
            StackMerit& seat = m_frame->merits[side][i];
            seat.key = slotKey(*group, i);
            if (seat.key < 0)
                continue;
            seat.generation = generation(seat.key);
            seat.type = group->armies[i];
        }
    }
}

// The rematch restored the paid armies and their saved experience.
void FieldTraining::retry()
{
    if (!m_frame)
        return;
    resetRanks();
    for (int side=0; side<2; ++side)
        for (int i=0; i<=combatManager::MAX_COMBAT_ARMIES; ++i) {
            BattleOrigin& origin = m_frame->origins[side][i];
            origin.type = origin.slot = -1;
        }
    prepared();
}

FieldTraining::~FieldTraining()
{
    if (m_frame) {
        s_frame = m_frame->parent;
        delete m_frame;
    }
}

static bool matchesMerit(const StackMerit& seat, int key, int type)
{
    return key>=0 && seat.key==key && seat.generation==generation(key) && seat.type==type;
}

// A fallen stack returns its standards before necromancy can reuse the
// empty slot. The rematch snapshot includes both the hero and the army.
static void fallenStack(armyGroup& group, int slot, int first)
{
    if (first < 0)
        return;
    const int leader = Troops::heroOf(first), banners = Troops::valueOf(Troops::former(first+slot), s_banners);
    Troops::leave(group, slot);
    if (leader >= 0 && banners) {
        hero* who = gpGame->GetHero(THeroID(leader));
        for (int n=0; n<banners; ++n)
            if (!who->GiveArtifact(type_artifact(eArtifactWarlordsBanner), false, false))
                break;
    }
}

// Both map armies now contain only permanent survivors. Freeze their
// counts before raised troops, purchases or recovery enlarge the stacks.
// The battle award itself still waits for the accepted outcome.
void recordVeterans(const combatManager& battle)
{
    Troops::comeHome(battle);
    if (!g_enabled)
        return;
    for (int side=0; side<2; ++side) {
        armyGroup& group = *battle.ArmyGroups[side];
        const int first = firstSlot(group);
        if (first < 0)
            continue;
        for (int i=0; i<7; ++i) {
            const int count = group.numTroops[i], type = group.armies[i];
            if (count < 1) {
                fallenStack(group, i, first);
                continue;
            }
            if (!unitAvailable(type))
                continue;
            const int key = first+i;
            const Formation f = formation(key, type, count);
            StackMerit& seat = s_frame->merits[side][i];
            if (seat.earned && matchesMerit(seat, key, type)) {
                seat.initial = f.xp;
                seat.survivors = count;
            }
        }
    }
}

// Commit earned experience once for each surviving original stack.
// A later occupant of an old slot has no claim on the award.
void FieldTraining::finish(bool retain, int winner)
{
    if (!m_frame)
        return;
    if (m_frame->temporary)
        resetRanks();
    if (!g_enabled || !m_frame->watched)
        return;
    m_frame->watched = false;
    for (int side=0; side<2; ++side) {
        hero* who = m_frame->owners[side];
        armyGroup* group = NULL;
        if (who) {
            if (retain || (winner>=0 ? side==winner : who->playerOwner>=0))
                group = &who->heroArmy;
        } else if (side && m_city && (winner>=0 ? side==winner :
                   m_frame->owners[0] && m_frame->owners[0]->playerOwner<0)) {
            group = &m_city->defenders();
        }
        for (int i=0; i<7; ++i) {
            const StackMerit& seat = m_frame->merits[side][i];
            if (!seat.earned || !seat.survivors)
                continue;
            // A mine or pass can defend itself without a leading hero.
            // Resolve the original map record again after combat.
            armyGroup* survivors = group;
            if (!survivors && !who && side==winner && seat.key>=0 && Troops::heroOf(seat.key)<0)
                survivors = World::findArmy(seat.key>>3);
            if (!survivors)
                continue;
            const int key = slotKey(*survivors, i);
            if (matchesMerit(seat, key, survivors->armies[i])) {
                Formation f = formation(key, survivors->armies[i], survivors->numTroops[i]);
                StackTraining e = {TrainSettle};
                e.value = seat.earned;
                e.initial = seat.initial;
                e.survivors = seat.survivors;
                if (train(f, e))
                    save(key, f);
            }
        }
    }
}

// Only an original participant can claim the hero's battle award.
// Checking levels after a loss still retires empty slots at zero gain.
void heroTraining(hero* who, int gain)
{
    if (!g_enabled || !who || (s_frame->owners[0]!=who && s_frame->owners[1]!=who) ||
        gain<0 || unsigned(who->playerOwner)>=kNumPlayers)
        return;
    StackTraining e = {TrainHero};
    e.human = who->belongs_to_human();
    const LessonSource source = battleLessons(e.human != 0);
    if (source == NoLessons)
        return;
    armyGroup& group = who->heroArmy;
    e.value = gain;
    if (source == HeroLessons)
        trainingRates(e.rates);
    for (int i = 0; i < 7; ++i) {
        int key = slotKey(group, i);
        if (key < 0) {
            fallenStack(group, i, firstSlot(group));
            continue;
        }
        // The training policy still applies after measurement closes.
        // A later hero award cannot pay the same battle to the troops again.
        Formation f = formation(key, group.armies[i], group.numTroops[i]);
        if (source == ActionLessons || train(f, e))
            save(key, f);
    }
}

// A map level limit caps the hero and Commander together. Troops train
// from the full battle award even when their hero has reached the limit.
void creditExperience(hero* who, int award, int credited)
{
    heroTraining(who, award);
    commanderEarns(who, credited);
}

int settleExperience(hero* who)
{
    limitExperience(*who);
    heroTraining(who, 0);
    return commanderLevels(who);
}

// Include tavern candidates in the baseline so a mid-turn hire cannot
// bring old experience into the current training budget.
void rememberTraining(int owner)
{
    if (!dailyLessons(owner))
        return;
    for (int i = 0; i < kNumHeroes; ++i)
        store(TrainingBaseline, i, gpGame->GetHero(THeroID(i))->experience);
}

// Only occupied slots can earn the computer's daily award.
static void drill(armyGroup& group, int value)
{
    const int first = firstSlot(group);
    for (int i = 0; first >= 0 && i < 7; ++i) {
        const int key = slotKey(group, i);
        if (key < 0) {
            Troops::leave(group, i);
            continue;
        }
        Formation f = formation(key, group.armies[i], group.numTroops[i]);
        if (train(f, TrainDrill, value))
            save(key, f);
    }
}

// Resolve the awarded budgets against the same heroes and unoccupied
// town garrisons that still belong to the outgoing player.
void finishTraining(int owner)
{
    if (!dailyLessons(owner))
        return;
    TrainingBudget e = {owner, gpGame->IsHuman(owner) != 0};
    trainingRates(e.rates);
    int i;
    for (i=0; i<kNumHeroes; ++i) {
        const hero* who = gpGame->GetHero(THeroID(i));
        e.owned[i] = who->playerOwner==owner;
        e.baseline[i] = read(TrainingBaseline, i);
        e.current[i] = who->experience;
    }
    TrainingBudgetResult accepted = {{0}};
    Listener listener;
    for (bool more=firstListener(onTrainingBudget,listener); more; more=nextListener(listener)) {
        TrainingBudgetResult r = accepted;
        if (!emitOne(listener, e, r))
            continue;
        for (i=0; i<kNumHeroes; ++i)
            if (!e.owned[i] && r.army[i])
                break;
        if (i==kNumHeroes)
            accepted = r;
        else
            rejectRequest(listener, "army training belongs to another player");
    }
    for (i=0; i<kNumHeroes; ++i) {
        if (!e.owned[i])
            continue;
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner!=owner || who->experience!=e.current[i])
            continue;
        store(TrainingBaseline, i, e.current[i]);
        if (accepted.army[i])
            drill(who->heroArmy, accepted.army[i]);
    }
    if (accepted.garrison)
        for (i=0; i<gpGame->townPool.size(); ++i) {
            town& city = gpGame->townPool[i];
            if (city.playerOwner==owner && city.garrisonHero<0)
                drill(city.defenders(), accepted.garrison);
        }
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

// DaylyAIExperience (crexpo.cpp 4543): the troops of a computer player gain when the
// next player begins. What their heroes learn with the movement that is left at the end
// of the turn counts too. A saved game holds whose turn it was (CrExpoSet::Save).
void passTraining(int player)
{
    repairHeroLists();
    const int last = read(TrainedPlayer, 0) - 1;
    if (last >= 0)
        finishTraining(last);
    rememberTraining(player);
    store(TrainedPlayer, 0, player + 1);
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

void changeTraining(armyGroup& group, int slot, int value, TrainingMode mode)
{
    const int key = slotKey(group, slot);
    if (key < 0)
        return;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    const int change = mode == SetPoints ? TrainSet : mode == AddPoints ? TrainAdd :
                       mode == SetRanks ? TrainRank : TrainShift;
    if (train(f, change, value))
        save(key, f);
}


bool editTraining(hero* who,int slot,int value,bool ranks,bool assign,bool& changedRank)
{
    changedRank=false;
    if (!g_enabled || !who)
        return false;
    bool changed=false;
    for (int i=0;i<7;++i) {
        if (slot>=0 && slot!=i)
            continue;
        int key=slotKey(who->heroArmy,i);
        if (key<0)
            continue;
        Formation f=formation(key,who->heroArmy.armies[i],who->heroArmy.numTroops[i]);
        const int change = ranks ? (assign ? TrainRank : TrainOffset) : (assign ? TrainSet : TrainAdd);
        if (!train(f, change, value, &changedRank))
            continue;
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

static Training* active(const army& stack)
{
    if (!gpCombatManager || unsigned(stack.group)>=2)
        return NULL;
    const int generation = stackGeneration(stack);
    for (int i=0; i<GUARDS+combatManager::MAX_COMBAT_ARMIES; ++i) {
        Training& t = s_frame->rows[stack.group][i];
        if (t.stack==&stack && t.generation==generation && (i<7 || t.f.type==rankCreature(stack)))
            return &t;
    }
    return NULL;
}

static unsigned ability(char code)
{
    switch (code) {
    case 'F': return creatureFlyingArmy;
    case 'S': return creatureShootingArmy;
    case 'B': return creatureHasExtendedAttack;
    case 'L': return creatureAlive;
    case '1': return creatureKing1;
    case '2': return creatureKing2;
    case '3': return creatureKing3;
    case 'P': return creatureImmuneToMindSpells;
    case 'E': return creatureNoMeleePenalty;
    case 'I': return creatureImmuneToFireSpells;
    case 'D': return creatureTwoAttacks;
    case 'R': return creatureFreeAttack;
    case 'M': return creatureNoMorale;
    case 'U': return creatureUndead;
    case 'A': return creatureMultiHeaded;
    case 'G': return creatureDragon;
    }
    return 0;
}

static bool fitsStat(int current, int prior, int gain, bool health = false)
{
    const __int64 delta = (__int64)gain - prior;
    const __int64 result = current + delta;
    return delta >= INT_MIN && delta <= INT_MAX && result >= INT_MIN && result <= INT_MAX &&
           (!health || current <= 0 || result > 0);
}

static bool fitsStack(const army& stack, const StackStats& old, const StackStats& b)
{
    const TCreatureTypeTraits& c = stack.sMonInfo;
    return fitsStat(c.hitPoints, old.hp, b.hp, true) &&
           fitsStat(stack.origHitPoints, old.hp, b.hp, true) &&
           fitsStat(c.speed, old.speed, b.speed) && fitsStat(stack.origSpeed, old.speed, b.speed) &&
           fitsStat(c.attackSkill, old.attack, b.attack) && fitsStat(c.defenseSkill, old.defense, b.defense) &&
           fitsStat(c.damageLowBound, old.low, b.low) && fitsStat(c.damageHighBound, old.high, b.high) &&
           fitsStat(c.numShots, old.shots, b.shots) && fitsStat(c.m_numSpells, old.spells, b.spells) &&
           fitsStat(stack.retaliationCount, old.responses, b.responses);
}

// A rank may grant or remove a flag from an actual ability row. A script
// cannot assign arbitrary combat flags or overwrite unrelated live stats.
static StackStats bonuses(const Training& t, int rank, unsigned& attributes, int previous, bool plain)
{
    StackBonuses e = {t.f.type, min(10, rank), previous, akCreatureTypeTraits[t.f.type].level,
                      t.f.standard - 1, g_sheet != NULL, meleeOnly(t.f.type), archRepairs(),
                      plain, t.stack->origPos};
    e.base = t.base;
    if (e.sheet)
        snapshotTalents(e.rows, talents(t.f.type, t.stack));
    StackBonusesResult accepted = {{0}};
    bool found = false;
    Listener listener;
    for (bool more = firstListener(onStackBonuses, listener); more; more = nextListener(listener)) {
        StackBonusesResult r = accepted;
        if (!emitOne(listener, e, r))
            continue;
        bool valid = fitsStack(*t.stack, t.applied, r.gain);
        for (int i = 0; i < TALENTS; ++i)
            if (r.traits[i] && e.rows[i].kind != 'f')
                valid = false;
        if (!valid) {
            rejectRequest(listener, "invalid stack bonus or ability row");
            continue;
        }
        accepted = r;
        found = true;
    }
    if (!found)
        return t.applied;
    for (int row = 0; row < TALENTS; ++row) {
        const unsigned flag = ability(char(e.rows[row].detail));
        if (accepted.traits[row] > 0)
            attributes |= flag;
        else if (accepted.traits[row] < 0)
            attributes &= ~flag;
    }
    return accepted.gain;
}

static StackStats baseValues(const army& stack)
{
    const TCreatureTypeTraits& c = stack.sMonInfo;
    const StackStats base = {stack.origHitPoints, c.speed, c.attackSkill, c.defenseSkill, c.damageLowBound,
                            c.damageHighBound, c.numShots, c.m_numSpells, stack.retaliationCount};
    return base;
}

// Apply the difference to live values. Spent shots, spells, responses
// and modifiers from other sources belong to the current battle.
static void applyRank(Training& t, int rank, bool plain=false)
{
    rank = max(0, min(10, rank));
    if (t.based && t.rank == rank)
        return;
    army& stack = *t.stack;
    TCreatureTypeTraits& c = stack.sMonInfo;
    const int previous = t.based ? t.rank : -1;
    if (!t.based) {
        t.base = baseValues(stack);
        t.based = true;
    }
    unsigned attributes = c.attributes;
    StackStats b = bonuses(t, rank, attributes, previous, plain);
    const StackStats& old = t.applied;
    c.hitPoints += b.hp - old.hp;
    stack.origHitPoints += b.hp - old.hp;
    c.speed += b.speed - old.speed;
    stack.origSpeed += b.speed - old.speed;
    c.attackSkill += b.attack - old.attack;
    c.defenseSkill += b.defense - old.defense;
    c.damageLowBound += b.low - old.low;
    c.damageHighBound += b.high - old.high;
    c.numShots += b.shots - old.shots;
    c.m_numSpells += b.spells - old.spells;
    stack.retaliationCount += b.responses - old.responses;
    c.attributes = attributes;
    t.applied = b;
    t.rank = rank;
}

static void earnedSpells(army& stack, int before, int now)
{
    if (now > before && g_sheet && gpCombatManager && plugins())
        applyLines(*gpCombatManager, stack, before);
}

static void learnRank(Training& t, int rank)
{
    const int before = t.rank;
    applyRank(t, rank);
    earnedSpells(*t.stack, before, t.rank);
}

// The rank for the lines of the experience table, from 0 to 10, or -1 when
// nobody gains experience. New stacks and those without a history have 0.
int talentRank(const army& stack)
{
    const Training* t = active(stack);
    if (t)
        return max(0, min(10, t->rank));
    return battleRanks() ? 0 : -1;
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

// The kind of the Warlord's Banner that a stack bears, from 0 to 8, or -1.
int bannerKind(const army& stack)
{
    const Training* t = active(stack);
    return t ? t->f.standard - 1 : -1;
}

int currentRank(const army& stack)
{
    Training* t = active(stack);
    return t ? t->rank : 0;
}

// The new form starts with its own base stats. Reapply the original
// formation's training once, then use these values for later rank gains.
void bareRank(army& stack)
{
    Training* t = active(stack);
    if (!t)
        return;
    memset(&t->applied, 0, sizeof(t->applied));
    t->based = false;
    applyRank(*t,t->rank);
}

int extraCounters(const army& stack)
{
    Training* t = active(stack);
    return t ? t->applied.responses : 0;
}

void resetRanks()
{
    s_frame->temporary = false;
    memset(s_frame->rows, 0, sizeof(s_frame->rows));
    memset(s_frame->blows, 0, sizeof(s_frame->blows));
    memset(s_frame->losses, 0, sizeof(s_frame->losses));
}

// The same eligibility query serves temporary training before deployment
// and guard bonuses when the battlefield is ready. Both use the live owner.
static GuardTrainingResult guardTraining(const combatManager& battle, const NewmapCell& cell)
{
    GuardTraining e = {battle.combatTown ? TOWN : cell.type, cell.objectIndex, battle.IsHuman[0] != 0};
    challenge(e.options);
    e.owned = battle.iPlayer[1] >= 0;
    e.townOwned = battle.combatTown && battle.combatTown->playerOwner >= 0;
    GuardTrainingResult r = {0};
    emit(e, r);
    return r;
}

bool guardEncounter(const combatManager& battle, const NewmapCell& cell)
{
    return guardTraining(battle, cell).neutral != 0;
}

// OnBeforeBattleUniversal, WoG 21:219 and Difficulty Mod 21:229.
void startBattleRanks(const combatManager& battle, const type_point& p)
{
    resetRanks();
    if (g_enabled || !g_guardRules || unsigned(p.x) >= MAP_WIDTH || unsigned(p.y) >= MAP_HEIGHT ||
        unsigned(p.z) >= gpGame->GetNumMapLevels())
        return;
    const NewmapCell* cell = gpGame->worldMap.cell(p.x, p.y, p.z);
    s_frame->temporary = guardTraining(battle, *cell).enabled != 0;
}

void henchRank(army& stack,int experience,int banner)
{
    if (!battleRanks() || unsigned(stack.group)>=2)
        return;
    Training& t = s_frame->rows[stack.group][HENCHMAN];
    t.stack = &stack;
    t.generation = stackGeneration(stack);
    t.key = -1;
    t.f = formation(-1,stack.armyType,1);
    t.f.xp = experience;
    t.f.standard = banner+1;
    t.f.banners = banner>=0;
    memset(&t.applied,0,sizeof(t.applied));
    t.based = false;
    applyRank(t,profile(t.f).rank);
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

// A stack that joins the battle can take the place of a dead one.
void forgetRank(const army& actor)
{
    for (int side=0; side<2; ++side)
        for (int i=GUARDS; i<GUARDS+combatManager::MAX_COMBAT_ARMIES; ++i)
            if (s_frame->rows[side][i].stack==&actor)
                memset(&s_frame->rows[side][i],0,sizeof(Training));
}

// EA:F searches the active rows after the map scripts have changed them.
// The Emerald Tower checks for Shooting and neutral guards skip abilities
// their creature already has (WoG 34:334-336, Difficulty Mod 2844-2873).
bool hasLine(int unit,char kind,int detail)
{
    if (unsigned(unit) >= kNumCreatureAndSiegeWeaponTypes)
        return false;
    const Talent* lines = talents(unit);
    for (int i = 0; i < TALENTS; ++i)
        if (lines[i].kind == kind && lines[i].detail == detail)
            return true;
    return false;
}

int freeLines(int unit)
{
    if (unsigned(unit) >= kNumCreatureAndSiegeWeaponTypes)
        return 0;
    const Talent* lines = talents(unit);
    int count = 0;
    for (int i = 0; i < TALENTS; ++i)
        if (!lines[i].kind)
            ++count;
    return count;
}

static Training* guardRecord(army& actor)
{
    Training* prior=active(actor);
    if (prior)
        return prior;
    int i=GUARDS;
    while (s_frame->rows[actor.group][i].stack)
        if (++i==GUARDS+combatManager::MAX_COMBAT_ARMIES)
            return NULL;
    Training& t=s_frame->rows[actor.group][i];
    t.stack=&actor;
    t.generation=stackGeneration(actor);
    t.key=-1;
    t.f=formation(-1,actor.armyType,actor.numTroops);
    return &t;
}

void guardRank(army& actor,int rank,bool exact)
{
    if (!unitAvailable(actor.armyType) || rank<=0)
        return;
    Training* t=guardRecord(actor);
    if (!t || (!exact && t->rank>=rank))
        return;
    // The rank selected at deployment and the points copied to other
    // stacks must describe the same place in the creature's profile.
    if (battleRanks() && !train(t->f, TrainGuard, min(10, rank)))
        return;
    learnRank(*t,rank);
}

// A replacement starts with its own base stats. Transfer only the
// projected training and equipment into the new generation.
void inheritRank(army& actor, const army& former)
{
    const Training* old=active(former);
    if (!old)
        return;
    int i=GUARDS;
    while (s_frame->rows[actor.group][i].stack)
        if (++i==GUARDS+combatManager::MAX_COMBAT_ARMIES)
            return;
    Training t={0};
    t.stack=&actor;
    t.generation=stackGeneration(actor);
    t.key=-1;
    t.f=old->f;
    t.f.type=actor.armyType;
    t.f.count=actor.numTroops;
    t.rank=min(10,int(profile(t.f).rank));
    s_frame->rows[actor.group][i]=t;
}

// The leader's raw point total can include progress between ranks and
// points beyond another creature's reserve.
void shareRank(army* stacks,int count)
{
    if (!battleRanks() || !stacks || count < 2 || !unitAvailable(stacks[0].armyType))
        return;
    const Training* lead = active(stacks[0]);
    const int points = lead ? lead->f.xp : 0;
    count = min(count, 7);
    int earlier[7], i;
    // Every recipient needs its own rank in place before a mass spell
    // tests resistance. The leader has already received its effects.
    for (i = 1; i < count; ++i) {
        army& stack = stacks[i];
        earlier[i] = -1;
        if (unsigned(stack.origPos) >= 7 || !unitAvailable(stack.armyType) || stack.numTroops <= 0)
            continue;
        Training* own = guardRecord(stack);
        if (!own || !train(own->f, TrainShare, points))
            continue;
        earlier[i] = own->rank;
        applyRank(*own, profile(own->f).rank);
    }
    for (i = 1; i < count; ++i)
        if (earlier[i] >= 0)
            earnedSpells(stacks[i], earlier[i], currentRank(stacks[i]));
}

// A stack without a history still has a rank-zero entry in the ability table.
void plainRank(army& stack)
{
    if (!battleRanks() || active(stack) || unsigned(stack.armyType) >= kNumCreatureAndSiegeWeaponTypes)
        return;
    // A neutral can receive a temporary guard rank after deployment.
    // Keep its original stats so rank zero is not applied a second time.
    if (Rules::permanent(stack) && unsigned(stack.group)<2) {
        Training* guard = guardRecord(stack);
        if (guard) {
            applyRank(*guard, 0, true);
            return;
        }
    }
    Training t = {0};
    t.stack = &stack;
    t.generation = stackGeneration(stack);
    t.f = formation(-1, stack.armyType, stack.numTroops);
    applyRank(t, 0, true);
}

void prepareRank(army& stack, armyGroup* group)
{
    if (!group || unsigned(stack.group)>=2 || unsigned(stack.origPos)>=7)
        return;
    int key = slotKey(*group, stack.origPos);
    // A guest hero leads a neutral army with no permanent map record.
    // Only the active battle may retain its pending awards.
    if (key < 0 && !(g_enabled && s_frame->watched && stack.group == COMBAT_DEFENDER &&
                     unsigned(stack.origPos) < 7 && randomLeader() && !active(stack)))
        return;
    Training& t = s_frame->rows[stack.group][stack.origPos];
    t.stack = &stack;
    t.generation = stackGeneration(stack);
    t.key = key;
    if (s_frame->watched && key>=0 && Troops::heroOf(key)<0) {
        StackMerit& seat = s_frame->merits[stack.group][stack.origPos];
        seat.key = key;
        seat.generation = generation(key);
        seat.type = group->armies[stack.origPos];
    }
    // Read the live map stack, before the counts of the battlefield.
    t.f = formation(key, group->armies[stack.origPos], group->numTroops[stack.origPos]);
    t.f.type = stack.armyType;
    t.f.count = stack.numTroops;
    memset(&t.applied, 0, sizeof(t.applied));
    t.based = false;
    applyRank(t, profile(t.f).rank);
}

// What the window with the details of a stack shows.
static bool subjectOf(const RankSubject& subject, Formation& f)
{
    if (!g_enabled && !(s_frame->temporary && subject.fighter))
        return false;
    if (subject.fighter) {
        const Training* t = active(*subject.fighter);
        f = t ? t->f : formation(-1, subject.fighter->armyType, 0);
        f.type = rankCreature(*subject.fighter);
        f.count = subject.fighter->numTroops;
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

// Damage has already capped kills at the actual troop count. Accumulate
// the value now, so a summon or transformation elsewhere on the field
// cannot create or erase credit. A resurrected soldier pays only once.
void rankLoss(const army& victim, int killed)
{
    if (!s_frame->watched || !gpCombatManager || killed <= 0 || !Rules::permanent(victim) ||
        !unitAvailable(victim.armyType))
        return;
    const int spawn = stackGeneration(victim);
    if (!spawn)
        return;
    Loss& lost = s_frame->losses[victim.group][victim.index];
    if (lost.generation != spawn || lost.type != victim.armyType) {
        lost.generation = spawn;
        lost.type = victim.armyType;
        lost.survivors = victim.numTroops + killed;
    }
    if (victim.numTroops >= lost.survivors)
        return;
    killed = min(killed, lost.survivors - victim.numTroops);
    lost.survivors = victim.numTroops;

    const StrikeFrame* strike = StrikeFrame::current();
    const army* source;
    if (strike) {
        // A Fire Shield reflects onto the attacker during the same blow.
        const bool returned = strike->source == &victim;
        source = returned ? strike->target : strike->source;
        if (!source || stackGeneration(*source) !=
            (returned ? strike->targetGeneration : strike->sourceGeneration))
            return;
    } else {
        // Creature spells and on-order effects can land outside a blow.
        const Blow& actor = s_frame->blows[0];
        if (!actor.generation || actor.side != gpCombatManager->currArmyGroup ||
            actor.index != gpCombatManager->currArmyIndex)
            return;
        source = gpCombatManager->get_current_army();
    }
    if (!source || !unitAvailable(source->armyType) || source->group == victim.group ||
        source->get_controlling_side() == victim.get_controlling_side())
        return;
    for (int i=0; i<2; ++i) {
        Blow& blow = s_frame->blows[i];
        if (!blow.generation || blow.side != source->group || blow.index != source->index ||
            blow.generation != stackGeneration(*source))
            continue;
        const Training* row = active(*source);
        BattleExperience e = {source->armyType, akCreatureTypeTraits[source->armyType].level,
                              max(0, source->numTroops), 0, gpCombatManager->IsHuman[blow.side] != 0,
                              !gpCombatManager->Heroes[blow.side], row ? row->f.xp : 0,
                              row ? row->f.standard - 1 : -1, 0, BattleCreditLoss, victim.armyType, killed};
        fightValues(e);
        BattleExperienceResult r = {0};
        if (!emit(e, r) || !r.value)
            break;
        // Keep exact products until the per-troop division. The largest
        // representable army has INT_MAX troops and INT_MAX per share.
        const __int64 limit = (__int64)INT_MAX * INT_MAX;
        const __int64 points = (__int64)r.value * killed;
        blow.points += points < limit - blow.points ? points : limit - blow.points;
        break;
    }
}

// ES_PlayCustomAnimationOnStack, lines 851 to 885: a picture of the mod is
// drawn at the feet of the troop, in place of the effect "Poof".
static void rankPicture(army* who)
{
    combatManager& battle = *gpCombatManager;
    if (!ResourceManager::PointToSpriteResource("Chevron.def"))
        return;
    battle.LoadSpellEffect(eSpellEffectNone);
    battle.gCurLoadedSpellIcon = ResourceManager::GetSprite("Chevron.def");
    battle.gCurLoadedSpellEffect = eSpellEffectPoof;
    battle.SpellEffect(eSpellEffectPoof, who, 100, false);
    battle.LoadSpellEffect(eSpellEffectNone);
}

// The place in the army is that of before the blow.
static void reward(army* who, int place, __int64 delta, bool over)
{
    if (delta <= 0 || !who || unsigned(place) >= 7 || who->numTroops < 1 || !unitAvailable(who->armyType))
        return;
    Training* t = active(*who);
    if (!t)
        return;
    const int slot = t - s_frame->rows[who->group];
    if (unsigned(slot)>=7 || slot!=place || who->origPos!=place ||
        (t->key<0 && !(who->group==COMBAT_DEFENDER && randomLeader())))
        return;
    StackMerit& seat = s_frame->merits[who->group][slot];
    if (t->key>=0 && !matchesMerit(seat, t->key, t->f.type))
        return;
    bool human = gpCombatManager->IsHuman[who->group] != 0;
    const int origin = rankCreature(*who);
    Formation current = t->f;
    current.type = who->armyType;
    BattleExperienceResult r = award(current, who->numTroops, delta, human,
                                    origin == who->armyType ? -1 : origin, !gpCombatManager->Heroes[who->group]);
    if (current.xp <= t->f.xp)
        return;
    // Keep only earned points. A temporary guard rank or a guest leader
    // cannot donate their starting experience to a permanent army.
    if (t->key >= 0)
        seat.earned += current.xp - t->f.xp;
    t->f.xp = current.xp;
    if (!over)
        learnRank(*t, r.rank);
    else if (r.rank > t->rank)
        applyRank(*t, r.rank);
    // Line 300: nothing is shown when the battle is over.
    if (r.promoted && !over && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow) {
        strcpy(gText, r.notice);
        gpCombatManager->mainWindow->combat_message(gText, true, false);
        launch_sample("GOODLUCK.82M");
        rankPicture(who);
    }
}

bool measuringRanks()
{
    return g_enabled && s_frame->watched;
}

// The script chooses the qualifying order after equipment and festival
// effects. The native action owns both participants and the timing.
void measureAction(army* actor, int action, int hex)
{
    memset(s_frame->blows, 0, sizeof(s_frame->blows));
    if (!measuringRanks() || !actor || !gpCombatManager || gpCombatManager->InPlacementPhase)
        return;
    const army* target = combatManager::ValidHex(hex) ? gpCombatManager->cell[hex].get_army() : NULL;
    battleAction(*gpCombatManager, MeasureOrder, actor, action, action, hex, target);
}

void recordCombatants(const army* actor, const army* target)
{
    for (int i=0; i<2; ++i) {
        const army* who = i ? target : actor;
        if (!who || (i && who==actor) || who->numTroops<=0 || !Rules::permanent(*who) ||
            !stackGeneration(*who))
            continue;
        Blow& blow = s_frame->blows[i];
        blow.side = who->group;
        blow.index = who->index;
        blow.generation = stackGeneration(*who);
        blow.place = who->origPos;
        blow.points = 0;
    }
}

void rewardAction(bool over)
{
    // Detach both pending awards before promotion spells can run a nested action.
    Blow pending[2];
    memcpy(pending,s_frame->blows,sizeof(pending));
    memset(s_frame->blows,0,sizeof(s_frame->blows));
    for (int i=0; i<2; ++i) {
        const Blow& blow = pending[i];
        if (!s_frame->watched || !gpCombatManager || !blow.generation)
            continue;
        army& who = gpCombatManager->Armies[blow.side][blow.index];
        if (stackGeneration(who)==blow.generation)
            reward(&who, blow.place, blow.points, over);
    }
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

// DropArt2Stack of WoG's engine (crexpo.cpp 4200).
bool dropOnStack(hero* who, int slot, int artifact)
{
    enum { NoExperience = 357, WrongArtifact, HasBanner };
    if (!who || unsigned(slot) >= 7)
        return false;
    if (!g_enabled) {
        NormalDialog(rankText(NoExperience).c_str(), NORMAL_DIALOG_DEFAULT);
        return false;
    }
    if (artifact != eArtifactWarlordsBanner) {
        NormalDialog(rankText(WrongArtifact).c_str(), NORMAL_DIALOG_DEFAULT);
        return false;
    }
    const int key = slotKey(who->heroArmy, slot);
    if (key < 0)
        return false;
    Formation f = formation(key, who->heroArmy.armies[slot], who->heroArmy.numTroops[slot]);
    if (f.standard) {
        NormalDialog(rankText(HasBanner).c_str(), NORMAL_DIALOG_DEFAULT);
        return false;
    }
    f.standard = 1;
    f.banners = 1;
    save(key, f);
    return true;
}

bool bannerOrders(hero* who, int action)
{
    if (!g_enabled || !who || !handles(onBannerOrders) || action < 0 || action > 10)
        return false;
    int base = firstSlot(who->heroArmy);
    if (base < 0)
        return false;
    BannerOrders e = { action };
    BannerOrdersResult r = {{0}};
    int i, count = 0;
    TroopSlot slots[7];
    if (!snapshotArmy(slots, *who))
        return false;
    for (i = 0; i < 7; ++i) {
        e.equipped[i] = slots[i].banner;
        r.options[i] = -1;
        if (e.equipped[i] >= 0)
            ++count;
        // Zero in the save denotes an unconfigured slot. Health is the
        // first valid order and must round-trip separately from absence.
        const int saved = read(BannerOrdersSaved, who->id*7+i);
        e.saved[i] = saved >= 1 && saved <= 9 ? saved - 1 : -1;
    }
    if (!count || !emit(e, r))
        return false;
    for (i = 0; i < 7; ++i) {
        if (r.remember)
            store(BannerOrdersSaved, who->id*7+i, e.equipped[i]+1);
        if (e.equipped[i] >= 0 && r.options[i] >= 0)
            Troops::set(base+i, s_standard, r.options[i]+1);
    }
    return true;
}

bool rankControl(hero* who, int slot, bool right)
{
    if (!g_enabled || !who || who->playerOwner < 0 || slot >= 7 ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos() || !handles(onBannerMenu))
        return false;
    BannerMenu e = {{0}};
    BannerMenuResult r = {0};
    strncpy(e.hero, who->name, sizeof(e.hero)-1);
    e.slot = max(-1, slot);
    e.right = right;
    const int keys = gpInputManager->GetCurrQuals();
    e.ctrl = (keys & MESSAGE_MODIFIER_CONTROL_KEYS) != 0;
    e.shift = (keys & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    e.alt = (keys & MESSAGE_MODIFIER_ALT) != 0;
    TroopSlot slots[7];
    if (!snapshotArmy(slots, *who))
        return false;
    int i;
    for (i = 0; i < 7; ++i)
        e.equipped |= slots[i].banners > 0;
    if (!emit(e, r))
        return false;
    if (r.action == BannerCommandMessage) {
        NormalDialog(r.title, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_ARTIFACT, eArtifactWarlordsBanner, -1, 0, -1, 0, -1, 0);
        return true;
    }
    if (r.action == BannerCommandMenu) {
        const char* options[12];
        for (i = 0; i < 12; ++i)
            options[i] = r.options[i];
        const int action = askRadio(r.title, options, 12, r.selected);
        if (action >= 0 && action < 11 && who->playerOwner == gpGame->GetLocalPlayerGamePos() &&
            matchesArmy(slots, who->heroArmy))
            bannerOrders(who, action);
        return true;
    }
    if (r.action != BannerCommandTake || slot < 0 || !takeBanner(who, slot))
        return false;
    launch_sample("Button.wav");
    return true;
}

} // namespace Era
