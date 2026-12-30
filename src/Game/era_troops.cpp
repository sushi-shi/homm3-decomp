#include "era_world_impl.h"
#include "era_none.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "era_repairs.h"
#include "era_store.h"
#include "era_troops.h"

#include <limits.h>
#include <map>
#include <vector>

// The numbers that go with troops, see era_troops.h.
//
// A place that carries something also notes the creature and the count it
// belongs to. Much of the game changes an army directly. When the notes and
// the army differ, the change is worked out as the place is read:
//
//     more of the same     newcomers without a number of their own
//     fewer of the same    some left or died
//     a better kind        trained
//     any other kind       other troops, the numbers are gone
namespace Era {
namespace Troops {
namespace {

enum { Places = armyGroup::ARMY_GROUP_SLOT_COUNT };
const char* const s_kind = "troops.creature";
const char* const s_count = "troops.count";

typedef std::vector<Load> Loads;

// The places of the army of an open window follow those of all others.
enum { ShelterPlace = 0x40000000 };
Shelter* s_shelter;

// So many go from one place of an operation to another.
struct Flow {
    int from, to, count;
};
typedef std::vector<Flow> Flows;

const Store::Share& shared(size_t field) { return Store::sharedFields()[field].share; }

bool addsUp(const Store::Share& how) { return how.way == Store::ShareDivide || how.way == Store::ShareTotal; }

// A number of this kind belongs to the stack as a whole.
bool whole(const Store::Share& how) { return how.way == Store::ShareTotal || how.way == Store::ShareFirst; }

bool burdened(const Load& load)
{
    for (size_t i = 0; i < load.values.size(); ++i)
        if (load.values[i] && whole(shared(i)))
            return true;
    return false;
}

Load bare(int unit, int count)
{
    Load load;
    const bool filled = count > 0 && unitAvailable(unit);
    load.unit = filled ? unit : int(eCreatureNone);
    load.count = filled ? count : 0;
    load.values.resize(Store::sharedFields().size(), 0);
    return load;
}

int capped(__int64 value) { return value > INT_MAX ? INT_MAX : value < INT_MIN ? INT_MIN : int(value); }

int scaled(int value, int part, int all) { return all > 0 ? capped(__int64(value) * part / all) : 0; }

// More come without a number of their own, or some leave.
void resize(Load& load, int count)
{
    for (size_t i = 0; i < load.values.size(); ++i) {
        const Store::Share& how = shared(i);
        if (how.way == Store::ShareAverage ? count > load.count : how.way == Store::ShareDivide && count < load.count)
            load.values[i] = how.way == Store::ShareAverage ? scaled(load.values[i], load.count, count)
                                                            : scaled(load.values[i], count, load.count);
    }
    load.count = count;
}

void train(Load& load, int unit)
{
    for (size_t i = 0; i < load.values.size(); ++i)
        load.values[i] = scaled(load.values[i], shared(i).upgrade, 100);
    load.unit = unit;
}

bool better(int from, int to)
{
    return UpgradedCreatureType(TCreatureType(from)) == to || hillFort(from) == to;
}

// What the place noted last, whoever stands there now.
Load noted(int place)
{
    if (place >= ShelterPlace)
        return s_shelter ? s_shelter->at(place - ShelterPlace) : bare(eCreatureNone, 0);
    Load load = bare(place < 0 ? int(eCreatureNone) : Store::get(s_kind, Store::ScopeTroop, place) - 1,
                     place < 0 ? 0 : Store::get(s_count, Store::ScopeTroop, place));
    const Store::SharedFields& fields = Store::sharedFields();
    for (size_t i = 0; load.count && i < fields.size(); ++i)
        load.values[i] = Store::get(fields[i].name.c_str(), Store::ScopeTroop, place);
    return load;
}

Load read(int place, int unit, int count)
{
    Load now = bare(unit, count);
    if (!now.count)
        return now;
    Load load = noted(place);
    if (!load.count || (load.unit != unit && !better(load.unit, unit)))
        return now;
    if (load.unit != unit)
        train(load, unit);
    resize(load, count);
    return load;
}

bool write(int place, const Load& load)
{
    if (place < 0)
        return true;
    if (place >= ShelterPlace) {
        if (s_shelter)
            s_shelter->at(place - ShelterPlace) = load;
        return true;
    }
    bool some = false;
    size_t i;
    for (i = 0; load.count > 0 && i < load.values.size(); ++i)
        some = some || load.values[i] != 0;
    // Most places carry nothing, and an absent number costs nothing.
    if (!some && !Store::get(s_count, Store::ScopeTroop, place))
        return true;
    bool kept = Store::set(s_kind, Store::ScopeTroop, place, some ? load.unit + 1 : 0) &&
                Store::set(s_count, Store::ScopeTroop, place, some ? load.count : 0);
    const Store::SharedFields& fields = Store::sharedFields();
    for (i = 0; i < fields.size(); ++i)
        kept = Store::set(fields[i].name.c_str(), Store::ScopeTroop, place, some ? load.values[i] : 0) && kept;
    return kept;
}

// An occupant is remembered while a dialog is open. These numbers start
// again with every map.
std::map<int, int> s_occupants;
enum { NoOccupant, FirstOccupant };
int s_last;
int s_first = FirstOccupant;

int another()
{
    s_last = s_last == INT_MAX ? FirstOccupant : s_last + 1;
    return s_last;
}

void replaced(int place)
{
    if (place >= 0 && place < ShelterPlace)
        s_occupants[place] = another();
}

void change(int place, const Load& before, const Load& after)
{
    if (place < 0)
        return;
    if (before.unit != after.unit)
        replaced(place);
    write(place, after);
}

// The part of a stack that takes along what belongs to it as a whole: those
// who stay in their place, or else the last to leave. If some of them have
// vanished, nobody does.
int bearer(const Load& stack, const Flows& flows, int from)
{
    int last = NoRow, left = stack.count;
    for (size_t i = 0; i < flows.size(); ++i) {
        if (flows[i].from != from)
            continue;
        if (flows[i].to == from)
            return int(i);
        left -= flows[i].count;
        last = int(i);
    }
    return left > 0 ? NoRow : last;
}

// Works out what every stack carries after the flows. `after` comes with
// the creatures and counts. More creatures than those of its flows are
// newcomers. When a number passes its limit, a voluntary move fails and any
// other loses the rest.
//
//     before    A 20, x=300    A 30, x=100    B 5
//                    \              |
//     after          empty     A 50, x=180    B 5
bool pour(const Loads& before, Loads& after, const Flows& flows, bool voluntary, bool nearest = false)
{
    size_t f, i, k;
    std::vector<int> bearers;
    for (i = 0; i < before.size(); ++i)
        bearers.push_back(bearer(before[i], flows, int(i)));
    for (f = 0; f < Store::sharedFields().size(); ++f) {
        const Store::Share& how = shared(f);
        std::vector<int> gone(before.size(), 0);
        for (i = 0; i < after.size(); ++i) {
            const int size = after[i].count;
            __int64 sum = 0, rest = 0;
            int givers = 0, origin = 0;
            for (k = 0; size > 0 && k < flows.size(); ++k) {
                const Flow& flow = flows[k];
                if (flow.to != int(i) || flow.count <= 0)
                    continue;
                const Load& giver = before[flow.from];
                const int value = giver.values[f];
                __int64 gift = 0;
                switch (how.way) {
                case Store::ShareAverage:
                    // Exact for the largest armies: neither sum can pass 63 bits.
                    sum += __int64(value / size) * flow.count;
                    rest += __int64(value % size) * flow.count;
                    origin += flow.count;
                    continue;
                case Store::ShareDivide:
                    gift = __int64(value) * (gone[flow.from] + flow.count) / giver.count -
                           __int64(value) * gone[flow.from] / giver.count;
                    gone[flow.from] += flow.count;
                    break;
                case Store::ShareTotal:
                    gift = bearers[flow.from] == int(k) ? value : 0;
                    break;
                default:
                    if (!sum && bearers[flow.from] == int(k))
                        sum = value;
                    continue;
                }
                sum += gift;
                givers += gift != 0;
            }
            if (how.way == Store::ShareAverage && size > 0)
                sum += (rest + (nearest && origin == size ? size / 2 : 0)) / size;
            if (addsUp(how) && how.limit && givers > 1 && sum > how.limit) {
                if (voluntary)
                    return false;
                sum = how.limit;
            }
            after[i].values[f] = capped(sum);
        }
    }
    return true;
}

void add(Flows& flows, int from, int to, int count)
{
    const Flow flow = {from, to, count};
    if (count > 0)
        flows.push_back(flow);
}

}

int place(const armyGroup& group, int slot)
{
    const int army = unsigned(slot) < Places ? World::armyNumber(group) : CatalogIdNone;
    return army < 0 ? CatalogIdNone : army * World::SlotRange + slot;
}

// The same, or the place that an open window has for its army.
static int spot(const armyGroup& group, int slot)
{
    const int here = place(group, slot);
    return here < 0 && unsigned(slot) < Places && s_shelter && s_shelter->covers(group) ? ShelterPlace + slot : here;
}

Shelter::Shelter(const armyGroup& group, bool on) : m_parent(s_shelter), m_group(NULL)
{
    if (!on || !plugins() || Store::sharedFields().empty() || World::armyNumber(group) >= 0)
        return;
    for (int i = 0; i < Places; ++i)
        m_loads[i] = bare(group.armies[i], group.numTroops[i]);
    m_group = &group;
    s_shelter = this;
}

Shelter::~Shelter()
{
    if (s_shelter == this)
        s_shelter = m_parent;
}

// The armies that are about to fight have names of their own for a while.
// Their numbers belong to the hero, the town or the site behind them.
static int home(int name)
{
    const armyGroup* group = World::findTroop(name);
    return group ? place(*group, name & World::SlotMask) : CatalogIdNone;
}

bool keeps(int name) { return home(name) >= 0; }

int heroOf(int name)
{
    const int here = home(name);
    return here >= 0 && World::holderOf(here >> World::SlotBits) == World::HeldByHero
        ? World::holderIndex(here >> World::SlotBits) : eHeroNone;
}

static Load at(int name)
{
    const int here = home(name);
    if (here < 0)
        return bare(eCreatureNone, 0);
    const armyGroup& group = *World::findTroop(here);
    return read(here, group.armies[here & World::SlotMask], group.numTroops[here & World::SlotMask]);
}

int valueOf(const Load& load, const char* name)
{
    const Store::SharedFields& fields = Store::sharedFields();
    for (size_t i = 0; i < fields.size() && i < load.values.size(); ++i)
        if (fields[i].name == name)
            return load.values[i];
    return 0;
}

int get(int place, const char* name)
{
    return Store::sharedFields().empty() ? 0 : valueOf(at(place), name);
}

bool set(int place, const char* name, int value)
{
    const Store::SharedFields& fields = Store::sharedFields();
    for (size_t i = 0; i < fields.size(); ++i) {
        if (fields[i].name != name)
            continue;
        Load load = at(place);
        if (!load.count)
            return !value;
        if (addsUp(fields[i].share) && fields[i].share.limit && value > fields[i].share.limit)
            return false;
        load.values[i] = value;
        return write(home(place), load);
    }
    return !value;
}

int occupant(int place)
{
    if (place < 0)
        return NoOccupant;
    const std::map<int, int>::const_iterator found = s_occupants.find(place);
    return found != s_occupants.end() ? found->second : s_first;
}

void newOccupants()
{
    s_occupants.clear();
    s_first = another();
}

Load look(const armyGroup& group, int slot)
{
    if (unsigned(slot) >= Places)
        return bare(eCreatureNone, 0);
    return read(spot(group, slot), group.armies[slot], group.numTroops[slot]);
}

bool burdened(const armyGroup& group, int slot) { return burdened(look(group, slot)); }

Load trained(const Load& before, int unit)
{
    Load after = before;
    train(after, unit);
    return after;
}

void leave(armyGroup& group, int slot)
{
    if (!plugins() || Trade::covers(group))
        return;
    const int here = spot(group, slot);
    if (here < 0)
        return;
    replaced(here);
    write(here, bare(eCreatureNone, 0));
}

bool recruit(armyGroup& group, int slot, int type, int count)
{
    if (!plugins())
        return true;
    if (unsigned(slot) >= Places)
        return false;
    const int old = max(0, group.numTroops[slot]);
    if (count > INT_MAX - old || count < -old)
        return false;
    if (Trade::covers(group))
        return true;
    const int here = spot(group, slot);
    if (here < 0)
        return true;
    Load load = look(group, slot);
    if (old && group.armies[slot] == type && old + count > 0) {
        resize(load, old + count);
        write(here, load);
        return true;
    }
    if (burdened(load))
        return false;
    replaced(here);
    write(here, bare(eCreatureNone, 0));
    return true;
}

bool split(const Load& from, const Load& to, int left, int right, int type, bool guestsFirst, Load after[Ends])
{
    if (left < 0 || right < 0 || __int64(left) + right != __int64(from.count) + to.count)
        return false;
    Loads before, results;
    before.push_back(from);
    before.push_back(to);
    results.push_back(bare(from.unit, left));
    results.push_back(bare(type, right));
    const int giver = left < from.count ? From : To, taker = 1 - giver;
    const int moving = before[giver].count - results[giver].count;
    Flows flows;
    add(flows, giver, giver, results[giver].count);
    if (guestsFirst)
        add(flows, giver, taker, moving);
    add(flows, taker, taker, before[taker].count);
    if (!guestsFirst)
        add(flows, giver, taker, moving);
    if (!pour(before, results, flows, true))
        return false;
    after[From] = results[From];
    after[To] = results[To];
    return true;
}

bool transfer(armyGroup& from, int slot, armyGroup& to, int other, int size, int joined, bool guestsFirst)
{
    if (!plugins() || Trade::covers(from) || Trade::covers(to))
        return true;
    if (unsigned(slot) >= Places || unsigned(other) >= Places || (&from == &to && slot == other))
        return false;
    const int kind = from.armies[slot], type = joined < 0 ? kind : joined;
    const int departing = from.numTroops[slot], resident = to.numTroops[other];
    const __int64 left = __int64(departing) + resident - size;
    if (departing <= 0 || resident < 0 || size < 0 || left < 0 || left > INT_MAX || !unitAvailable(kind) ||
        !unitAvailable(type) || (resident && !unitAvailable(to.armies[other])) ||
        (joined < 0 && resident && kind != to.armies[other]) ||
        (joined >= 0 && (size < resident || (type != kind && type != to.armies[other]))))
        return false;
    const int here = spot(from, slot), there = spot(to, other);
    if (here < 0 && there < 0)
        return true;
    const Load giver = look(from, slot), taker = look(to, other);
    Load after[Ends];
    if (!split(giver, taker, int(left), size, type, guestsFirst, after) || (here < 0 && burdened(after[From])) ||
        (there < 0 && burdened(after[To])))
        return false;
    change(here, giver, after[From]);
    change(there, taker, after[To]);
    return true;
}

bool swap(armyGroup& from, int slot, armyGroup& to, int other)
{
    if (!plugins() || Trade::covers(from) || Trade::covers(to))
        return true;
    if (unsigned(slot) >= Places || unsigned(other) >= Places || (&from == &to && slot == other))
        return false;
    const int here = spot(from, slot), there = spot(to, other);
    if (here < 0 && there < 0)
        return true;
    const Load first = look(from, slot), second = look(to, other);
    if ((here < 0 && burdened(second)) || (there < 0 && burdened(first)))
        return false;
    write(here, second);
    write(there, first);
    replaced(here);
    replaced(there);
    return true;
}

bool train(armyGroup& group, int slot, int type)
{
    if (!plugins())
        return true;
    if (unsigned(slot) >= Places || group.armies[slot] == type || !unitAvailable(type) || group.numTroops[slot] <= 0)
        return false;
    const int here = spot(group, slot);
    if (here < 0)
        return true;
    write(here, trained(look(group, slot), type));
    replaced(here);
    return true;
}

void transform(armyGroup& group, int slot, int type)
{
    if (unsigned(slot) >= Places || !unitAvailable(type))
        return;
    const int here = plugins() ? spot(group, slot) : CatalogIdNone;
    if (here >= 0) {
        // Original bug: a banner is lost with the creatures that carried it.
        const Load before = look(group, slot);
        Load after = bare(type, before.count);
        for (size_t i = 0; originalRepairs() && i < after.values.size(); ++i)
            if (whole(shared(i)))
                after.values[i] = before.values[i];
        write(here, after);
        replaced(here);
    }
    group.armies[slot] = TCreatureType(type);
}

void become(armyGroup& group, int slot, int type, int count)
{
    if (unsigned(slot) >= Places || !unitAvailable(type))
        return;
    const int here = plugins() ? spot(group, slot) : CatalogIdNone;
    Load load = look(group, slot);
    group.armies[slot] = TCreatureType(type);
    if (count > 0)
        group.numTroops[slot] = count;
    if (here < 0)
        return;
    load.unit = type;
    load.count = max(0, group.numTroops[slot]);
    write(here, load);
    replaced(here);
}

void put(armyGroup& group, int slot, int type, int count)
{
    if (unsigned(slot) >= Places)
        return;
    count = max(0, count);
    const int here = plugins() ? spot(group, slot) : CatalogIdNone;
    const bool same = count && group.numTroops[slot] > 0 && group.armies[slot] == type;
    if (here >= 0) {
        Load load = same ? look(group, slot) : bare(type, count);
        resize(load, count);
        write(here, load);
        if (!same)
            replaced(here);
    }
    group.armies[slot] = count ? TCreatureType(type) : eCreatureNone;
    group.numTroops[slot] = count;
}

void settle(armyGroup& group)
{
    if (!plugins() || Store::sharedFields().empty() || World::armyNumber(group) < 0)
        return;
    for (int i = 0; i < Places; ++i)
        write(place(group, i), look(group, i));
}

void clean(armyGroup& group)
{
    for (int i = 0; plugins() && i < Places; ++i)
        if (group.armies[i] == eCreatureNone || group.numTroops[i] <= 0)
            group.Dismiss(i);
}

// WoG hands the whole experience of the former troops to the new ones, so
// that a few recruits can know as much as a large army did together.
void arrive(hero& who)
{
    if (!plugins())
        return;
    for (int i = 0; i < Places; ++i) {
        const int here = place(who.heroArmy, i);
        if (here < 0)
            return;
        const Load former = noted(here);
        Load now = bare(who.heroArmy.armies[i], who.heroArmy.numTroops[i]);
        for (size_t f = 0; now.count && f < now.values.size(); ++f)
            if (shared(f).way == Store::ShareAverage)
                now.values[f] = capped((__int64(former.values[f]) * former.count + now.count / 2) / now.count);
            else if (former.unit == now.unit)
                now.values[f] = former.values[f];
        write(here, now);
        replaced(here);
    }
}

void comeHome(const combatManager& battle)
{
    if (!plugins())
        return;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
        armyGroup* group = battle.ArmyGroups[side];
        for (int i = 0; group && i < Places; ++i) {
            const int here = place(*group, i);
            if (here < 0)
                break;
            if (group->numTroops[i] <= 0) {
                leave(*group, i);
                continue;
            }
            // A stack that comes home in another shape is still the same.
            Load load = noted(here);
            if (!load.count || !unitAvailable(group->armies[i]))
                continue;
            load.unit = group->armies[i];
            resize(load, group->numTroops[i]);
            write(here, load);
        }
    }
}

Merge::Merge()
{
    for (int i = 0; i < Places; ++i)
        m_sources[i] = 1 << i;
}

void Merge::absorb(int slot, int source) { m_sources[slot] |= 1 << (source + Places); }

void Merge::combine(int slot, int other)
{
    m_sources[slot] |= m_sources[other];
    m_sources[other] = 0;
}

bool Merge::commit(const armyGroup& target, const armyGroup& after, const armyGroup* source)
{
    if (!plugins() || Trade::covers(target))
        return true;
    if (&target == source)
        return false;
    const int first = spot(target, 0), other = source ? spot(*source, 0) : CatalogIdNone;
    if (first < 0 && other < 0)
        return true;
    Loads before, results;
    const int slots = source ? 2 * Places : int(Places);
    int i, j;
    for (i = 0; i < slots; ++i) {
        before.push_back(look(i < Places ? target : *source, i % Places));
        results.push_back(i < Places ? bare(after.armies[i], after.numTroops[i]) : bare(eCreatureNone, 0));
    }
    // A native trial may have collapsed two resident stacks to make room.
    // No original troop may contribute twice or disappear in that trial.
    int seen = 0;
    Flows flows;
    for (i = 0; i < Places; ++i) {
        if (seen & m_sources[i])
            return false;
        seen |= m_sources[i];
        int remaining = results[i].count;
        // The arriving stacks lead in a joint army.
        for (j = 0; j < slots; ++j) {
            const int from = source ? (j + Places) % slots : j;
            if (!(m_sources[i] & (1 << from)) || !before[from].count)
                continue;
            if (before[from].unit != results[i].unit || before[from].count > remaining)
                return false;
            remaining -= before[from].count;
            // Every stack goes as a whole, also one that keeps its place.
            add(flows, from, i, before[from].count);
        }
        if (source && remaining)
            return false;
    }
    for (i = 0; i < slots; ++i)
        if (before[i].count && !(seen & (1 << i)))
            return false;
    if (!pour(before, results, flows, true))
        return false;
    for (i = 0; i < Places; ++i)
        if (first < 0 && burdened(results[i]))
            return false;
    for (i = 0; i < slots; ++i)
        change(i < Places ? (first < 0 ? CatalogIdNone : first + i) :
                                     (other < 0 ? CatalogIdNone : other + i - Places),
               before[i], results[i]);
    return true;
}

static Trade* s_trade;

bool Trade::covers(const armyGroup& group)
{
    for (Trade* trade = s_trade; trade; trade = trade->m_parent)
        if (&group == trade->m_groups[First] || &group == trade->m_groups[Second])
            return true;
    return false;
}

Trade::Trade(armyGroup& first, armyGroup* second) : m_parent(s_trade)
{
    m_groups[First] = m_groups[Second] = NULL;
    if (!plugins() || covers(first) || (second && covers(*second)))
        return;
    m_groups[First] = &first;
    m_groups[Second] = second == &first ? NULL : second;
    for (int i = 0; i < 2 * Places && m_groups[i / Places]; ++i)
        m_before[i] = look(*m_groups[i / Places], i % Places);
    s_trade = this;
}

Trade::~Trade()
{
    if (s_trade == this)
        s_trade = m_parent;
}

// Each stack keeps as many of its own as it can. Then the others of its kind
// come, from the left. Whoever is still missing was bought.
//
//     before    A 10    B 4    A 6        after    A 14    B 4    A 5
//     flows     10 stay in the first, 5 in the last, 1 goes from the last to
//               the first, 3 recruits
void Trade::commit(bool camp)
{
    if (s_trade != this)
        return;
    s_trade = m_parent;
    const int first = place(*m_groups[First], 0), other = m_groups[Second] ? place(*m_groups[Second], 0) : CatalogIdNone;
    if (first < 0 && other < 0)
        return;
    const int slots = m_groups[Second] ? 2 * Places : int(Places);
    Loads before, results;
    int retained[2 * Places], available[2 * Places];
    bool changed = false;
    int i, j;
    for (i = 0; i < slots; ++i) {
        const armyGroup& group = *m_groups[i / Places];
        before.push_back(m_before[i]);
        results.push_back(bare(group.armies[i % Places], group.numTroops[i % Places]));
        const bool same = before[i].unit == results[i].unit;
        changed = changed || !same || before[i].count != results[i].count;
        retained[i] = same ? min(before[i].count, results[i].count) : 0;
        available[i] = before[i].count - retained[i];
    }
    if (!changed)
        return;
    Flows flows;
    for (i = 0; i < slots; ++i) {
        int missing = results[i].count - retained[i];
        add(flows, i, i, retained[i]);
        for (j = 0; j < slots && missing > 0; ++j) {
            if (!available[j] || before[j].unit != results[i].unit)
                continue;
            const int moved = min(available[j], missing);
            add(flows, j, i, moved);
            available[j] -= moved;
            missing -= moved;
        }
    }
    pour(before, results, flows, false, !camp);
    for (i = 0; i < slots; ++i) {
        const int base = i < Places ? first : other;
        if (base >= 0)
            change(base + i % Places, before[i], results[i]);
    }
}

}
}
