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
#include "era_creatures.h"
#include "era_rule_world.h"

namespace Era {
namespace Rules {

struct HeroOrder::Change {
    ResourceDelta balance;
    PendingArmy troops;
    int mana, movement;
    int awards[Tracks];

    Change() : mana(0), movement(0)
    {
        memset(awards, 0, sizeof(awards));
    }

    bool muster(const hero& h, const __int64* count)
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
            if (dest < 0)
                continue;
            kind[dest] = type;
            heads[dest] += int(count[type]);
        }
        for (i = 0; i < ArmySize; ++i) {
            if (heads[i] == slots[i].count)
                continue;
            edit[i].unit = kind[i];
            edit[i].count = heads[i];
            if (!slots[i].count)
                edit[i].kind = VisitUnitRecruit;
            else {
                edit[i].kind = VisitUnitAdjust;
                edit[i].count -= slots[i].count;
            }
        }
        return troops.prepare(h.id, h.playerOwner, slots, edit);
    }

    bool project(const Wallet& wallet, const hero& h, const Branch& branch)
    {
        if (!payment(wallet, branch, balance))
            return false;
        __int64 recruits[Creatures] = {0};
        __int64 pools[2] = {0};
        bool joined = false;
        for (unsigned i = 0; i < branch.count; ++i) {
            const Effect& e = branch.effects[i];
            switch (e.op) {
            case Resource:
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
        if (joined && !muster(h, recruits))
            return false;
        const __int64 mp = h.mana + pools[Mana];
        const __int64 steps = h.currMobility + pools[Movement];
        if ((pools[Mana] && (mp < 0 || mp > SHRT_MAX)) ||
            (pools[Movement] && (steps < 0 || steps > INT_MAX)))
            return false;
        mana = int(mp);
        movement = int(steps);
        int extra = walletRows(wallet, balance);
        if (awards[Credit] && !read(RuleCredits, h.id))
            ++extra;
        if (awards[Practice] && !read(RulePractice, h.id))
            ++extra;
        return fitsState(extra);
    }

    void publish(const Wallet& wallet, hero& h)
    {
        applyChange(wallet, balance);
        h.mana = short(mana);
        h.currMobility = movement;
        troops.apply();
        award(h, awards);
    }
};

HeroOrder::HeroOrder(int player, int heroId)
    : m_actor(MemoryActor::forHero(heroId, player)), m_player(player), m_hero(heroId) {}

bool HeroOrder::check(Change* changes, const Wallet& wallet) const
{
    if (!m_decision.current() || !m_actor.current() || wallet.player != m_player)
        return false;
    const hero& h = *gpGame->GetHero(THeroID(m_hero));
    for (unsigned i = 0; i < m_decision.count(); ++i)
        if (!changes[i].project(wallet, h, m_decision.branch(i)))
            return false;
    return true;
}

bool HeroOrder::carryOut(const std::vector<Call>& calls, const Wallet& wallet)
{
    if (!m_actor.current() || !m_decision.prepare(calls))
        return false;
    Change* choices = new Change[m_decision.count()];
    const Branch* result = check(choices, wallet) ? m_decision.accept(calls) : NULL;
    if (result)
        choices[result - &m_decision.branch(0)].publish(wallet, *gpGame->GetHero(THeroID(m_hero)));
    delete[] choices;
    return result != NULL;
}

static void scheduled(Source source, int player, int heroId, const Facts& initial)
{
    const Api* api = active();
    const Controller controller = gpGame->IsHuman(player) ? HumanController : ComputerController;
    std::vector<Call> calls;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source == source && (t.controller == EitherController || t.controller == controller) &&
            eligible(t, initial))
            calls.push_back(delivery(i, player, heroId, heroId, initial));
    }
    Wallet wallet;
    HeroOrder order(player, heroId);
    if (!calls.empty() && snapshotWallet(wallet, player))
        order.carryOut(calls, wallet);
}

void turn(int player, bool opening)
{
    const Source service = opening ? Service : CloseHero;
    if (!available(service) && !(opening && available(Training)))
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
    // boundary first. All heroes begin with the same common snapshot.
    store(stamp, player, day);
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
    for (unsigned i = 0; i < m_offers.size(); ++i)
        delete m_offers[i];
}

Call Menu::chosen(const Call& view, int choice)
{
    Call c = view;
    c.view.day.choice = choice;
    return c;
}

void Menu::add(const Call& view)
{
    const Trigger& t = active()->triggers[view.trigger];
    for (int i = 0; i < max(1, t.choiceCount); ++i) {
        Decision* offer = new Decision;
        if (!offer->prepare(std::vector<Call>(1, chosen(view, i)))) {
            delete offer;
            continue;
        }
        m_options.push_back(Option(view.trigger, i, -1, t.labels[i]));
        m_offers.push_back(offer);
    }
}

bool Menu::commit(int i, const Call& view)
{
    return unsigned(i) < m_offers.size() && option(i).index == view.trigger &&
        m_offers[i]->accept(std::vector<Call>(1, chosen(view, option(i).choice))) != NULL;
}

}
}
