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
#include "era_skills.h"
#include "era_window.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "era_market.h"
#include "era_town.h"
#include "era_demolition.h"
#include "castle.h"

namespace Era {
namespace Rules {

static bool canOrder(const town& site, bool computer)
{
    const int player = site.playerOwner;
    return unsigned(player) < kNumPlayers && player == giCurPlayer &&
           (computer ? !gpGame->IsHuman(player) : localTurn(player)) &&
           unsigned(site.id) < gpGame->townPool.size() && &gpGame->townPool[site.id] == &site &&
           unsigned(site.townType) < kNumTownTypes && site.HasBuilding(MARKETPLACE_ID, true) &&
           !needsRestoration(site);
}

// Only ordinary, priced projects. A Grail, a boat, a replacement hall
// and add-on structures brought by a dwelling have other prerequisites.
static bool cost(const town& site, int id, DayView& day)
{
    if (unsigned(id) >= MAX_BUILDING_TYPE || (id > BLACKSMITH_ID && id < DWELLING_0_ID) ||
        id == DOCK_ID || site.HasBuilding(id, true) || !site.can_build(short(id)))
        return false;
    if (id == HALL_CAPITOL_ID) {
        const __int64 needed = gHierarchyMask[site.townType][id];
        if ((site.get_building_mask() & needed) != needed)
            return false;
    }
    site.get_build_cost(type_building_id(id), day.price);
    bool shortfall = false;
    for (int i = 0; i < Resources; ++i) {
        if (day.price[i] < 0)
            return false;
        if (day.price[i] > day.funds[i])
            shortfall = true;
    }
    return shortfall;
}

// Keep no town or trigger reference across a dialog. Taking a fresh
// snapshot also checks the daily construction slot and a competing
// Capitol in another town of the same player.
class Order {
    Decision m_decision;
    const MemoryActor m_actor;
    const int m_town, m_faction, m_day, m_owner;
    const bool m_ai;
    const __int64 m_buildings;
    const Option m_option;
    const int m_quantity;

    bool read(std::vector<Call>& calls, Wallet& wallet) const
    {
        if (!m_decision.current() || !m_actor.current() ||
            unsigned(m_option.index) >= active()->triggerCount || m_day != gpGame->get_current_turn())
            return false;
        const town& site = gpGame->townPool[m_town];
        const Trigger& t = active()->triggers[m_option.index];
        Facts view = {0};
        if (!canOrder(site, m_ai) || site.townType != m_faction ||
            site.get_building_mask() != m_buildings || !snapshotDay(m_owner, wallet, view.day))
            return false;
        if (m_option.target >= 0) {
            if (t.source != Project || !cost(site, m_option.target, view.day))
                return false;
        } else {
            if (t.source != Market || m_ai)
                return false;
            memcpy(view.day.price, t.bill, sizeof(t.bill));
        }
        view.day.choice = m_option.choice;
        view.day.quantity = m_quantity;
        calls.push_back(delivery(m_option.index, m_owner, -1, m_town, view));
        return true;
    }

    bool project(const Wallet& wallet, const DayView& day, const Branch& b, ResourceDelta& change) const
    {
        for (unsigned i = 0; i < b.count; ++i)
            if (b.effects[i].op != Resource)
                return false;
        if (!payment(wallet, b, day.price, change))
            return false;
        // A financed building must cover the exact shortfall. No cash
        // advance or unrelated resource transfer can piggyback on it.
        if (m_option.target >= 0)
            for (int j = 0; j < Resources; ++j)
                if (change.change[j] != -min(day.funds[j], day.price[j]))
                    return false;
        return true;
    }

    bool offered(const std::vector<Call>& calls, const Wallet& wallet) const
    {
        Decision preview;
        ResourceDelta change;
        if (!preview.prepare(calls) || !preview.count())
            return false;
        for (unsigned i = 0; i < preview.count(); ++i)
            if (!project(wallet, calls[0].view.day, preview.branch(i), change))
                return false;
        return true;
    }
public:
    Order(const town& site, const Option& option, int quantity, bool computer)
        : m_actor(MemoryActor::forTown(site.id, site.playerOwner)),
          m_town(site.id), m_faction(site.townType), m_day(gpGame->get_current_turn()),
          m_owner(site.playerOwner), m_ai(computer), m_buildings(site.get_building_mask()),
          m_option(option), m_quantity(quantity) {}

    // A quantity range quotes consecutive lots beginning at its lower
    // bound. Probe one snapshot for the largest affordable lot.
    int quantityLimit(int high) const
    {
        std::vector<Call> calls;
        Wallet wallet;
        if (!read(calls,wallet) || !offered(calls,wallet))
            return 0;
        int low = m_quantity;
        // Most material loans are small and a payoff has one exact price.
        // Find an upper bound before narrowing the interval.
        while (low < high) {
            const int next = low > high/2 ? high : 2*low;
            calls[0].view.day.quantity = next;
            if (!offered(calls,wallet)) {
                high = next-1;
                break;
            }
            low = next;
        }
        while (low < high) {
            const int amount = low + (high-low+1)/2;
            calls[0].view.day.quantity = amount;
            if (offered(calls,wallet))
                low = amount;
            else
                high = amount-1;
        }
        return low;
    }

    bool quote(std::string* message = NULL)
    {
        std::vector<Call> calls;
        Wallet wallet;
        if (!read(calls, wallet) || !m_decision.prepare(calls))
            return false;
        const DayView& day = calls.front().view.day;
        std::string info = "{" + m_option.label + "}\n";
        const std::string cost = amountList(day.price, false);
        if (!cost.empty())
            info += "\nPrice  " + cost + "\n";
        for (unsigned i = 0; i < m_decision.count(); ++i) {
            const Branch& b = m_decision.branch(i);
            ResourceDelta change;
            if (!project(wallet, day, b, change))
                return false;
            if (!message)
                continue;
            if (m_decision.count() > 1) {
                char chance[32];
                sprintf(chance, "\n%.2f%%  ", b.probability * 100.0);
                info += chance;
            }
            if (m_option.target >= 0) {
                int credit[Resources];
                for (int j = 0; j < Resources; ++j)
                    credit[j] = change.change[j] + day.price[j];
                info += "\nFinance  " + amountList(credit, false);
            }
            const std::string net = amountList(change.change, true);
            if (!net.empty())
                info += "\nTreasury  " + net;
            if (b.receipt[0]) {
                info += "\n\n{After this order}";
                info += b.receipt;
            }
        }
        if (message)
            *message = info + "\n\nAccept?";
        return true;
    }

    bool sign()
    {
        std::vector<Call> calls;
        Wallet wallet;
        if (!read(calls, wallet))
            return false;
        std::vector<ResourceDelta> changes(m_decision.count());
        for (unsigned i = 0; i < m_decision.count(); ++i)
            if (!project(wallet, calls[0].view.day, m_decision.branch(i), changes[i]))
                return false;
        const Branch* signedOrder = m_decision.accept(calls);
        if (!signedOrder)
            return false;
        applyChange(wallet, changes[signedOrder - &m_decision.branch(0)]);
        if (m_option.target >= 0)
            gpGame->townPool[m_town].finishBuildingPurchase(type_building_id(m_option.target));
        else
            refreshTown();
        return true;
    }
};

// A marketplace may have several independent transfer menus. A row is
// always bound to its own listener, terms and list of eligible recipients.
struct TreasuryMenu {
    Listener source;
    MarketOrders orders;
};

static bool funded(const MarketLot& lot, const Wallet& donor, bool mithril)
{
    if (!lot.label[0] || lot.maximum < 1 || (lot.maximum > 1 && !lot.question[0]))
        return false;
    bool any = false;
    for (int i = 0; i < Resources; ++i) {
        if (!lot.amounts[i])
            continue;
        if (lot.amounts[i] < 0 || (i == NUM_RESOURCES && !mithril) ||
            __int64(lot.amounts[i]) * lot.maximum > donor.resources[i])
            return false;
        any = true;
    }
    return any;
}

static void transferOffers(const town& site, Wallet& wallet, std::vector<TreasuryMenu>& menus,
                           std::vector<Option>& options)
{
    if (!handles(onTownNote) || !snapshotWallet(wallet, site.playerOwner))
        return;
    TownNote e = {MarketplaceRemark, site.id, site.playerOwner};
    e.wallet = wallet;
    e.mithril = hasMithril();
    for (int player = 0; player < kNumPlayers; ++player)
        e.active[player] = !gpGame->playerDead[player];
    for (int id = 0; id < Resources; ++id) {
        const char* name = id == NUM_RESOURCES ? "Mithril" : gResourceNames[id];
        strncpy(e.resources[id], name, sizeof(e.resources[id]) - 1);
    }
    Listener who;
    for (bool more = firstListener(onTownNote, who); more; more = nextListener(who)) {
        TownNoteResult r = {{0}};
        if (!emitOne(who, e, r) || !r.orders.count)
            continue;
        bool valid = r.orders.prompt[0] != 0, recipient = false;
        for (int p = 0; p < kNumPlayers; ++p)
            if (r.orders.recipient[p]) {
                valid = valid && e.active[p] && p != e.owner;
                recipient = true;
            }
        int i;
        for (i = 0; valid && i < r.orders.count; ++i)
            valid = funded(r.orders.rows[i], wallet, e.mithril != 0);
        if (!valid || !recipient) {
            rejectRequest(who, "invalid marketplace transfer terms or recipients");
            continue;
        }
        TreasuryMenu menu;
        menu.source = who;
        menu.orders = r.orders;
        const int index = int(menus.size());
        menus.push_back(menu);
        for (i = 0; i < menu.orders.count; ++i)
            options.push_back(Option(-1, i, index, menu.orders.rows[i].label));
    }
}

static bool canSend(const MemoryActor& actor, const Listener& source, int id, int day, const Wallet& donor)
{
    Wallet live;
    return actor.current() && activeListener(source) && localTurn(donor.player) &&
           gpGame->get_current_turn() == day && canOrder(gpGame->townPool[id],false) &&
           snapshotWallet(live,donor.player) &&
           !memcmp(live.resources,donor.resources,sizeof(live.resources));
}

static int selectRecipient(const MarketOrders& orders, int sender)
{
    int players[kNumPlayers], count = 0;
    Box box;
    beginBox(box, BoxChooseOrCancel, orders.prompt);
    box.wide = true;
    for (int player = 0; player < kNumPlayers; ++player)
        if (player != sender && orders.recipient[player] && !gpGame->playerDead[player]) {
            boxPicture(box, RES_COLOR, player);
            players[count++] = player;
        }
    const int choice = count ? showBox(box) : 0;
    return choice > 0 && choice <= count ? players[choice - 1] : -1;
}

// A gift has two principals. Keep it outside a single player's rule
// effects, and authorize both sides against the same confirmed bundle.
static void sendGift(int id, const TreasuryMenu& menu, int row, const Wallet& wallet)
{
    const int owner = wallet.player, day = gpGame->get_current_turn();
    const MemoryActor actor = MemoryActor::forTown(id,owner);
    if (!canSend(actor,menu.source,id,day,wallet))
        return;
    const MarketLot& lot = menu.orders.rows[row];
    const int quantity = lot.question[0] ?
        boundedInput(lot.title[0] ? lot.title : lot.label, lot.question, 1, lot.maximum) : 1;
    if (quantity < 1 || quantity > lot.maximum || !canSend(actor,menu.source,id,day,wallet))
        return;
    int amount[Resources];
    // The full lot limit was checked against this same wallet in wide integers.
    for (int i = 0; i < Resources; ++i)
        amount[i] = quantity * lot.amounts[i];
    const int to = selectRecipient(menu.orders, owner);
    Wallet recipient;
    if (to < 0 || !canSend(actor,menu.source,id,day,wallet) || !snapshotWallet(recipient,to))
        return;
    ResourceDelta debit, credit;
    if (!canTransfer(wallet,recipient,amount,debit,credit)) {
        if (menu.orders.full[0])
            NormalDialog(menu.orders.full,NORMAL_DIALOG_DEFAULT);
        return;
    }
    const std::string offer = "Send " + amountList(amount,false) + " to " + gpGame->GetPlayerName(to) + "?";
    if (!confirm(offer) || !canSend(actor,menu.source,id,day,wallet) ||
        !canTransfer(wallet,recipient,amount,debit,credit) ||
        !fitsState(walletRows(wallet,debit) + walletRows(recipient,credit)))
        return;
    applyChange(wallet,debit);
    applyChange(recipient,credit);
    refreshTown();
}

void marketplace(town& site)
{
    if (active() && unsigned(site.playerOwner) < kNumPlayers && localTurn(site.playerOwner) &&
        !site.HasBuilding(MARKETPLACE_ID,true)) {
        NormalDialog("Build a Marketplace here to use these services.",NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (!active() || !canOrder(site, false))
        return;
    const MemoryActor actor = MemoryActor::forTown(site.id, site.playerOwner);
    const int id = site.id, day = gpGame->get_current_turn(), faction = site.townType;
    const unsigned session = generation();
    if (!actor.current())
        return;
    std::vector<Option> options;
    const Api* api = active();
    Wallet wallet;
    std::vector<TreasuryMenu> menus;
    transferOffers(site, wallet, menus, options);
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Market && t.source != Project)
            continue;
        for (int c = 0; c < max(1, t.choiceCount); ++c) {
            if (t.source == Market) {
                Option offer(i,c,-1,t.labels[c]);
                Order preview(site,offer,t.low,false);
                if (preview.quote())
                    options.push_back(offer);
            } else {
                for (int building = 0; building < MAX_BUILDING_TYPE; ++building) {
                    Option o(i, c, building, t.labels[c]);
                    Order test(site, o, 1, false);
                    if (test.quote()) {
                        o.label += " - ";
                        o.label += GetBuildingName(site.GetTownType(), building);
                        options.push_back(o);
                    }
                }
            }
        }
    }
    std::string title = "Marketplace";
    for (unsigned j = 0; j < api->triggerCount; ++j) {
        char account[513];
        if (api->triggers[j].source == Market && api->describe(api->session, j, site.playerOwner,
                                                              account, sizeof(account)))
            title += account;
    }
    if (options.empty()) {
        title += "\n\nNo orders are available with your current resources and credit.";
        NormalDialog(title.c_str(),NORMAL_DIALOG_DEFAULT);
        return;
    }
    const int pick = selectOption(title.c_str(), options);
    if (pick < 0 || !actor.current() || generation() != session)
        return;
    const Option& row = options[pick];
    if (row.index < 0) {
        if (day == gpGame->get_current_turn() && canOrder(gpGame->townPool[id],false))
            sendGift(id,menus[row.target],row.choice,wallet);
        return;
    }
    const Trigger& selected = active()->triggers[row.index];
    const int low = selected.low;
    int high = selected.high;
    if (high > low) {
        Order preview(gpGame->townPool[id],row,low,false);
        high = preview.quantityLimit(high);
        if (high < low)
            return;
    }
    char prompt[96];
    sprintf(prompt,"How much? Choose an amount from %d to %d.",low,high);
    const int quantity = low == high ? low : boundedInput(row.label.c_str(), prompt, low, high);
    if (quantity < low || !actor.current() || generation() != session || gpGame->get_current_turn() != day ||
        gpGame->townPool[id].townType != faction || !canOrder(gpGame->townPool[id], false))
        return;
    Order order(gpGame->townPool[id], row, quantity, false);
    std::string message;
    if (!order.quote(&message)) {
        NormalDialog("The marketplace cannot offer those terms.", NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (confirm(message))
        order.sign();
}
}

//   163       227
//    +---------+ 408
//    |  gold   |
//    +---------+ 433
//    |  +1000  |      the income, a part of the screen of its own
bool overIncome(int x, int y)
{
    return x >= 163 && x < 227 && y >= 408 && y < 433;
}

bool financeProject(town& site, int building)
{
    using namespace Rules;
    if (!available(Project) || !canOrder(site, true))
        return false;
    const Api* api = active();
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Project)
            continue;
        for (int j = 0; j < max(1, t.choiceCount); ++j) {
            Order order(site, Option(i, j, building, t.labels[j]), 1, true);
            if (order.quote())
                return order.sign();
        }
    }
    return false;
}

}
