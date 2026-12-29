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

#include "mapcell.h"
#include "advmgr.h"
#include "cmbtmgr.h"
#include "era_creatures.h"
#include "era_rule_sites.h"
#include "era_rule_world.h"
#include "era_site_battle.h"

namespace Era {
namespace Rules {

struct Challenge;
static Challenge* s_challenge;

struct Challenge {
    const int id;
    const type_point point;
    const THeroID visitor;
    Outcome departure;
    Challenge(int n, const type_point& p, THeroID h) : id(n), point(p), visitor(h), departure(Loss)
    {
        s_challenge = this;
    }
    ~Challenge() { s_challenge = NULL; }
};

int encounter() { return s_challenge ? s_challenge->id : -1; }

// DoCombat clears the flags while returning to the map. Only take an
// accepted departure from the visitor's field. A quick estimate has none.
void battleExit(const type_point& point, const hero* attacker, bool retreated, bool surrendered)
{
    if (s_challenge && point == s_challenge->point && attacker && attacker->id == s_challenge->visitor)
        s_challenge->departure = retreated ? Retreat : surrendered ? Surrender : Loss;
}

void forgetSite(const type_point& p)
{
    const Api* api = active();
    if (api && p.is_valid())
        api->expire(api->session, Site, tile(p));
}

static bool attached(const Trigger& t, int type, int subtype, bool staged = false)
{
    return (t.staged != 0) == staged && t.object == type && (t.subtype < 0 || t.subtype == subtype);
}

// A title discloses no private quest, account or visit state.
static bool titleFor(char* text, int type, int subtype)
{
    const Api* api = active();
    if (!api)
        return false;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Visit || !attached(t, type, subtype))
            continue;
        strcpy(text, t.title);
        return true;
    }
    return false;
}

bool siteName(char* text, const NewmapCell& object)
{
    // Do not turn the undecided army into a shop. Its offer opens
    // after departure and dies before the hero can move again.
    return object.type != MONSTER && titleFor(text, object.type, object.objectIndex);
}

static bool opposition(int id, armyGroup& army, i32& worth, std::string* summary)
{
    const Api* api = active();
    if (!api || unsigned(id) >= api->encounterCount || !gpAdvManager)
        return false;
    const Encounter& battle = api->encounters[id];
    army.Initialize();
    __int64 value = 0;
    for (int j = 0; j < ArmySize && battle.creature[j] >= 0; ++j) {
        const int unit = battle.creature[j], size = battle.count[j];
        if (!ordinaryUnit(unit) || size <= 0 ||
            __int64(akCreatureTypeTraits[unit].hitPoints) * size > INT_MAX)
            return false;
        TCreatureType type = TCreatureType(unit);
        army.Add(type, size, j);
        if (army.armies[j] != unit || army.numTroops[j] != size)
            return false;
        value += __int64(akCreatureTypeTraits[unit].AI_value) * size;
        if (summary) {
            char n[32];
            sprintf(n, "%s%d ", j ? ", " : "Guards   ", size);
            *summary += n;
            *summary += GetArmyName(type, size);
        }
    }
    if (value <= 0 || value > INT_MAX)
        return false;
    worth = i32(value);
    return true;
}

// The same projected options feed the AI and the visitor's confirmation.
// Never spend anything to discover which patrol a random outcome contains.
static bool examine(const WorldOrder& order, const hero& who, const Wallet& wallet,
                    i32& value, std::string* prompt)
{
    const Decision& offer = order.decision();
    const int* bill = order.price();
    std::vector<std::string> captions;
    std::vector<double> chances;
    if (prompt)
        *prompt += order.terms();
    double expected = 0;
    const i32 friendly = who.heroArmy.get_AI_value();
    for (unsigned i = 0; i < offer.count(); ++i) {
        const Branch& b = offer.branch(i);
        ResourceDelta net;
        if (!payment(wallet, b, bill, net))
            return false;
        __int64 reward = 0;
        if (order.unit() >= 0) {
            const int type = order.unit();
            const int left = who.heroArmy.get_creature_total(TCreatureType(type)) - order.quantity();
            const int change = order.improvementPercent();
            const int unitWorth = akCreatureTypeTraits[type].AI_value;
            reward += __int64(left) * unitWorth / 100 * change - __int64(order.quantity()) * unitWorth;
        }
        for (int r = 0; r < Resources; ++r)
            reward += __int64(net.change[r]) * (r == GOLD ? 1 : r == WOOD || r == ORE ? 100 : 250);
        std::string detail;
        std::string* summary = prompt ? &detail : NULL;
        if (summary) {
            *summary += amountList(net.change, true);
            if (offer.count() > 1 && b.receipt)
                *summary += b.receipt;
        }
        for (unsigned j = 0; j < b.count; ++j) {
            const Effect& e = b.effects[j];
            if (e.op == Fight) {
                armyGroup guards;
                i32 worth;
                if (!opposition(e.id, guards, worth, summary))
                    return false;
                if (!summary && __int64(friendly) * 2 < __int64(worth) * 3)
                    return false;
                reward += 500 + worth / 5;
            } else if (e.op == Item) {
                reward += akArtifactTraits[e.id].m_cost;
                if (summary) {
                    *summary += "\n";
                    *summary += akArtifactTraits[e.id].m_name;
                }
            } else if (e.op != Resource) {
                const char* label;
                if (e.op == Recruit) {
                    reward += __int64(akCreatureTypeTraits[e.id].AI_value) * e.amount;
                    label = GetArmyName(TCreatureType(e.id), e.amount);
                } else if (e.op == Advance) {
                    static const char* const tracks[Tracks] = {
                        "experience", "levels", "companion credits", "practice",
                        "Attack", "Defense", "Spell Power", "Knowledge"
                    };
                    reward += __int64(e.amount) * (e.id == Xp ? 1 : 1000);
                    label = tracks[e.id];
                } else if (e.op == Pool) {
                    reward += __int64(e.amount) * (e.id == Mana ? 25 : 1);
                    label = e.id == Mana ? "spell points" : "movement";
                } else
                    return false;
                if (summary) {
                    char change[32];
                    sprintf(change, "\n%+d ", e.amount);
                    *summary += change;
                    *summary += label;
                }
            }
        }
        // Several outcomes can charge the same amount while leaving
        // different private records. List each visible consequence once.
        if (prompt) {
            unsigned k = 0;
            while (k < captions.size() && captions[k] != detail)
                ++k;
            if (k == captions.size()) {
                captions.push_back(detail);
                chances.push_back(0);
            }
            chances[k] += b.probability;
        }
        expected += b.probability * double(reward);
    }
    for (unsigned row = 0; row < captions.size(); ++row) {
        if (captions.size() > 1) {
            char odds[32];
            sprintf(odds, "\n%.2f%%  ", chances[row] * 100);
            *prompt += odds;
            if (captions[row].empty())
                *prompt += "No visible change";
        } else if (!captions[row].empty() && captions[row][0] != '\n')
            *prompt += "\n";
        *prompt += captions[row];
    }
    value = expected > INT_MAX ? INT_MAX : expected > 0 ? i32(expected) : 0;
    return true;
}

bool Menu::confirmChoice(int i, const hero& who, const Wallet& wallet, const std::string& heading) const
{
    if (!localTurn(m_player) || unsigned(i) >= m_orders.size() || !order(i).current())
        return false;
    const Trigger& t = active()->triggers[option(i).index];
    if (t.source == Training && order(i).unit() < 0 && offer(i).count() == 1 &&
        !offer(i).branch(0).count && amountList(price(i), false).empty())
        return true;
    std::string text = heading + "\n\n" + t.labels[t.troopRate ? 0 : option(i).choice];
    i32 value = 0;
    return examine(order(i), who, wallet, value, &text) && confirm(text + "\n\nContinue?");
}

static Call request(int index, const hero& h, const type_point& point, const Facts& initial)
{
    return invoice(index, h, tile(point), initial);
}

static bool options(Menu& menu, const hero& h, int type, int subtype, const type_point& point,
                    Wallet& wallet, int only = -1)
{
    Facts view = {0};
    const Api* api = active();
    if (!snapshotHero(h, view) || !snapshotDay(h.playerOwner, wallet, view.day))
        return false;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if ((only < 0 || int(i) == only) && t.source == Visit && attached(t, type, subtype) && eligible(t, view))
            menu.add(wallet, request(i, h, point, view));
    }
    return true;
}

static int best(const hero& h, const Wallet& wallet, const Menu& menu, i32& rating)
{
    int choice = -1;
    rating = 0;
    for (int i = 0; i < menu.size(); ++i) {
        i32 value;
        if (examine(menu.order(i), h, wallet, value, NULL) && value > rating) {
            choice = i;
            rating = value;
        }
    }
    return choice;
}

static bool teaches(int type)
{
    return type == SHRINE1 || type == SHRINE2 || type == SHRINE3;
}

bool siteValue(i32& value, const hero& visitor, const NewmapCell& object, const type_point& point)
{
    char name[96];
    if (!siteName(name, object))
        return false;
    value = 0;
    if (visitor.playerOwner != giCurPlayer || unsigned(visitor.id) >= kNumHeroes ||
        gpGame->GetHero(visitor.id) != &visitor || gpGame->get_cell(point) != &object)
        return true;
    Wallet wallet;
    Menu menu(visitor.playerOwner, visitor.id, true);
    if (object.is_trigger && options(menu, visitor, object.type, object.objectIndex, point, wallet))
        best(visitor, wallet, menu, value);
    // The native service can still be worthwhile when an extra offer is unavailable.
    return (object.type != MAGIC_WELL && !teaches(object.type)) || value > 0;
}
// Resume the owner of the challenge once, after the accepted combat.
// No Luau call or game object pointer survives a battle or a retry.
static void finish(int binding, int encounter, int player, THeroID id, const type_point& point,
                   Outcome outcome, i32 worth, bool human, int species = -1, int count = 0)
{
    Facts view = {0};
    const hero* h = gpGame->GetHero(id);
    const bool present = h && h->playerOwner == player && snapshotHero(*h, view);
    view.day.day = gpGame->get_current_turn();
    view.outcome = outcome;
    view.worth = worth;
    view.difficulty = gpGame->sSetup.difficulty;
    const Api* api = active();
    if (unsigned(species) < Creatures && count > 0) {
        view.opposition[species] = count;
    } else if (unsigned(encounter) < api->encounterCount) {
        const Encounter& force = api->encounters[encounter];
        for (int slot = 0; slot < ArmySize; ++slot) {
            const int type = force.creature[slot];
            if (unsigned(type) < Creatures && force.count[slot] > 0) {
                if (force.count[slot] > INT_MAX - view.opposition[type])
                    return;
                view.opposition[type] += force.count[slot];
            }
        }
    }
    if (present) {
        double hp = 0;
        for (int unit = 0; unit < Creatures; ++unit)
            if (view.opposition[unit])
                hp += double(view.opposition[unit]) * akCreatureTypeTraits[unit].hitPoints;
        const double xp = hp * h->GetExperienceBonusFactor();
        const int room = INT_MAX - max(0, h->experience);
        view.experience = xp <= 0 ? 0 : xp >= room ? room : int(xp);
    }
    std::vector<Call> calls;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != EncounterEnd || (!present && (t.owner == Hero || t.owner == Companion)) ||
            !eligible(t, view))
            continue;
        if (species >= 0) {
            if (!attached(t, MONSTER, species))
                continue;
        } else if (t.object >= 0 || (t.encounter < 0 ? t.binding != binding : t.encounter != encounter))
            continue;
        Call c = delivery(i, player, id, tile(point), view);
        if (t.owner == Site)
            c.owner = tile(point);
        calls.push_back(c);
    }
    if (calls.empty())
        return;
    // Eliminating a player's last hero can close their treasury before
    // we return here. A site may still have to release its reservation
    // (for example a well's paid encounter). Only accept state changes
    // on the site itself, with no payout on any possible branch.
    if (outcome != Win && outcome != Peace && unsigned(player) < kNumPlayers && gpGame->playerDead[player]) {
        for (unsigned j = 0; j < calls.size(); ++j)
            if (api->triggers[calls[j].trigger].owner != Site)
                return;
        Decision release;
        if (!release.prepare(calls))
            return;
        for (unsigned k = 0; k < release.count(); ++k)
            if (release.branch(k).count)
                return;
        release.accept(calls);
        return;
    }
    Wallet wallet;
    WorldOrder order(player, present ? int(id) : -1);
    if (!snapshotWallet(wallet, player) || !order.prepare(calls, wallet) || !order.accept(calls, wallet))
        return;
    if (human && outcome == Win && order.current()) {
        Wallet after;
        if (!snapshotWallet(after, player))
            return;
        int change[Resources];
        for (int r = 0; r < Resources; ++r)
            change[r] = after.resources[r] - wallet.resources[r];
        std::string prize = amountList(change, true);
        if (!prize.empty())
            NormalDialog(("{Victory}\n\n" + prize).c_str(), NORMAL_DIALOG_DEFAULT);
    }
}

struct Location {
    type_point p;
    int type, subtype, instance;
    unsigned extra;
    bool trigger;
    Location(const NewmapCell& c, const type_point& site)
        : p(site), type(c.type), subtype(c.objectIndex), instance(c.object_type_index), extra(c.extraInfo),
          trigger(c.is_trigger != 0) {}

    bool present(THeroID visitor = eHeroNone) const
    {
        const NewmapCell& c = *gpGame->get_cell(p);
        if (c.objectIndex != subtype || int(c.object_type_index) != instance)
            return false;
        if (c.type == HERO && visitor != eHeroNone && c.GetHeroId() == visitor) {
            const hero& h = *gpGame->GetHero(visitor);
            return h.get_obscured_type() == type && h.get_obscured_trigger() &&
                   h.get_obscured_extra_info() == extra;
        }
        return c.type == type && (c.is_trigger != 0) == trigger && c.extraInfo == extra;
    }
};

static bool authorized(int player, bool human)
{
    return human ? localTurn(player) : giCurPlayer == player && !gpGame->IsHuman(player);
}

struct StagedFight {
    int id, binding;
    armyGroup guards;
    i32 worth;
};

// A staged visit has already selected a command. Resolve it without
// presenting the same service a second time on the ordinary site menu.
static bool command(hero& h, const type_point& point, const char* choice,
                    StagedFight* fight = NULL, bool inspect = false)
{
    const Api* api = active();
    Facts view = {0};
    Wallet wallet;
    if (!api || !snapshotHero(h,view) || !snapshotDay(h.playerOwner,wallet,view.day))
        return false;
    const NewmapCell& cell = *gpGame->get_cell(point);
    const int type = cell.type == HERO && cell.GetHeroId() == h.id ? h.get_obscured_type() : cell.type;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Visit || !attached(t, type, cell.objectIndex, true) || !eligible(t,view))
            continue;
        Call c = request(i,h,point,view);
        c.view.day.quantity = 1;
        int& row = c.view.day.choice;
        while (row < t.choiceCount && strcmp(t.choices[row],choice))
            ++row;
        if (row == t.choiceCount)
            return false;
        std::vector<Call> calls(1,c);
        WorldOrder order(h.playerOwner,h.id);
        if (!order.prepare(calls,wallet,c.view.day.price,fight != NULL || inspect))
            return false;
        if (inspect)
            return true;
        if (fight) {
            // Staged fights already have one chosen opponent. Validate
            // that army before committing any entry fee or reservation.
            const Decision& offer = order.decision();
            if (offer.count() != 1)
                return false;
            const Branch& branch = offer.branch(0);
            fight->id = -1;
            fight->binding = t.binding;
            for (unsigned j = 0; j < branch.count; ++j)
                if (branch.effects[j].op == Fight)
                    fight->id = branch.effects[j].id;
            if (!opposition(fight->id,fight->guards,fight->worth,NULL))
                return false;
        }
        return order.accept(calls,wallet,c.view.day.price,fight != NULL);
    }
    return false;
}

int takeCatch(hero& h, const type_point& point, bool generated)
{
    // A catch already paid for can be collected even with no movement.
    // The encounter stays pending until challenge() settles it.
    static const char* const catches[] = {"oddity","beast","chest","tunnel"};
    for (int i = 0; i < (generated ? 4 : 3); ++i)
        if (command(h,point,catches[i],NULL,i == 1))
            return (i+1)*10;
    return 0;
}

int fish(hero& h, const type_point& point, bool generated)
{
    if (!command(h,point,generated ? "explore" : "cast"))
        return 0;
    return takeCatch(h,point,generated);
}

bool challenge(hero& h, const type_point& point, bool human, const char* choice, int unit, int count)
{
    const unsigned session = generation();
    const THeroID id = h.id;
    const int player = h.playerOwner, day = gpGame->get_current_turn();
    const MemoryActor actor = MemoryActor::forHero(id,player);
    const Location site(*gpGame->get_cell(point),point);
    StagedFight battle;
    if (encounter() >= 0 || !actor.current() || !authorized(player,human) ||
        !command(h,point,choice,&battle))
        return false;
    // Only redistribute a matching single column into the prepared room.
    armyGroup& guards = battle.guards;
    if (guards.armies[0] == unit && guards.numTroops[0] == count && guards.numTroops[1] <= 0)
        spreadGuards(guards);
    Outcome result;
    int winner;
    {
        Challenge attached(battle.id,point,id);
        winner = gpAdvManager->DoCombat(point,&h,&h.heroArmy,NO_PLAYER,NULL,NULL,&guards);
        result = winner == COMBAT_WINNER_LEFT ? Win : attached.departure;
    }
    if (session != generation() || !actor.sameMap() || !site.present(id) ||
        day != gpGame->get_current_turn() ||
        (winner != COMBAT_WINNER_LEFT && winner != COMBAT_WINNER_RIGHT))
        return false;
    finish(battle.binding,battle.id,player,id,point,result,battle.worth,human);
    return result == Win && session == generation() && actor.sameMap() && site.present(id) &&
        MemoryActor::forHero(id,player).current();
}

static bool offer(hero& h, const NewmapCell& object, const type_point& point, bool human,
                  const char* name, int type, int subtype)
{
    const bool settled = type == MONSTER;
    const THeroID id = h.id;
    const int player = h.playerOwner;
    const unsigned session = generation();
    const MemoryActor actor = MemoryActor::forHero(id, player);
    const Location site(object, point);
    const type_point start = h.get_location();
    if (!actor.current() || !authorized(player, human) || gpGame->GetHero(id) != &h ||
        gpGame->get_cell(point) != &object || start.z != point.z || abs(start.x - point.x) > 1 ||
        abs(start.y - point.y) > 1 || encounter() >= 0)
        return true;
    const std::string title = std::string("{") + name + "}";
    // A paid draw can open a fresh choice. Ask at most once more at
    // this same binding, with new quotes made after the first commit.
    int resume = -1;
    unsigned previous = 0;
    for (int pass = 0; pass < 2; ++pass) {
        Wallet wallet;
        Menu menu(player, id, !settled);
        hero& visitor = *gpGame->GetHero(id);
        if (!options(menu, visitor, type, subtype, point, wallet, resume))
            return true;
        if (pass) {
            bool fresh = false;
            for (int j = 0; j < menu.size(); ++j)
                if (!(previous & (1u << menu.option(j).choice)))
                    fresh = true;
            if (!fresh)
                return true;
        }
        i32 value = 0;
        if (!menu.size()) {
            if (human && !settled && !teaches(type))
                NormalDialog((title + "\n\nNothing is available here for this hero.").c_str(), NORMAL_DIALOG_DEFAULT);
            return true;
        }
        int selected = human ? menu.display(title.c_str()) : best(visitor, wallet, menu, value);
        if (selected < 0 || session != generation() || !actor.current() || !site.present())
            return true;
        const int index = menu.option(selected).index;
        if (human && !menu.confirmChoice(selected, *gpGame->GetHero(id), wallet, title))
            return true;
        if (session != generation() || !actor.current() || !authorized(player, human) || !site.present())
            return true;
        hero& current = *gpGame->GetHero(id);
        Facts now = {0};
        const Trigger& t = active()->triggers[index];
        const int binding = t.binding;
        if (!pass && !settled && !t.troopRate && t.choiceCount > 1) {
            resume = index;
            for (int j = 0; j < menu.size(); ++j)
                if (menu.option(j).index == index)
                    previous |= 1u << menu.option(j).choice;
        }
        if (current.get_location() != start || !snapshotHero(current, now) || !eligible(t, now) ||
            !snapshotDay(player, wallet, now.day) || !gpAdvManager ||
            !menu.commit(selected, wallet, request(index, current, point, now)))
            return true;
        const int fight = menu.encounter(selected);
        if (session != generation() || !actor.current() || !site.present() || !authorized(player, human) ||
            gpGame->get_current_turn() != now.day.day || gpGame->GetHero(id)->get_location() != start)
            return true;
        if (fight < 0) {
            if (resume < 0)
                return true;
            continue;
        }
        armyGroup guards;
        i32 worth;
        if (!opposition(fight, guards, worth, NULL))
            return true;
        int winner;
        Outcome result;
        {
            Challenge challenge(fight, point, id);
            winner = gpAdvManager->DoCombat(point, &current, &current.heroArmy, NO_PLAYER, NULL, NULL, &guards);
            result = winner == COMBAT_WINNER_LEFT ? Win : challenge.departure;
        }
        if (session != generation() || !actor.sameMap() || !site.present(id) ||
            gpGame->get_current_turn() != now.day.day ||
            (winner != COMBAT_WINNER_LEFT && winner != COMBAT_WINNER_RIGHT))
            return true;
        finish(binding, fight, player, id, point, result, worth, human);
        if (human && result == Win && session == generation() && actor.sameMap() &&
            site.present(id) && authorized(player, human)) {
            const hero& survivor = *gpGame->GetHero(id);
            Menu more(player, id, true);
            if (survivor.playerOwner == player && survivor.get_location() == start &&
                options(more, survivor, type, subtype, point, wallet, index) && more.size()) {
                std::string next = title + "\n\nRevisit this site to continue.\n";
                for (int row = 0; row < more.size() && row < 3; ++row)
                    next += "\n" + more.option(row).label;
                if (more.size() > 3)
                    next += "\n...";
                NormalDialog(next.c_str(), NORMAL_DIALOG_DEFAULT);
            }
        }
        return true;
    }
    return true;
}

bool visit(hero& h, const NewmapCell& object, const type_point& point, bool human)
{
    char name[96];
    if (!object.is_trigger || !siteName(name, object))
        return false;
    return offer(h, object, point, human, name, object.type, object.objectIndex);
}

void cleared(hero& h, const type_point& point, bool human, int species, int number, bool peaceful)
{
    if (!available(EncounterEnd) || !ordinaryUnit(species) || number <= 0 ||
        !authorized(h.playerOwner, human) || !point.is_valid())
        return;
    const __int64 worth = __int64(number) * akCreatureTypeTraits[species].cost[GOLD];
    if (worth < 0 || worth > INT_MAX)
        return;
    const unsigned session = generation();
    const THeroID id = h.id;
    const int player = h.playerOwner;
    const MemoryActor actor = MemoryActor::forHero(id, player);
    const Location site(*gpGame->get_cell(point), point);
    finish(-1, -1, player, id, point, peaceful ? Peace : Win, i32(worth), human, species, number);
    char title[96];
    if (session == generation() && actor.current() && site.present() && titleFor(title, MONSTER, species))
        offer(*gpGame->GetHero(id), *gpGame->get_cell(point), point, human, title, MONSTER, species);
    if (session == generation() && actor.sameMap() && site.present())
        forgetSite(point);
}

}
}
