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
#include "era.h"
#include "era_options.h"
#include "era_bank.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool notice(const char* body, bool confirm)
{
    NormalDialog(body, confirm ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                 -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

static const char* label(int resource)
{
    return resource == NUM_RESOURCES ? "Mithril" : gResourceNames[resource];
}

static int balance(int owner, int resource)
{
    return resource == NUM_RESOURCES ? read(Mithril, owner) : gpGame->player[owner].resources[resource];
}

static void change(int owner, int resource, int delta)
{
    if (resource == NUM_RESOURCES)
        store(Mithril, owner, read(Mithril, owner) + delta);
    else
        gpGame->player[owner].resources[resource] += delta;
}

static void notifyRate(int resource, int before, int after)
{
    char text[240];
    sprintf(text, "The bank has changed your rate for %.60s from %d.%d%% to %d.%d%%.",
            label(resource), 100 / before, 1000 / before % 10, 100 / after, 1000 / after % 10);
    notice(text, false);
}

// A player has seven separate ledgers. Re-evaluate the size of each
// credit line after collection without clearing any outstanding terms.
static bool limits(int owner)
{
    CreditLimit e = { gpGame->get_current_turn(), gpGame->sSetup.difficulty };
    int i;
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        const town& home = gpGame->townPool[i];
        if (home.playerOwner != owner || home.townType < 0 || home.townType >= kNumTownTypes)
            continue;
        if (home.HasBuilding(MARKETPLACE_SILO_ID, false))
            ++e.silos[home.townType];
        for (int j = 0; j < 4; ++j)
            if (home.HasBuilding(HALL_VILLAGE_ID + j, false))
                ++e.halls[j];
        if (home.HasBuilding(HOLY_GRAIL_ID, false))
            ++e.grails;
    }
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        const mine& site = gpGame->minePool[i];
        if (site.playerOwner == owner && site.type >= 0 && site.type < NUM_RESOURCES)
            ++e.mines[site.type];
    }
    const playerData& p = gpGame->player[owner];
    for (i = 0; i < p.numHeroes; ++i) {
        const hero* who = gpGame->GetHero(p.heroes[i]);
        const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
        if (a.m_type == eHeroAbilityResource && a.m_subject >= 0 && a.m_subject < NUM_RESOURCES)
            ++e.producers[a.m_subject];
        e.estates += who->SSLevel[eSecSkillEstates];
        for (int slot = 0; slot < kNumArtifactSlots + HERO_BACKPACK_CAPACITY; ++slot) {
            int id = slot < kNumArtifactSlots ? who->get_artifact(TArtifactSlot(slot)).type :
                                               who->get_backpack(slot - kNumArtifactSlots).type;
            if (id >= 109 && id <= 117)
                ++e.items[id - 109];
            if (id == 140)
                ++e.items[9];
        }
    }
    CreditLimitResult r = {{0}};
    r.divisor = 1;
    if (!emit(e, r))
        return false;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        int id = owner * NUM_RESOURCES + i;
        store(Credit, id, r.limit[i]);
        if (read(Interest, id) <= 0)
            store(Interest, id, r.divisor);
    }
    return true;
}

static bool account(int owner, int resource, int amount, bool collect, LendingResult& r)
{
    if (owner < 0 || owner >= kNumPlayers || resource < 0 || resource > NUM_RESOURCES || amount < 0)
        return false;
    Lending e = { collect ? 1 : 0, gpGame->get_current_turn(), resource,
                  balance(owner, resource), read(LoanDebt, owner), amount };
    return emit(e, r);
}

bool borrow(int owner, int resource, int amount)
{
    LendingResult r = {0};
    if (!smallLoans() || !amount || !account(owner, resource, amount, false, r) ||
        read(LoanDebt, owner) || r.receive != amount || r.debt < amount ||
        amount > INT_MAX - balance(owner, resource))
        return false;
    change(owner, resource, r.receive);
    store(LoanResource, owner, resource + 1);
    store(LoanDebt, owner, r.debt);
    return true;
}

void bankMorning(int owner, bool announce)
{
    announce = announce && showMessage(owner,LoanNotice);
    if ((!bank() && !smallLoans()) || owner < 0 || owner >= kNumPlayers || !gpGame->IsHuman(owner))
        return;
    int today = gpGame->get_current_turn();
    if (read(BankDate, owner) == today)
        return;
    if (bank()) {
        for (int i = 0; i < NUM_RESOURCES; ++i) {
            int id = owner * NUM_RESOURCES + i;
            int debt = read(Debt, id);
            if (!debt)
                continue;
            Installment e = { i, debt, read(DailyDue, id), read(Interest, id),
                              balance(owner, i), balance(owner, GOLD) };
            InstallmentResult r = { 0, 0, e.divisor };
            if (!emit(e, r) || r.pay > e.stock || r.pay > debt ||
                r.penalty > e.gold - (i == GOLD ? r.pay : 0))
                continue;
            change(owner, i, -r.pay);
            change(owner, GOLD, -r.penalty);
            store(Debt, id, debt - r.pay);
            if (debt == r.pay)
                store(DailyDue, id, 0);
            store(Interest, id, r.divisor);
            if (announce && e.divisor != r.divisor)
                notifyRate(i, e.divisor, r.divisor);
        }
        limits(owner);
    } else if (read(LoanDebt, owner)) {
        int kind = read(LoanResource, owner) - 1;
        LendingResult r = {0};
        if (account(owner, kind, 0, true, r) && r.pay && r.pay <= balance(owner, kind) &&
            read(LoanDebt, owner) - r.pay == r.debt) {
            change(owner, kind, -r.pay);
            store(LoanDebt, owner, r.debt);
            if (!r.debt)
                store(LoanResource, owner, 0);
            if (announce) {
                char text[192];
                sprintf(text, "The bank collected %d %.48s. Outstanding debt is %d.",
                        r.pay, label(kind), r.debt);
                notice(text, false);
            }
        }
    }
    store(BankDate, owner, today);
}

enum Product { CashLoan, BuildingLoan, EmergencyLoan, EarlyPayment };
static bool quote(int owner, int kind, int resource, int offer, int cost, LoanResult& r)
{
    if (!bank() || owner < 0 || owner >= kNumPlayers || resource < 0 || resource >= NUM_RESOURCES)
        return false;
    int key = owner * NUM_RESOURCES + resource;
    Loan e = { kind, resource, offer, read(Credit, key), balance(owner, resource),
               read(Debt, key), cost, read(Interest, key) };
    r.divisor = e.divisor;
    if (!emit(e, r))
        return false;
    if (kind == EarlyPayment)
        return r.repay > 0 && r.repay == e.debt && r.repay <= e.stock &&
               !r.receive && !r.owe && !r.daily;
    return !r.repay && r.receive > 0 && r.owe >= r.receive && r.daily &&
           r.receive <= INT_MAX - e.stock && r.owe <= INT_MAX - e.debt &&
           r.daily <= INT_MAX - read(DailyDue, key);
}

static void disburse(int owner, int resource, const LoanResult& r)
{
    int key = owner * NUM_RESOURCES + resource;
    change(owner, resource, r.receive);
    store(Debt, key, read(Debt, key) + r.owe);
    store(DailyDue, key, read(DailyDue, key) + r.daily);
}

bool advance(int owner, int resource, int offer, bool emergency, bool ask)
{
    LoanResult r = {0};
    if (!quote(owner, emergency ? EmergencyLoan : CashLoan, resource, offer, 0, r))
        return false;
    if (ask) {
        char text[240];
        sprintf(text, "Borrow %d %.48s? Repay %d in installments of %d per day.",
                r.receive, label(resource), r.owe, r.daily);
        if (!notice(text, true))
            return false;
    }
    disburse(owner, resource, r);
    return true;
}

bool settle(int owner, int resource, bool ask)
{
    LoanResult r = {0};
    if (!quote(owner, EarlyPayment, resource, 0, 0, r))
        return false;
    int key = owner * NUM_RESOURCES + resource;
    if (ask) {
        char text[192];
        sprintf(text, "Pay off your entire debt of %d %.48s?", r.repay, label(resource));
        if (!notice(text, true))
            return false;
    }
    change(owner, resource, -r.repay);
    store(Debt, key, 0);
    store(DailyDue, key, 0);
    if (ask && r.divisor != read(Interest, key))
        notifyRate(resource, read(Interest, key), r.divisor);
    store(Interest, key, r.divisor);
    return true;
}

// Check every resource before posting a transfer, including Mithril.
bool remit(int from, int to, int resource, int amount)
{
    if (!transfers() || from < 0 || from >= kNumPlayers || to < 0 || to >= kNumPlayers ||
        gpGame->playerDead[from] || gpGame->playerDead[to] || from == to ||
        resource < -1 || resource > NUM_RESOURCES || (resource >= 0 && amount <= 0))
        return false;
    int values[NUM_RESOURCES + 1] = {0};
    int i;
    for (i = 0; i <= NUM_RESOURCES; ++i) {
        if (resource >= 0 && resource != i)
            continue;
        int held = balance(from, i);
        if (!held && resource < 0)
            continue;
        Lending e = { 2, gpGame->get_current_turn(), i, held, 0, resource < 0 ? held : amount };
        LendingResult r = {0};
        if (!emit(e, r) || r.send != e.amount || r.send > held || balance(to, i) > INT_MAX - r.send)
            return false;
        values[i] = r.send;
    }
    for (i = 0; i <= NUM_RESOURCES; ++i) {
        change(from, i, -values[i]);
        change(to, i, values[i]);
    }
    return true;
}

static bool finance(town& site)
{
    const int starts[] = { HALL_VILLAGE_ID, CASTLE_FORT_ID, DWELLING_6_ID, MAGE_GUILD_ID };
    const int ends[] = { HALL_CAPITOL_ID, CASTLE_CASTLE_ID, DWELLING_6_UPG_ID, MAGE_GUILD5_ID };
    const char* const names[] = { "Hall upgrade", "Fortifications", "Seventh dwelling", "Mage Guild" };
    int choice = choose("Which building would you like to finance?", names, 4);
    if (choice < 0)
        return false;
    int building = starts[choice];
    while (building <= ends[choice] && site.HasBuilding(building, true))
        building += choice == 2 ? kNumCreatureTypesPerTown : 1;
    if (building > ends[choice] || !site.can_build(short(building))) {
        notice("This building cannot be constructed today.", false);
        return false;
    }

    int costs[NUM_RESOURCES];
    int owner = site.playerOwner;
    site.get_build_cost(type_building_id(building), costs);
    LoanResult terms[NUM_RESOURCES] = {{0}};
    std::string offer = "Finance the remaining construction cost?";
    bool funded = false;
    int i;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        if (costs[i] <= balance(owner, i))
            continue;
        LoanResult& loan = terms[i];
        if (!quote(owner, BuildingLoan, i, 0, costs[i], loan) ||
            loan.receive != costs[i] - balance(owner, i)) {
            notice("The shortfall exceeds your credit line.", false);
            return false;
        }
        char line[128];
        sprintf(line, "\n%.24s  +%d   debt %d   daily %d", label(i), loan.receive, loan.owe, loan.daily);
        offer += line;
        funded = true;
    }
    if (!funded) {
        notice("You can already afford this building.", false);
        return false;
    }
    if (!notice(offer.c_str(), true))
        return false;
    for (i = 0; i < NUM_RESOURCES; ++i)
        change(owner, i, terms[i].receive);
    bool built = site.buy_building(type_building_id(building));
    for (i = 0; i < NUM_RESOURCES; ++i) {
        change(owner, i, -terms[i].receive);
        if (built && terms[i].receive)
            disburse(owner, i, terms[i]);
    }
    return built;
}

static int chooseResource(int owner, bool showDebt, bool mithril)
{
    char rows[8][128];
    const char* names[8];
    int count = NUM_RESOURCES + mithril;
    for (int i = 0; i < count; ++i) {
        names[i] = rows[i];
        int key = owner * NUM_RESOURCES + i;
        if (showDebt) {
            int rate = read(Interest, key);
            if (rate < 1)
                return -1;
            sprintf(rows[i], "%.24s    %d.%d%%   Limit %d\nHeld %d   Debt %d   Daily %d",
                    label(i), 100 / rate, (1000 / rate) % 10, read(Credit, key),
                    balance(owner, i), read(Debt, key), read(DailyDue, key));
        } else {
            sprintf(rows[i], "%.40s    %d", label(i), balance(owner, i));
        }
    }
    return choose("Choose a resource", names, count);
}

static void cash(int owner)
{
    int kind = chooseResource(owner, true, false);
    if (kind < 0)
        return;
    char rows[7][96];
    const char* names[7];
    int offers[7], count = 0;
    for (int i = 0; i < 7; ++i) {
        LoanResult r = {0};
        if (quote(owner, CashLoan, kind, i, 0, r)) {
            sprintf(rows[count], "+%d    Debt %d    Daily %d", r.receive, r.owe, r.daily);
            names[count] = rows[count];
            offers[count++] = i;
        }
    }
    if (!count) {
        notice("No credit available for this resource.", false);
        return;
    }
    int selected = choose("Choose an advance", names, count);
    if (selected >= 0)
        advance(owner, kind, offers[selected], false, true);
}

static void shortLoan(int owner)
{
    char text[192];
    if (read(LoanDebt, owner) > 0) {
        int kind = read(LoanResource, owner) - 1;
        if (kind < 0 || kind > NUM_RESOURCES)
            return;
        sprintf(text, "You still owe %d %.40s. Only one loan is allowed at a time.",
                read(LoanDebt, owner), label(kind));
        notice(text, false);
        return;
    }
    int kind = chooseResource(owner, false, read(Mithril, owner) > 0);
    LendingResult r = {0};
    if (kind < 0 || !account(owner, kind, 0, false, r))
        return;
    sprintf(text, "%.32s  1 to %d  (+30%% interest)", label(kind), r.maximum);
    int amount = numberInput("Loan", text, r.maximum);
    if (amount)
        borrow(owner, kind, amount);
}

static void transfer(int owner, bool all)
{
    int kind = all ? -1 : chooseResource(owner, false, read(Mithril, owner) > 0);
    if (!all && kind < 0)
        return;
    const char* names[kNumPlayers];
    int players[kNumPlayers], count = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (gpGame->playerDead[i] || i == owner)
            continue;
        names[count] = gColors[i];
        players[count++] = i;
    }
    int chosen = choose("Select a recipient", names, count);
    if (chosen < 0)
        return;
    char text[192];
    int amount = 0;
    if (all) {
        sprintf(text, "Send all of your resources to %.32s?", names[chosen]);
    } else {
        int held = balance(owner, kind);
        if (held <= 0) {
            notice("No stock of this resource.", false);
            return;
        }
        sprintf(text, "%.40s  1 to %d", label(kind), held);
        amount = numberInput("Resource transfer", text, held);
        if (!amount)
            return;
        sprintf(text, "Send %d %.40s to %.32s?", amount, label(kind), names[chosen]);
    }
    if (notice(text, true) && !remit(owner, players[chosen], kind, amount))
        notice("Transfer could not be completed.", false);
}

void office(town& site)
{
    int owner = site.playerOwner;
    if (owner < 0 || owner != gpGame->GetLocalPlayerGamePos())
        return;
    if (!site.HasBuilding(MARKETPLACE_ID, true)) {
        notice("For any bank services, you must first build a Marketplace.", false);
        return;
    }
    bankMorning(owner, false);
    const char* actions[6];
    int count = 0;
    if (bank()) {
        actions[count++] = "Standard loan and account balances";
        actions[count++] = "Repay a loan in full";
        actions[count++] = "Finance construction";
        actions[count++] = "Emergency gold at twice the rate";
    } else if (smallLoans())
        actions[count++] = "Resource loan";
    int start = count;
    if (transfers()) {
        actions[count++] = "Transfer one resource";
        actions[count++] = "Transfer all resources";
    }
    for (;;) {
        int choice = choose(bank() ? "United Bank of Leprechauns" : "Bank", actions, count);
        if (choice < 0)
            return;
        if (choice >= start)
            transfer(owner, choice != start);
        else if (!bank())
            shortLoan(owner);
        else if (choice == 0)
            cash(owner);
        else if (choice == 1) {
            int kind = chooseResource(owner, true, false);
            if (kind >= 0)
                settle(owner, kind, true);
        } else if (choice == 2) {
            if (finance(site))
                return;
        } else
            advance(owner, GOLD, 0, true, true);
    }
}
}
