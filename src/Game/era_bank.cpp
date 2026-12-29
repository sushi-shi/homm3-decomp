#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "advmgr.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "soundmgr.h"
#include "armygrp.h"
#include "misc.h"
#include "era.h"
#include "era_options.h"
#include "era_bank.h"
#include "era_rule_orders.h"
#include "era_town.h"
#include "era_changes.h"
#include "module_memory.h"
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_demolition.h"
#include "era_window.h"
#include "era_skills.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

static const char* label(int resource)
{
    return resource == NUM_RESOURCES ? "Mithril" : gResourceNames[resource];
}

// ES_724_Notification, line 650. A larger divisor is a better rate.
static void notifyRate(int resource, int before, int after)
{
    WindowState state;
    state.values[0] = resource;
    state.values[1] = before;
    state.values[2] = after;
    showWindow(WindowKindBankRate, state);
}

// Option 724, lines 109–194. Credit includes every hero with this
// owner. A garrison hero is not on the mobile roster.
static void incomeSources(int owner, Account& e)
{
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
    // Option 724:156-184 uses OW:H. Town garrisons keep their owner
    // when add_garrison_hero removes them from the mobile roster.
    for (i = 0; i < kNumHeroes; ++i) {
        const hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner != owner)
            continue;
        const THeroSpecificAbility& a = akHeroSpecificAbilities[i];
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
}

static void readAccounts(int owner, AccountLine* lines)
{
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        const int id = owner * NUM_RESOURCES + i;
        lines[i].limit = read(Credit, id);
        lines[i].debt = read(Debt, id);
        lines[i].due = read(DailyDue, id);
        lines[i].divisor = read(Interest, id);
    }
}

static int rows(int before, int after)
{
    return int(after != 0) - int(before != 0);
}

// A service request can only collect from the active borrower. Account
// edits and wallet changes must describe the same transaction. A fine
// consumes gold without reducing principal.
static bool settlementRows(const Account& e, const AccountResult& r, int& count)
{
    if (!canAdjust(e.wallet, r.payment))
        return false;
    __int64 gold = 0;
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        const AccountLine& line = e.lines[i];
        const Installment& next = r.lines[i];
        if (e.lender == LenderLoans) {
            if (next.pay || next.fine || next.divisor || next.limit)
                return false;
            continue;
        }
        const int owed = min(line.due, line.debt);
        if (!next.divisor || next.pay > owed || (next.pay == owed && next.fine))
            return false;
        if (i == GOLD)
            gold += next.pay;
        else if (r.payment.change[i] != -next.pay)
            return false;
        gold += next.fine;
        count += rows(line.limit, next.limit) + rows(line.divisor, next.divisor) +
                 rows(line.debt, line.debt - next.pay) + rows(line.due, next.pay == line.debt ? 0 : line.due);
    }
    if (e.lender == LenderBank)
        return !r.payment.change[NUM_RESOURCES] && gold == -__int64(r.payment.change[GOLD]);

    if (e.debt && e.resource < 0)
        return false;
    for (int j = 0; j <= NUM_RESOURCES; ++j) {
        const int delta = r.payment.change[j];
        if (delta && (j != e.resource || delta > 0 || delta < -e.debt))
            return false;
    }
    const int debt = e.debt + (e.resource < 0 ? 0 : r.payment.change[e.resource]);
    count += rows(e.debt, debt) + rows(e.resource + 1, debt ? e.resource + 1 : 0);
    count += walletRows(e.wallet, r.payment);
    return true;
}

static void postSettlement(const Account& e, const AccountResult& r)
{
    const int owner = e.wallet.player;
    applyChange(e.wallet, r.payment);
    if (e.lender == LenderBank) {
        for (int i = 0; i < NUM_RESOURCES; ++i) {
            const int id = owner * NUM_RESOURCES + i;
            const int debt = e.lines[i].debt - r.lines[i].pay;
            store(Credit, id, r.lines[i].limit);
            store(Interest, id, r.lines[i].divisor);
            store(Debt, id, debt);
            store(DailyDue, id, debt ? e.lines[i].due : 0);
        }
    } else {
        const int debt = e.debt + (e.resource < 0 ? 0 : r.payment.change[e.resource]);
        store(LoanDebt, owner, debt);
        if (!debt)
            store(LoanResource, owner, 0);
    }
    store(BankDate, owner, e.day);
}

void bankMorning(int owner, bool announce)
{
    if ((!bank() && !smallLoans()) || unsigned(owner) >= kNumPlayers || !gpGame->IsHuman(owner))
        return;
    const int date = read(BankDate, owner);
    if (date == gpGame->get_current_turn())
        return;
    const MemoryActor actor = MemoryActor::forPlayer(owner);
    Account e = {0};
    if (!actor.current() || !snapshotWallet(e.wallet, owner))
        return;
    e.day = gpGame->get_current_turn();
    e.difficulty = gpGame->sSetup.difficulty;
    e.lender = bank() ? LenderBank : LenderLoans;
    e.resource = -1;
    if (e.lender == LenderBank) {
        readAccounts(owner, e.lines);
        incomeSources(owner, e);
    } else {
        const int resource = read(LoanResource, owner);
        if (unsigned(resource) > NUM_RESOURCES + 1)
            return;
        e.resource = resource - 1;
        e.debt = read(LoanDebt, owner);
    }
    Listener who;
    for (bool more = firstListener(onAccount, who); more; more = nextListener(who)) {
        AccountResult r = {0};
        if (!readMemory(who, actor, e.memory))
            return;
        if (!emitOne(who, e, r) || !r.post)
            continue;
        int count = rows(date, e.day);
        if (read(BankDate, owner) != date || !settlementRows(e, r, count)) {
            rejectRequest(who, "settlement does not match the outstanding debt and available stock");
            continue;
        }
        PendingMemory pending;
        if (!prepareMemory(who, actor, e.memory, r.memory, pending, count))
            continue;
        postSettlement(e, r);
        commitMemory(pending);
        // Show the final balance behind any rate notices. A silent
        // first visit and this morning use exactly the same date stamp.
        if (!announce)
            return;
        const bool tell = showMessage(owner, LoanNotice);
        if (e.lender == LenderBank) {
            bool redraw = owner == giCurWatchPlayer;
            for (int i = 0; i < NUM_RESOURCES && actor.current(); ++i) {
                if (!e.lines[i].debt)
                    continue;
                if (redraw) {
                    refreshMapResources();
                    redraw = false;
                }
                if (tell && e.lines[i].divisor && e.lines[i].divisor != r.lines[i].divisor)
                    notifyRate(i, e.lines[i].divisor, r.lines[i].divisor);
            }
        } else if (tell && e.resource >= 0 && r.payment.change[e.resource] && r.notice[0]) {
            const int left = read(LoanDebt, owner);
            NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, e.resource, left ? left : e.debt,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
}

// A signed offer can finance a hall, a fort, the highest dwelling or
// a guild. Include replaced prerequisites in the native build tests.
static bool readBook(const town& site, LoanBook& e)
{
    if (!bank() || !snapshotWallet(e.wallet, site.playerOwner) ||
        unsigned(site.townType) >= kNumTownTypes || unsigned(site.id) >= gpGame->townPool.size() ||
        &gpGame->townPool[site.id] != &site)
        return false;
    readAccounts(site.playerOwner, e.lines);
    if (needsRestoration(site))
        return true;
    const type_building_id projects[] = {
        HALL_VILLAGE_ID, HALL_TOWN_ID, HALL_CITY_ID, HALL_CAPITOL_ID,
        CASTLE_FORT_ID, CASTLE_CITADEL_ID, CASTLE_CASTLE_ID, DWELLING_6_ID, DWELLING_6_UPG_ID,
        MAGE_GUILD_ID, MAGE_GUILD2_ID, MAGE_GUILD3_ID, MAGE_GUILD4_ID, MAGE_GUILD5_ID
    };
    for (int i = 0; i < int(sizeof(projects) / sizeof(*projects)); ++i) {
        const type_building_id id = projects[i];
        CreditProject& project = e.projects[id];
        project.built = site.HasBuilding(id, true);
        if (project.built || !site.can_build(id))
            continue;
        // The Capitol shortcut in can_build checks uniqueness only.
        if (id == HALL_CAPITOL_ID) {
            const __int64 needed = gHierarchyMask[site.townType][id];
            if ((site.get_building_mask() & needed) != needed)
                continue;
        }
        site.get_build_cost(id, project.cost);
        project.available = true;
    }
    return true;
}

bool loanBook(const town& site, LoanBook& book, LoanBookResult& offers)
{
    memset(&book, 0, sizeof(book));
    memset(&offers, 0, sizeof(offers));
    return readBook(site, book) && emit(book, offers);
}

// All seven lines are validated together before signing. An old save
// may still have a payment scheduled for an already settled account.
static bool borrow(const LoanBook& e, AccountLine* next, ResourceDelta& payment,
                   const LoanQuote& quote, int resource, bool emergency)
{
    const AccountLine& line = e.lines[resource];
    const int due = line.debt ? line.due : 0;
    const __int64 limit = __int64(line.limit) * (emergency ? 2 : 1);
    if (!quote.receive || quote.owe < quote.receive || !quote.daily ||
        __int64(quote.receive) + line.debt > limit ||
        quote.owe > INT_MAX - line.debt || quote.daily > INT_MAX - due)
        return false;
    next[resource].debt = line.debt + quote.owe;
    next[resource].due = due + quote.daily;
    payment.change[resource] = quote.receive;
    return true;
}

static bool finance(const LoanBook& e, AccountLine* next, ResourceDelta& payment, const TargetOffer& target)
{
    if (!target.ready)
        return false;
    const bool emergency = target.building < 0;
    if (!emergency && !e.projects[target.building].available)
        return false;
    bool funded = false;
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        const LoanQuote& row = target.rows[i];
        const int price = emergency ? 0 : e.projects[target.building].cost[i];
        const __int64 need = __int64(price) - e.wallet.resources[i];
        if (emergency ? (row.receive && i != GOLD) : row.receive != (need > 0 ? need : 0))
            return false;
        if (row.receive) {
            if (!borrow(e, next, payment, row, i, emergency))
                return false;
            funded = true;
        } else if (row.owe || row.daily)
            return false;
        payment.change[i] -= price;
    }
    return funded;
}

// The script binds controls to the offers it actually drew. Releasing
// a control signs that exact row, or changes the page without spending.
// Keep only IDs and snapshots across the window and rate notifications.
class BankWindow : public WindowDriver {
    const MemoryActor m_actor;
    const int m_owner, m_day;
    Listener m_listener;
    BankOffice m_office;
    std::auto_ptr<BankOfficeResult> m_result;
    int m_sign;

    bool current() const
    {
        if (!m_actor.current() || !bank() || gpGame->get_current_turn() != m_day ||
            gpGame->GetLocalPlayerGamePos() != m_owner || !gpGame->IsHuman(m_owner))
            return false;
        const town& site = gpGame->townPool[m_office.town];
        return site.townType == m_office.faction && site.HasBuilding(MARKETPLACE_ID, true);
    }

    bool draw(WindowResult& out, bool first)
    {
        if (!current() || !loanBook(gpGame->townPool[m_office.town], m_office.book, m_office.offers))
            return false;
        if (first ? !firstListener(onBankOffice, m_listener) : !activeListener(m_listener))
            return false;
        do {
            BankOfficeResult& r = *m_result;
            memset(&r, 0, sizeof(r));
            beginBox(r.view.box, BoxNone, "");
            if (!readMemory(m_listener, m_actor, m_office.memory) || !emitOne(m_listener, m_office, r) || !r.claimed)
                continue;
            for (int i = 0; i < r.count; ++i) {
                for (int j = 0; j < i; ++j)
                    if (r.buttons[i].item == r.buttons[j].item) {
                        rejectRequest(m_listener, "two loan choices share a control");
                        return false;
                    }
            }
            m_office.clerk = r.clerk;
            out = r.view;
            return true;
        } while (first && nextListener(m_listener));
        return false;
    }

    bool sign(const BankButton& button)
    {
        if (!current() || !activeListener(m_listener))
            return false;
        const LoanBook& e = m_office.book;
        LoanBook now = {{0}};
        if (!readBook(gpGame->townPool[m_office.town], now) || memcmp(&now, &e, sizeof(now)))
            return false;
        AccountLine next[NUM_RESOURCES];
        memcpy(next, e.lines, sizeof(next));
        ResourceDelta payment = {0};
        const int line = button.line;
        int building = -1;
        bool valid = false;
        if (button.order == BankOrderTarget && unsigned(line) < 5) {
            const TargetOffer& target = m_office.offers.targets[line];
            building = target.building;
            valid = finance(e, next, payment, target);
        } else if (button.order == BankOrderCash && unsigned(line) < NUM_RESOURCES) {
            valid = borrow(e, next, payment, m_office.offers.cash[line].rows[button.row], line, false);
        } else if (button.order == BankOrderRepay && unsigned(line) < NUM_RESOURCES) {
            const int divisor = m_office.offers.cash[line].payoff;
            valid = e.lines[line].debt > 0 && divisor > 0;
            payment.change[line] = -e.lines[line].debt;
            next[line].debt = next[line].due = 0;
            next[line].divisor = divisor;
        }
        if (!valid || !canAdjust(e.wallet, payment)) {
            rejectRequest(m_listener, "the signed loan exceeds the offered credit or available stock");
            return false;
        }
        int count = 0;
        int i;
        for (i = 0; i < NUM_RESOURCES; ++i)
            count += rows(e.lines[i].debt, next[i].debt) + rows(e.lines[i].due, next[i].due) +
                     rows(e.lines[i].divisor, next[i].divisor);
        PendingMemory pending;
        if (!prepareMemory(m_listener, m_actor, m_office.memory, button.memory, pending, count))
            return false;
        applyChange(e.wallet, payment);
        for (i = 0; i < NUM_RESOURCES; ++i) {
            const int id = m_owner * NUM_RESOURCES + i;
            store(Debt, id, next[i].debt);
            store(DailyDue, id, next[i].due);
            store(Interest, id, next[i].divisor);
        }
        commitMemory(pending);
        if (building >= 0)
            gpGame->townPool[m_office.town].finishBuildingPurchase(type_building_id(building));
        else
            refreshMapResources();
        if (gpSoundManager)
            launch_sample("PICKUP07.82M");
        if (button.order == BankOrderRepay && next[line].divisor != e.lines[line].divisor)
            notifyRate(line, e.lines[line].divisor, next[line].divisor);
        return true;
    }

public:
    BankWindow(const town& site) : m_actor(MemoryActor::forTown(site.id, site.playerOwner)),
        m_owner(site.playerOwner), m_day(gpGame->get_current_turn()), m_result(new BankOfficeResult), m_sign(-1)
    {
        memset(&m_office, 0, sizeof(m_office));
        m_office.town = site.id;
        m_office.faction = site.townType;
        m_office.page = -1;
        strncpy(m_office.name, site.cName.c_str(), sizeof(m_office.name) - 1);
    }

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action == WindowActionOpen) {
            if (!draw(r, true))
                r.close = WindowCloseCancel;
            return;
        }
        if (e.action != WindowActionRelease)
            return;
        for (int i = 0; i < m_result->count; ++i) {
            const BankButton& button = m_result->buttons[i];
            if (button.item != e.item)
                continue;
            if (button.order == BankOrderCancel) {
                r.close = WindowCloseCancel;
                return;
            }
            if (button.order == BankOrderPage) {
                m_office.page = button.line;
            } else if (button.order == BankOrderTarget && unsigned(button.line) < 5 &&
                       m_office.offers.targets[button.line].building >= 0) {
                // Construction opens other windows. Close this one first.
                m_sign = i;
                r.close = WindowCloseAccept;
                return;
            } else {
                if (!sign(button)) {
                    r.close = WindowCloseCancel;
                    return;
                }
                m_office.page = -1;
            }
            if (!draw(r, false))
                r.close = WindowCloseCancel;
            return;
        }
    }

    void finish()
    {
        if (m_sign >= 0)
            sign(m_result->buttons[m_sign]);
    }
};

// A gift uses the recipient returned by the player picker. A single
// transfer also needs the selected resource and the entered quantity.
// The listener cannot change the destination, mix a gift with a loan
// or authorize either transaction from a canceled dialog.
static bool bookOrder(const Listener& listener, const MemoryActor& actor,
                      const BankVisit& e, const BankVisitResult& r)
{
    Wallet recipient = {0};
    ResourceDelta payment = {0}, credit = {0};
    const int owner = e.wallet.player;
    bool valid = true;
    int count = 0;
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        const int offered = r.transfer.amount[i];
        if (!r.transfer.enabled) {
            if (offered)
                valid = false;
        } else {
            const int held = max(0, e.wallet.resources[i]);
            const int selected = e.phase == BankStepAll ? held : i == e.resource ? min(e.amount, held) : 0;
            if (offered != selected)
                valid = false;
        }
    }
    if (!r.transfer.enabled && r.transfer.to)
        valid = false;
    if (r.transfer.enabled) {
        valid = valid && e.market && r.action == BankQuestionFinish && !r.receive && !r.debt &&
                e.choice >= 0 && (e.phase == BankStepAll ||
                    (e.phase == BankStepAmount && e.resource >= 0 && e.amount > 0)) &&
                r.transfer.to == e.recipient && snapshotWallet(recipient, e.recipient) &&
                canTransfer(e.wallet, recipient, r.transfer.amount, payment, credit);
        if (valid)
            count = walletRows(recipient, credit);
    } else if (r.receive || r.debt) {
        valid = valid && e.market && e.lending && r.action == BankQuestionFinish &&
                e.phase == BankStepLoan && e.choice >= 0 && e.amount > 0 && r.receive == e.amount &&
                !e.debt && r.debt >= r.receive && e.resource >= 0 &&
                (e.resource != NUM_RESOURCES || e.mithril);
        if (valid) {
            payment.change[e.resource] = r.receive;
            valid = canAdjust(e.wallet, payment);
            count = 1 + rows(e.debtKind + 1, e.resource + 1);
        }
    }
    if (r.action != BankQuestionFinish)
        for (int cell = 0; cell < 16; ++cell)
            if (r.memory[cell].write)
                valid = false;
    if (!valid) {
        rejectRequest(listener, "market order does not match the confirmed player, resource or stock");
        return false;
    }
    if (r.action != BankQuestionFinish)
        return true;
    PendingMemory pending;
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, count + walletRows(e.wallet, payment)))
        return false;
    applyChange(e.wallet, payment);
    if (r.transfer.enabled)
        applyChange(recipient, credit);
    if (r.receive) {
        store(LoanResource, owner, e.resource + 1);
        store(LoanDebt, owner, r.debt);
    }
    commitMemory(pending);
    return true;
}

// 73 bank.erm: the menu with its last row marked (l.49), a resource (l.96 and l.193),
// a player (l.115 and l.151) or a number (l.228). Returns -1 after Cancel.
static int ask(const BankVisitResult& r, int owner, int& amount)
{
    int i, n = 0;
    amount = 0;
    if (r.action == BankQuestionMenu) {
        const char* rows[4];
        while (n < 4 && r.options[n][0]) {
            rows[n] = r.options[n];
            ++n;
        }
        return n ? askRadio(r.prompt, rows, n, n - 1) : -1;
    }
    if (r.action == BankQuestionPlayers) {
        i = askPlayer(r.prompt, owner);
        return i == owner ? -1 : i;
    }
    if (r.action == BankQuestionNumber) {
        char input[64] = "";
        if (!askText(r.title, r.prompt, input, sizeof(input)))
            return -1;
        // Invalid quantities repeat the question, as does zero. Do not
        // accept a numeric prefix or let a long entry wrap to a small sum.
        if (*input && !input[strspn(input, "0123456789")]) {
            const double value = atof(input);
            if (value <= INT_MAX)
                amount = int(value);
        }
        return 0;
    }
    int kinds[NUM_RESOURCES + 1];
    Box box;
    beginBox(box, BoxChooseOrCancel, r.prompt);
    box.wide = true;
    for (i = 0; i <= NUM_RESOURCES; ++i)
        if (r.offers[i]) {
            boxPicture(box, i, r.offers[i]);
            kinds[n++] = i;
        }
    i = n ? showBox(box) : -1;
    return i > 0 && i <= n ? kinds[i - 1] : -1;
}

// The resource picker is omitted when the player owns just one kind.
static int onlyResource(const Wallet& wallet)
{
    int kind = -1;
    for (int i = 0; i <= NUM_RESOURCES; ++i)
        if (wallet.resources[i] > 0) {
            if (kind >= 0)
                return -1;
            kind = i;
        }
    return kind;
}

static void counter(town& site)
{
    const int owner = site.playerOwner;
    const MemoryActor actor = MemoryActor::forTown(site.id, owner);
    if (!transfers() || !actor.current() || &site != &gpGame->townPool[site.id])
        return;
    BankVisit e = {0};
    e.town = site.id;
    e.faction = site.townType;
    e.market = site.HasBuilding(MARKETPLACE_ID, true);
    e.lending = smallLoans();
    e.mithril = mithrilEnhancements();
    e.day = gpGame->get_current_turn();
    e.resource = e.recipient = -1;
    e.debt = read(LoanDebt, owner);
    const int debtKind = read(LoanResource, owner);
    if (unsigned(debtKind) > NUM_RESOURCES + 1 || !snapshotWallet(e.wallet, owner))
        return;
    e.debtKind = debtKind - 1;
    int i;
    for (i = 0; i < kNumPlayers; ++i)
        strncpy(e.names[i], gpGame->GetPlayerName(i), sizeof(e.names[i]) - 1);
    for (i = 0; i <= NUM_RESOURCES; ++i)
        strncpy(e.resources[i], label(i), sizeof(e.resources[i]) - 1);
    Listener listener;
    if (!firstListener(onBankVisit, listener))
        return;
    for (int step = 0; step < 256; ++step) {
        Wallet current = {0};
        if (!actor.current() || !activeListener(listener) || !transfers() ||
            owner != gpGame->GetLocalPlayerGamePos() || e.day != gpGame->get_current_turn() ||
            e.faction != gpGame->townPool[e.town].townType ||
            e.market != int(gpGame->townPool[e.town].HasBuilding(MARKETPLACE_ID, true)) ||
            e.lending != int(smallLoans()) || e.mithril != int(mithrilEnhancements()) ||
            e.debt != read(LoanDebt, owner) || debtKind != read(LoanResource, owner) ||
            !snapshotWallet(current, owner) || memcmp(&current, &e.wallet, sizeof(current)))
            return;
        BankVisitResult r = {0};
        r.pictures[0].kind = r.pictures[1].kind = -1;
        if (!readMemory(listener, actor, e.memory) || !emitOne(listener, e, r) || !r.claimed) {
            if (e.phase == BankStepStart && nextListener(listener))
                continue;
            return;
        }
        if (!bookOrder(listener, actor, e, r))
            return;
        // 73 wog:131,156,217. The town behind the confirmation already
        // shows the balance after the transfer or the loan.
        if (r.transfer.enabled || r.receive)
            refreshTown();
        if (r.action == BankQuestionFinish || r.action == BankQuestionMessage) {
            if (r.prompt[0])
                NormalDialog(r.prompt, NORMAL_DIALOG_DEFAULT, -1, -1, r.pictures[0].kind,
                             r.pictures[0].id, r.pictures[1].kind, r.pictures[1].id, -1, 0, -1, 0);
            if (r.action == BankQuestionFinish)
                return;
        } else {
            e.choice = ask(r, owner, e.amount);
            if (r.action == BankQuestionResources)
                e.resource = e.choice;
            if (r.action == BankQuestionPlayers) {
                e.recipient = e.choice;
                if (r.phase == BankStepRecipient && e.resource < 0)
                    e.resource = onlyResource(e.wallet);
            }
        }
        e.phase = r.phase;
    }
    rejectRequest(listener, "the marketplace exceeded its dialog limit");
}

// 73 bank.erm, line 27:
//
//   163       227
//    +---------+ 408
//    |  gold   |
//    +---------+ 433
//    |  +1000  |      the income, a part of the screen of its own
bool overBank(int x, int y)
{
    return x >= 163 && x < 227 && y >= 408 && y < 433;
}

// 73 bank.erm, a click on the income of the town.
void office(town& site)
{
    if (Rules::active())
        Rules::marketplace(site);
    else if (site.playerOwner >= 0 && site.playerOwner == gpGame->GetLocalPlayerGamePos())
        counter(site);
}

// ES_BankMainProc, lines 213 to 273.
void openBank(town& site)
{
    const int owner = site.playerOwner;
    if (!bank() || owner < 0 || owner != gpGame->GetLocalPlayerGamePos())
        return;
    if (!site.HasBuilding(MARKETPLACE_ID, true)) {
        char notice[300];
        if (townRemark(notice, sizeof(notice), MarketplaceRemark, owner))
            NormalDialog(notice, NORMAL_DIALOG_DEFAULT, -1, -1, RES_BUILDING_TT_0 + site.townType,
                         MARKETPLACE_ID, -1, 0, -1, 0, -1, 0);
        return;
    }
    bankMorning(owner, false);
    WindowState state;
    state.name = site.cName.c_str();
    BankWindow driver(site);
    const std::string music = currentMusic();
    if (gpSoundManager) {
        std::string path;
        if (!findModMusic("mp3\\option 724 - bank.mp3", path))
            report("The music of the bank is missing: mp3\\option 724 - bank.mp3");
        gpSoundManager->StartMP3("option 724 - bank");
    }
    const bool accepted = showWindow(WindowKindBank, state, &driver);
    if (gpSoundManager)
        gpSoundManager->StartMP3(music.c_str());
    if (accepted)
        driver.finish();
}
}
