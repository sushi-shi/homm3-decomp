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
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "armygrp.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "era_inventory.h"
#include "era_creatures.h"
#include "era_landmarks.h"
#include "era_rule_world.h"

namespace Era {
namespace Rules {

struct WorldOrder::Change {
    ResourceDelta balance;
    PendingArmy troops;
    std::vector<int> bag;
    int fight, mana, movement;
    int awards[Tracks];

    Change() : fight(-1), mana(0), movement(0)
    {
        memset(awards, 0, sizeof(awards));
    }

    bool muster(const hero& h, const __int64* count, bool passive, int unit, int cost)
    {
        TroopSlot slots[ArmySize];
        VisitStack edit[ArmySize] = {{0}};
        if (!snapshotArmy(slots, h))
            return false;
        int kind[ArmySize], heads[ArmySize];
        int i;
        for (i = 0; i < ArmySize; ++i) {
            kind[i] = slots[i].unit;
            heads[i] = slots[i].count;
        }
        // Spend ordinary troops from the tail first. A banner cannot
        // vanish as part of a voluntary payment. A vacated slot is
        // available for a recruit in this same order.
        for (i = ArmySize - 1; i >= 0 && cost; --i) {
            if (kind[i] != unit || slots[i].banners)
                continue;
            const int taken = min(heads[i], cost);
            heads[i] -= taken;
            cost -= taken;
            if (!heads[i])
                kind[i] = -1;
        }
        if (cost)
            return false;
        for (int type = 0; type < Creatures; ++type) {
            if (!count[type])
                continue;
            if (!ordinaryUnit(type) || count[type] > INT_MAX)
                return false;
            int dest = -1;
            for (i = 0; i < ArmySize; ++i) {
                if (kind[i] == type && count[type] <= INT_MAX - heads[i]) {
                    dest = i;
                    break;
                }
                if (dest < 0 && !heads[i])
                    dest = i;
            }
            if (dest < 0) {
                if (!passive)
                    return false;
                continue;
            }
            kind[dest] = type;
            heads[dest] += int(count[type]);
        }
        for (i = 0; i < ArmySize; ++i) {
            if (heads[i] == slots[i].count && kind[i] == slots[i].unit)
                continue;
            edit[i].unit = kind[i];
            edit[i].count = heads[i];
            if (!heads[i])
                edit[i].kind = VisitUnitDismiss;
            else if (!slots[i].count)
                edit[i].kind = VisitUnitRecruit;
            else if (kind[i] != slots[i].unit)
                edit[i].kind = VisitUnitConvert;
            else {
                edit[i].kind = VisitUnitAdjust;
                edit[i].count -= slots[i].count;
            }
        }
        return troops.prepare(h.id, h.playerOwner, slots, edit);
    }

    bool project(const Wallet& wallet, const hero* h, const Branch& branch,
                 const int* bill, bool encounter, bool passive, bool result, const WorldOrder& order)
    {
        if (!payment(wallet, branch, bill, balance, result))
            return false;
        __int64 recruits[Creatures] = {0};
        __int64 pools[2] = {0};
        bool joined = false;
        for (unsigned i = 0; i < branch.count; ++i) {
            const Effect& e = branch.effects[i];
            if (e.op == Resource)
                continue;
            if (!h)
                return false;
            switch (e.op) {
            case Fight:
                if (!encounter || fight >= 0)
                    return false;
                fight = e.id;
                break;
            case Item:
                if (visitArtifactBan(e.id) || e.id == eArtifactSpellScroll ||
                    !canReceiveArtifact(h, e.id, true))
                    return false;
                bag.push_back(e.id);
                break;
            case Recruit:
                recruits[e.id] += e.amount;
                joined = true;
                break;
            case Pool:
                pools[e.id] += e.amount;
                break;
            case Advance:
                if (e.amount > INT_MAX - awards[e.id])
                    return false;
                awards[e.id] += e.amount;
                break;
            default:
                return false;
            }
        }
        if (!h)
            return true;
        if ((joined || order.unit() >= 0) && !muster(*h, recruits, passive, order.unit(), order.quantity()))
            return false;
        if (!bag.empty()) {
            int vacancies = 0;
            for (int slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot)
                if (h->get_backpack(slot).type == eArtifactNone)
                    ++vacancies;
            if (int(bag.size()) > min(vacancies, HERO_BACKPACK_CAPACITY - h->get_number_in_backpack(true)))
                return false;
        }
        const __int64 mp = h->mana + pools[Mana];
        const __int64 steps = h->currMobility + pools[Movement];
        if ((pools[Mana] && (mp < 0 || mp > SHRT_MAX)) ||
            (pools[Movement] && (steps < 0 || steps > INT_MAX)))
            return false;
        mana = int(mp);
        movement = int(steps);
        int extra = walletRows(wallet, balance) + troops.rows();
        if (awards[Credit] && !read(RuleCredits, h->id))
            ++extra;
        if (awards[Practice] && !read(RulePractice, h->id))
            ++extra;
        return fitsState(extra);
    }

    void publish(const Wallet& wallet, hero* h)
    {
        applyChange(wallet, balance);
        if (!h)
            return;
        h->mana = short(mana);
        h->currMobility = movement;
        troops.apply();
        for (unsigned i = 0; i < bag.size(); ++i)
            h->add_to_backpack(type_artifact(TArtifact(bag[i])));
        award(*h, awards);
    }
};

WorldOrder::WorldOrder(int player, int heroId, bool passive)
    : m_actor(heroId < 0 ? MemoryActor::forPlayer(player) : MemoryActor::forHero(heroId, player)),
      m_player(player), m_hero(heroId), m_free(passive), m_encounter(-1),
      m_unit(-1), m_quantity(0), m_changed(0) {}

bool WorldOrder::current() const
{
    return m_decision.current() && m_actor.current();
}

bool WorldOrder::check(Change* changes, const std::vector<Call>& calls, const Wallet& wallet,
                       const int* bill, bool encounter) const
{
    if (!current() || wallet.player != m_player || calls.empty() ||
        unsigned(calls[0].trigger) >= active()->triggerCount)
        return false;
    const bool result = active()->triggers[calls[0].trigger].moment == Result;
    const hero* h = m_hero < 0 ? NULL : gpGame->GetHero(THeroID(m_hero));
    if (m_unit >= 0 && (!h || !matchesArmy(m_slots, h->heroArmy) ||
        (m_changed && !m_before.same(m_unit, m_changed))))
        return false;
    for (unsigned i = 0; i < m_decision.count(); ++i) {
        Change trial;
        Change& projection = changes ? changes[i] : trial;
        if (!projection.project(wallet, h, m_decision.branch(i), bill, encounter, m_free, result, *this))
            return false;
    }
    return true;
}

bool WorldOrder::prepare(const std::vector<Call>& calls, const Wallet& wallet,
                         const int* bill, bool encounter)
{
    for (int j = 0; j < Resources; ++j)
        m_price[j] = bill ? bill[j] : 0;
    if (!current() || !m_decision.prepare(calls))
        return false;
    if (calls.size() == 1 && active()->triggers[calls[0].trigger].moment == Use && !select(calls[0]))
        return false;
    return check(NULL, calls, wallet, bill, encounter);
}

bool WorldOrder::accept(const std::vector<Call>& calls, const Wallet& wallet,
                        const int* bill, bool encounter)
{
    if (!m_decision.count())
        return false;
    for (int j = 0; j < Resources; ++j)
        if (m_price[j] != (bill ? bill[j] : 0))
            return false;
    Change* choices = new Change[m_decision.count()];
    const Branch* result = check(choices, calls, wallet, bill, encounter) ? m_decision.accept(calls) : NULL;
    if (result) {
        Change& chosen = choices[result - &m_decision.branch(0)];
        m_encounter = chosen.fight;
        if (m_changed)
            m_after.write(m_unit, m_changed);
        chosen.publish(wallet, m_hero < 0 ? NULL : gpGame->GetHero(THeroID(m_hero)));
    }
    delete[] choices;
    return result != NULL;
}

static void dayCalls(Source source, int player, int heroId, const Facts& initial,
                     std::vector<Call>& calls)
{
    const Api* api = active();
    const Controller controller = gpGame->IsHuman(player) ? HumanController : ComputerController;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source == source && (t.controller == EitherController || t.controller == controller) &&
            eligible(t, initial))
            calls.push_back(delivery(i, player, heroId, heroId < 0 ? player : heroId, initial));
    }
}

// Quote the donor's next morning without accepting a proposal or
// consuming a draw. Keep the largest possible debit in each resource.
bool limitTransfer(int player, int* amounts)
{
    if (!available(Income))
        return true;
    Wallet wallet;
    Facts initial = {0};
    if (!snapshotDay(player, wallet, initial.day))
        return false;
    if (read(RuleDawn, player) >= initial.day.day && initial.day.day < INT_MAX)
        ++initial.day.day;
    std::vector<Call> calls;
    dayCalls(Income, player, -1, initial, calls);
    if (calls.empty())
        return true;
    Decision forecast;
    if (!forecast.prepare(calls))
        return false;
    for (unsigned i = 0; i < forecast.count(); ++i) {
        const Branch& branch = forecast.branch(i);
        __int64 due[Resources] = {0};
        for (unsigned j = 0; j < branch.count; ++j) {
            const Effect& effect = branch.effects[j];
            if (effect.op == Resource && effect.amount < 0)
                due[effect.id] -= effect.amount;
        }
        for (int k = 0; k < Resources; ++k) {
            const int spare = due[k] >= wallet.resources[k] ? 0 : wallet.resources[k] - int(due[k]);
            amounts[k] = min(spare, amounts[k]);
        }
    }
    return true;
}

static void scheduled(Source source, int player, int heroId, const Facts& initial)
{
    std::vector<Call> calls;
    dayCalls(source, player, heroId, initial, calls);
    if (calls.empty())
        return;
    Wallet wallet;
    WorldOrder order(player, heroId, true);
    if (snapshotWallet(wallet, player) && order.prepare(calls, wallet))
        order.accept(calls, wallet);
}

void turn(int player, bool opening)
{
    const Source treasury = opening ? Income : ClosePlayer;
    const Source service = opening ? Service : CloseHero;
    if (!available(treasury) && !available(service) && !(opening && available(Training)))
        return;
    const MemoryActor seat = MemoryActor::forPlayer(player);
    if (!seat.current() || giCurPlayer != player)
        return;
    const int day = gpGame->get_current_turn();
    const Field stamp = opening ? RuleDawn : RuleDusk;
    const int before = read(stamp, player);
    Wallet wallet;
    Facts initial = {0};
    if (before >= day || !fitsState(before ? 0 : 1) || !snapshotDay(player, wallet, initial.day))
        return;
    // A level window may re-enter the turn path. Record this seat's
    // boundary first. Settlement precedes the common snapshot for grants.
    store(stamp, player, day);
    scheduled(treasury, player, -1, initial);
    if (!seat.current() || (!available(service) && !(opening && available(Training))) ||
        !snapshotDay(player, wallet, initial.day))
        return;
    std::vector<Facts> parties;
    std::vector<int> ids;
    int i;
    for (i = 0; i < kNumHeroes; ++i) {
        const hero* h = gpGame->GetHero(THeroID(i));
        if (h->playerOwner == player && h->id == i && snapshotHero(*h, initial)) {
            parties.push_back(initial);
            ids.push_back(i);
        }
    }
    for (i = 0; i < ids.size(); ++i) {
        if (!seat.current() || giCurPlayer != player || gpGame->get_current_turn() != day)
            return;
        scheduled(service, player, ids[i], parties[i]);
        if (opening && seat.current() && !gpGame->IsHuman(player))
            chooseTraining(*gpGame->GetHero(THeroID(ids[i])));
    }
}

Menu::~Menu()
{
    for (unsigned i = 0; i < m_orders.size(); ++i)
        delete m_orders[i];
}

void Menu::add(const Wallet& wallet, const Call& view)
{
    const Trigger& t = active()->triggers[view.trigger];
    const int choices = t.troopRate ? int(Creatures) : max(1, t.choiceCount);
    for (int i = 0; i < choices; ++i) {
        Call c = view;
        c.view.day.choice = i;
        c.view.day.quantity = 1;
        if (t.troopRate && !selectTroops(t, i, c))
            continue;
        std::vector<Call> calls(1, c);
        WorldOrder* order = new WorldOrder(m_player, m_hero);
        if (!order->prepare(calls, wallet, c.view.day.price, m_encounters)) {
            delete order;
            continue;
        }
        const int row = t.troopRate ? 0 : i;
        Option o(c.trigger, i, order->unit(), t.labels[row][0] ? t.labels[row] : "Continue");
        if (t.troopRate) {
            char prefix[32];
            sprintf(prefix, " %d ", order->quantity());
            o.label += prefix;
            o.label += GetArmyName(TCreatureType(i), order->quantity());
        }
        const Decision& offer = order->decision();
        if (offer.count() == 1) {
            ResourceDelta net;
            if (payment(wallet, offer.branch(0), c.view.day.price, net)) {
                std::string price = amountList(net.change, true);
                if (!price.empty())
                    o.label += "  (" + price + ")";
            }
        }
        m_options.push_back(o);
        m_orders.push_back(order);
    }
}

int Menu::display(const char* question) const
{
    return selectOption(question, m_options);
}

bool Menu::commit(int i, const Wallet& wallet, const Call& view)
{
    if (unsigned(i) >= m_orders.size() || option(i).index != view.trigger)
        return false;
    Call c = view;
    c.view.day.choice = option(i).choice;
    c.view.day.quantity = 1;
    const Trigger& t = active()->triggers[c.trigger];
    if (t.troopRate && !selectTroops(t, option(i).target, c))
        return false;
    return m_orders[i]->accept(std::vector<Call>(1, c), wallet, c.view.day.price, m_encounters);
}

}
}
