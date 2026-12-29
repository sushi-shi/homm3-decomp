#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "advmgr.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "era_cells.h"
#include "era_neutral.h"
#include "artifact.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_difficulty.h"
#include "era.h"
#include "era_calendar.h"
#include "era_turn_order.h"
#include "era_rule_world.h"
#include "era_setup.h"
#include "era_night.h"
#include "era_cave.h"
#include "era_balance.h"
#include "era_charter.h"
#include "era_dialog.h"
#include "era_skills.h"
#include "era_changes.h"
#include "era_options.h"
#include "era_human_ai.h"
#include "era_relics.h"
#include "era_inventory.h"
#include "era_gear.h"
#include "era_fate.h"
#include "spelldefs.h"
#include "era_landmarks.h"
#include "state.h"

#include <limits.h>
#include <string.h>

void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);

namespace Era {
namespace {

int previousSeat = -1;
bool firstSeat;

void calendar(Turn& e, int phase, int player, bool first)
{
    e.phase = phase;
    e.solo = gbGoSolo;
    e.day = gpGame->get_current_turn();
    e.weekday = gpGame->day;
    e.week = (gpGame->month - 1) * 4 + gpGame->week;
    e.month = gpGame->month;
    e.first = first;
    e.player = player;
    e.generated = generatedMap();
    e.mapOpen = gpAdvManager && gpAdvManager->advWindow;
    e.magicWeek = read(CurrentMagicWeek, 0);
    for (int item = 0; item < 3; ++item)
        e.relics[item] = relicAvailable(141 + item);
    e.difficulty = gpGame->sSetup.difficulty;
    e.mithril = mithrilEnhancements();
    const int tyrant = read(TyrantPlayer, 0) - 1;
    int firstHuman = -1;
    for (int i = 0; i < kNumPlayers; ++i) {
        Ally& p = e.players[i];
        p.alive = !gpGame->playerDead[i];
        p.human = gpGame->IsHuman(i);
        p.localHuman = gpGame->IsLocalHuman(i);
        p.team = gpGame->GetTeam(i);
        p.tyrant = i == tyrant;
        if (phase == TurnPhaseSettle && p.alive && !p.human &&
            (gpGame->player[i].numHeroes || gpGame->player[i].numTowns)) {
            Wallet target = {0};
            if (snapshotWallet(target, i))
                for (int j = 0; j <= NUM_RESOURCES; ++j)
                    p.capacity[j] = INT_MAX - max(0, target.resources[j]);
        }
        if (p.alive && p.human && firstHuman < 0)
            firstHuman = i;
    }
    e.firstHuman = player >= 0 && player == firstHuman;
    challenge(e.options);
    rivalReceipts(e);
    e.handicapWeek = max(0, read(AIGrowthWeek, 0));
    e.monster.target = e.monster.tier = -1;
    e.policy = factionPolicy();
    e.policy.neutral = neutralTown();
    e.site.owner = -1;
    e.wallet.player = -1;
    e.hero.id = e.hero.faction = e.hero.basic = e.hero.upgraded = -1;
    memset(&e.hero.inventory, -1, sizeof(e.hero.inventory));
    e.hero.inventory.switches = 0;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        e.army[slot].unit = e.army[slot].level = e.army[slot].faction = -1;
}

bool prizeRequested(const TurnPrize& prize)
{
    return prize.kind || prize.id || prize.amount;
}

bool heroGrant(const TurnHeroChange& grant)
{
    return grant.experience || grant.mana || grant.movement || grant.capNotice || prizeRequested(grant.prize);
}

int manaLimit(const hero& h)
{
    return max(0, min(int(SHRT_MAX), h.GetMaxMana()));
}

// A refill cannot add to mana above the hero's current capacity.
bool canGrant(const Turn& e, const TurnHeroChange& grant)
{
    if (e.subject != TurnSubjectHero || unsigned(e.hero.id) >= kNumHeroes)
        return false;
    const hero& h = *gpGame->GetHero(THeroID(e.hero.id));
    if (h.playerOwner != e.player || h.id != e.hero.id)
        return false;
    if (grant.capNotice && (!grant.experience || !e.interactive))
        return false;
    if (grant.experience && (h.experience != e.hero.experience || h.Level != e.hero.level ||
                             h.experience > INT_MAX - grant.experience))
        return false;
    if (grant.mana && (h.mana != e.hero.mana || manaLimit(h) != e.hero.maxMana ||
                       h.mana + grant.mana > e.hero.maxMana))
        return false;
    return !grant.movement ||
           (h.currMobility == e.hero.movement && h.currMobility <= INT_MAX - grant.movement);
}

bool hasSelectors(const TurnObjects& request)
{
    if (request.count || request.upgrades || request.consumeDoubled || request.reward || request.replace)
        return true;
    for (int i = 0; i < 16; ++i) {
        const TurnSelection& row = request.rows[i];
        if (row.kind || row.subtype || row.exposedOnly || row.together)
            return true;
    }
    return false;
}

bool validSelectors(const TurnObjects& request)
{
    if (request.count < 1 || request.count > 16 || request.rows[0].together)
        return false;
    int first = 0;
    for (int i = 0; i < 16; ++i) {
        const TurnSelection& row = request.rows[i];
        if (i >= request.count) {
            if (row.kind || row.subtype || row.exposedOnly || row.together)
                return false;
            continue;
        }
        if (row.kind <= NOTHING || row.kind >= ADVENTURE_OBJECT_TRAIT_COUNT)
            return false;
        if (!row.together)
            first = i;
        // A cell cannot belong to two selectors in the same pass.
        for (int j = first; j < i; ++j) {
            const TurnSelection& prior = request.rows[j];
            if (prior.kind == row.kind &&
                (prior.subtype < 0 || row.subtype < 0 || row.subtype == prior.subtype))
                return false;
        }
    }
    return true;
}

struct SiteMatch {
    type_point point;
    int row, subtype;
    unsigned object;
};

bool creatureRequested(const TurnCreature& target)
{
    return target.unit || target.hp || target.gold;
}

bool actorRequested(const TurnActors& plan)
{
    if (plan.scope || plan.count || plan.claim || plan.publish || plan.ai || plan.doors)
        return true;
    for (int i = 0; i < 5; ++i)
        if (plan.passes[i].towns || plan.passes[i].token)
            return true;
    return false;
}

bool walkRequested(const TurnResult& r)
{
    return r.walk != WalkNone || hasSelectors(r.objects) || actorRequested(r.actors);
}

bool joinRequested(const TurnJoin& join)
{
    if (join.count || join.leaveGuards || join.individual)
        return true;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (join.units[i] || join.amounts[i])
            return true;
    return false;
}

bool directChanges(const TurnResult& r)
{
    if (heroGrant(r.hero))
        return true;
    for (int i = 0; i <= NUM_RESOURCES; ++i)
        if (r.payment.change[i])
            return true;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        if (hasTroopChange(r.army[slot]))
            return true;
    return false;
}

bool gameplayRequested(const TurnResult& r)
{
    return directChanges(r) || joinRequested(r.join) || useRequested(r.use) ||
           r.equip.item || r.equip.slot || r.forecast.write || r.forecast.week;
}

bool memoryRequested(const TurnResult& r)
{
    for (int cell = 0; cell < 16; ++cell)
        if (r.memory[cell].write)
            return true;
    return false;
}

bool searchRequested(const TurnSearch& path)
{
    if (path.count)
        return true;
    for (int i = 0; i < 25; ++i)
        if (path.dx[i] || path.dy[i])
            return true;
    return false;
}

bool validSearch(const TurnSearch& path)
{
    if (!path.count)
        return false;
    bool seen[5][5] = {{false}};
    for (int i = 0; i < 25; ++i) {
        const int x = path.dx[i], y = path.dy[i];
        if (i < path.count) {
            if (unsigned(x + 2) >= 5 || unsigned(y + 2) >= 5 || seen[x+2][y+2])
                return false;
            seen[x+2][y+2] = true;
        } else if (x || y)
            return false;
    }
    return true;
}

bool changeRequested(const TurnResult& r, bool allowMemory = false)
{
    return gameplayRequested(r) || (!allowMemory && memoryRequested(r)) || r.resolve || r.scatter || searchRequested(r.search);
}

bool rankingRequested(const TurnRanking& ranking)
{
    if (ranking.write || ranking.count)
        return true;
    for (int i = 0; i < 20; ++i)
        if (ranking.heroes[i].slot || ranking.heroes[i].value)
            return true;
    return false;
}

bool transferRequested(const TurnTransfer& transfer)
{
    if (transfer.enabled || transfer.to)
        return true;
    for (int i = 0; i <= NUM_RESOURCES; ++i)
        if (transfer.amount[i])
            return true;
    return false;
}

void transferFunds(const Listener& listener, const MemoryActor& actor,
                   const Turn& e, const TurnResult& r)
{
    const int from = e.player, to = r.transfer.to;
    if (e.phase != TurnPhaseSettle || e.subject != TurnSubjectSummary ||
        !r.transfer.enabled || changeRequested(r) || unsigned(from) >= kNumPlayers ||
        unsigned(to) >= kNumPlayers || from == to) {
        rejectRequest(listener, "a transfer requires a separate settlement request");
        return;
    }
    const int team = gpGame->GetTeam(from);
    Wallet receiver = {0};
    if (gpGame->IsHuman(from) || gpGame->IsHuman(to) || team < 0 ||
        gpGame->GetTeam(to) != team || !snapshotWallet(receiver, to)) {
        rejectRequest(listener, "a transfer requires two surviving computer allies");
        return;
    }
    ResourceDelta debit = {0}, credit = {0};
    int amount[Rules::Resources];
    memcpy(amount, r.transfer.amount, sizeof(amount));
    if (!Rules::limitTransfer(from, amount))
        return;
    if (!canTransfer(e.wallet, receiver, amount, debit, credit)) {
        rejectRequest(listener, "transfer exceeds the available stock or recipient capacity");
        return;
    }
    PendingMemory pending;
    const int rows = walletRows(e.wallet, debit) + walletRows(receiver, credit);
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
        return;
    applyChange(e.wallet, debit);
    applyChange(receiver, credit);
}

// Validate the whole group before the first merge. A player can combine
// stacks in the dialog, so their combined quantity must fit a native stack.
bool prepareGuests(const Turn& e, const TurnJoin& offer, armyGroup& guests)
{
    if (e.subject != TurnSubjectHero || e.player != giCurPlayer || !offer.count ||
        (offer.individual && offer.leaveGuards) || unsigned(e.hero.id) >= kNumHeroes)
        return false;
    const hero& who = *gpGame->GetHero(THeroID(e.hero.id));
    TroopSlot live[armyGroup::ARMY_GROUP_SLOT_COUNT];
    if (who.id != e.hero.id || who.playerOwner != e.player || !matchesInventory(e.hero.inventory, who) ||
        !snapshotArmy(live, who) || memcmp(live, e.army, sizeof(live)))
        return false;
    guests.Initialize();
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const int unit = offer.units[i], amount = offer.amounts[i];
        if (i >= offer.count) {
            if (unit || amount)
                return false;
            continue;
        }
        if (!ordinaryUnit(unit) || !amount)
            return false;
        __int64 total = amount;
        for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j) {
            if (e.army[j].unit == unit)
                total += e.army[j].count;
            if (j < i && offer.units[j] == unit)
                total += offer.amounts[j];
        }
        if (total > INT_MAX)
            return false;
        guests.armies[i] = TCreatureType(unit);
        guests.numTroops[i] = amount;
    }
    return true;
}

// The native window owns the living hero and a temporary guest army.
// A grouped offer resumes only on a gain. A sequence of individual offers
// can continue with a zero reply even when no stack could join.
bool offerGuests(const Listener& listener, const MemoryActor& actor, const Turn& e, const TurnResult& r, int& reply)
{
    armyGroup guests;
    if (directChanges(r) || memoryRequested(r) || !prepareGuests(e, r.join, guests)) {
        rejectRequest(listener, "a join requires a separate valid offer to the current hero");
        return false;
    }
    hero* who = gpGame->GetHero(THeroID(e.hero.id));
    if (!r.join.individual && e.interactive && (r.join.count > 1 || r.join.leaveGuards)) {
        do_monster_join_dialog(who, guests, r.join.leaveGuards != 0);
    } else {
        for (int i = 0; i < r.join.count; ++i) {
            if (!actor.current() || !activeListener(listener) || giCurPlayer != e.player)
                return false;
            joinArmy(who, guests.armies[i], guests.numTroops[i], e.interactive != 0);
        }
    }
    if (!actor.current() || !activeListener(listener) || giCurPlayer != e.player)
        return false;
    const armyGroup& now = who->heroArmy;
    for (int i = 0; i < r.join.count; ++i) {
        const int unit = r.join.units[i];
        __int64 gain = 0;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (e.army[slot].unit == unit)
                gain -= e.army[slot].count;
            if (now.armies[slot] == unit)
                gain += now.numTroops[slot];
        }
        if (gain > 0) {
            if (e.interactive)
                refreshDialog();
            return true;
        }
    }
    reply = 0;
    return r.join.individual != 0;
}

void inspectPack(TurnHero& view, const hero& h)
{
    view.inspected = true;
    view.haste = fateValue(&h, Hastened);
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        const int id = view.inventory.pack[i];
        if (unsigned(id) >= kNumArtifactTypes)
            continue;
        const TArtifactTraits& t = akArtifactTraits[id];
        view.details.quality[i] = t.m_class;
        view.details.component[i] = t.m_targetCombo >= 0 || t.m_comboType >= 0;
        const int spell = view.inventory.packSpells[i];
        if (unsigned(spell) < kNumSpells)
            view.details.level[i] = akSpellTraits[spell].m_level;
    }
}

// A replacement resolves one physical position. The forbidden result
// ends the sequence before a second roll can consume random state.
bool transformItem(const Listener& listener, const Turn& e, const TurnResult& r, int& reply)
{
    const int slot = r.equip.slot, id = r.equip.item;
    if (e.subject != TurnSubjectHero || e.player != giCurPlayer || unsigned(e.hero.id) >= kNumHeroes ||
        directChanges(r) || joinRequested(r.join) || r.forecast.write || r.forecast.week ||
        memoryRequested(r) || useRequested(r.use) || id < 7 || id > 128 ||
        (slot >= eArtifactSlotWarMachine1 && slot <= eArtifactSlotSpellbook)) {
        rejectRequest(listener, "a transformation requires one occupied slot and an ordinary artifact");
        return false;
    }
    hero& h = *gpGame->GetHero(THeroID(e.hero.id));
    const TArtifactSlot at = TArtifactSlot(slot);
    const type_artifact old = h.get_artifact(at);
    if (h.id != e.hero.id || h.playerOwner != e.player || !matchesInventory(e.hero.inventory, h) ||
        old.type < 0 || old.type > 128 || !akArtifactTraits[id].m_name) {
        rejectRequest(listener, "invalid item or stale transformation");
        return false;
    }
    if (gpGame->reservedArtifactInfo[id])
        return false;
    if (old.type == id) {
        reply = 0;
        return true;
    }
    // A real removal revokes a scroll's borrowed spell but preserves
    // permanent knowledge. Preview the destination before consuming it.
    if (!h.canReplaceArtifactInSlot(id, slot))
        return false;
    h.remove_artifact(at);
    if (h.equip_artifact(type_artifact(TArtifact(id)), at))
        return true;
    h.equip_artifact(old, at);
    return false;
}

bool exchangeItem(const Listener& listener, const Turn& e, const TurnResult& r)
{
    if (e.subject != TurnSubjectHero || e.player != giCurPlayer || unsigned(e.hero.id) >= kNumHeroes ||
        directChanges(r) || joinRequested(r.join) || r.forecast.write || r.forecast.week || memoryRequested(r) ||
        unsigned(r.use.slot) >= unsigned(r.use.packed ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots)) {
        rejectRequest(listener, "item use requires a separate request for a hero's slot");
        return false;
    }
    const Inventory& bag = e.hero.inventory;
    const int slot = r.use.slot;
    const int item = r.use.packed ? bag.pack[slot] : bag.body[slot];
    const int spell = r.use.packed ? bag.packSpells[slot] : bag.bodySpells[slot];
    hero& h = *gpGame->GetHero(THeroID(e.hero.id));
    if (h.id != e.hero.id || h.playerOwner != e.player || !matchesInventory(bag, h) ||
        !canUseItem(h, r.use, item, spell)) {
        rejectRequest(listener, "invalid item, hero or reward");
        return false;
    }
    return useItem(h, r.use, item, spell);
}

bool applyRequest(const Listener& listener, const MemoryActor& actor,
                  const Turn& e, const TurnResult& r, int& reply)
{
    reply = 1;
    if (transferRequested(r.transfer)) {
        transferFunds(listener, actor, e, r);
        return false;
    }
    if (r.equip.item || r.equip.slot)
        return transformItem(listener, e, r, reply);
    if (prizeRequested(r.hero.prize) || r.use.gain == ItemGainExchange) {
        bool mixed = joinRequested(r.join) || r.forecast.write || r.forecast.week || memoryRequested(r);
        for (int i = 0; i <= NUM_RESOURCES; ++i)
            if (r.payment.change[i])
                mixed = true;
        if (mixed) {
            rejectRequest(listener, "a prize requires a separate inspected-hero response");
            return false;
        }
        return turnPrize(listener, actor, e, r);
    }
    if (useRequested(r.use))
        return exchangeItem(listener, e, r);
    if (r.forecast.write || r.forecast.week) {
        if (!r.forecast.write || e.phase != TurnPhaseBegin || !e.first || e.subject != TurnSubjectSummary ||
            e.step || e.player != giCurPlayer || e.magicWeek != read(CurrentMagicWeek, 0) ||
            directChanges(r) || joinRequested(r.join) || memoryRequested(r)) {
            rejectRequest(listener, "a forecast requires a separate first-seat opening request");
            return false;
        }
        PendingMemory pending;
        const int rows = int(r.forecast.week != 0) - int(e.magicWeek != 0);
        if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
            return false;
        store(CurrentMagicWeek, 0, r.forecast.week);
        return true;
    }
    if (joinRequested(r.join))
        return offerGuests(listener, actor, e, r, reply);
    if (!changeRequested(r))
        return false;
    if (heroGrant(r.hero) && !canGrant(e, r.hero)) {
        rejectRequest(listener, "a hero grant requires a current hero and room for every gain");
        return false;
    }
    if (e.player < 0) {
        for (int resource = 0; resource <= NUM_RESOURCES; ++resource)
            if (r.payment.change[resource]) {
                rejectRequest(listener, "the day has no player treasury");
                return false;
            }
    } else if (!canAdjust(e.wallet, r.payment)) {
        rejectRequest(listener, "turn payment exceeds the available stock or capacity");
        return false;
    }
    PendingArmy troops;
    if (e.subject != TurnSubjectHero) {
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
            if (hasTroopChange(r.army[slot])) {
                rejectRequest(listener, "an army change requires a hero");
                return false;
            }
    } else if (!troops.prepare(e.hero.id, e.player, e.army, r.army)) {
        rejectRequest(listener, "turn change requires an occupied stack and a valid final count");
        return false;
    }
    PendingMemory pending;
    const int rows = walletRows(e.wallet, r.payment) + troops.rows();
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
        return false;
    if (e.player >= 0)
        applyChange(e.wallet, r.payment);
    troops.apply();
    commitMemory(pending);
    if (heroGrant(r.hero)) {
        hero& h = *gpGame->GetHero(THeroID(e.hero.id));
        h.mana = short(h.mana + r.hero.mana);
        h.currMobility += r.hero.movement;
        // Level-up can dispatch another rule or replace an actor. It is
        // the last operation before the walk checks the seat again.
        if (r.hero.experience)
            h.GiveExperience(r.hero.experience, true, r.hero.capNotice != 0);
    }
    if (e.interactive && e.subject == TurnSubjectHero && actor.current() && activeListener(listener))
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
            if (r.army[slot].replace) {
                refreshDialog();
                break;
            }
    return true;
}

bool distribution(int phase)
{
    return phase == TurnPhaseWeekly || phase == TurnPhaseDefeat;
}

bool mapPhase(int phase)
{
    return phase == TurnPhaseDay || phase == TurnPhaseRestore || distribution(phase);
}

bool localTurn(int phase, int player)
{
    return !mapPhase(phase) && phase != TurnPhaseSettle && player == giCurPlayer &&
           !gbGoSolo && gpGame->IsLocalHuman(player) && gpGame->GetLocalPlayerGamePos() == player;
}

bool onRoster(int player, int heroId)
{
    const playerData& p = gpGame->player[player];
    if (unsigned(p.numHeroes) <= playerData::HERO_SLOT_COUNT)
        for (int i = 0; i < p.numHeroes; ++i)
            if (p.heroes[i] == heroId)
                return true;
    return false;
}

} // namespace

void newWeek()
{
    TurnOrder(TurnPhaseWeekly, -1, false).finish();
}

void playerDefeated(int player)
{
    TurnOrder(TurnPhaseDefeat, -1, false, player).finish();
}

void resetTurnOrder()
{
    restoreDimensionDoor();
    previousSeat = -1;
    firstSeat = false;
}

void beginDay()
{
    firstSeat = true;
}

bool opensDay()
{
    const bool first = firstSeat;
    firstSeat = false;
    return first;
}

// Consume the handoff before any delivery. In particular the last computer
// player of the previous day has already collected the new day's income.
bool settleTurn(bool first)
{
    const int from = previousSeat;
    previousSeat = -1;
    if (unsigned(from) >= kNumPlayers)
        return true;
    TurnOrder settlement(TurnPhaseSettle, from, first);
    return settlement.finish();
}

void handOver(int from)
{
    previousSeat = from;
    if (gpCurPlayer->IsHuman() && !gpCurPlayer->IsLocalHuman())
        settleTurn(firstSeat);
}

TurnOrder::TurnOrder(TurnPhaseNames phase, int player, bool first, int defeated, Occasion* rules, int base)
    : m_phase(phase), m_player(player), m_seat(giCurPlayer), m_defeated(defeated), m_first(first),
      m_actor(mapPhase(phase) ? MemoryActor::forMap() : MemoryActor::forPlayer(player)),
      m_rules(m_actor.current() ? rules : NULL), m_base(base), m_state(Inactive)
{
    if ((mapPhase(phase) ? player == -1 : unsigned(player) < kNumPlayers) &&
        (phase == TurnPhaseDefeat ? unsigned(defeated) < kNumPlayers && gpGame->playerDead[defeated] : defeated == -1) &&
        firstListener(onTurn, m_listener) && m_actor.current())
        m_state = Pending;
}

bool TurnOrder::current() const
{
    return m_seat == giCurPlayer && m_actor.current() &&
           (m_state != Pending || activeListener(m_listener));
}

// A rematch invalidates every pending reply from the previous attempt.
// Only the seat may resume, with a new snapshot for the next subject.
void TurnOrder::resumeBattle(int day)
{
    if (!m_actor.current() && m_state == Pending && m_actor.sameMap() && m_player >= 0 &&
        m_seat == giCurPlayer && gpGame->get_current_turn() == day && activeListener(m_listener))
        m_actor = MemoryActor::forPlayer(m_player);
}

// A walk belongs to the requesting module even when several modules
// subscribe to the more detailed event.
bool TurnOrder::handlerFor(Event event, Listener& handler) const
{
    if (!firstListener(event, handler))
        return false;
    do {
        if (!strcmp(handler.module, m_listener.module))
            return true;
    } while (nextListener(handler));
    return false;
}

// The priority of the next rule on the general hook, on the scale of this phase.
bool TurnOrder::ruleDue(int priority, bool drain, int& waiting) const
{
    if (!m_rules || !m_rules->next(waiting))
        return false;
    waiting -= m_base;
    return drain ? !m_base || waiting > 0 : waiting > priority;
}

// A rule may fight. A rematch renews the actor, as in resumeBattle.
void TurnOrder::runRule()
{
    m_rules->run();
    if (!m_actor.current() && m_actor.sameMap() && m_seat == giCurPlayer)
        m_actor = mapPhase(m_phase) ? MemoryActor::forMap() : MemoryActor::forPlayer(m_player);
}

bool TurnOrder::advance(int priority, bool drain)
{
    int waiting = 0;
    if (m_state == Inactive && (!m_rules || !m_rules->next(waiting)))
        return true;
    if (m_state == Interrupted || !current()) {
        m_state = Interrupted;
        return false;
    }
    for (;;) {
        const bool subscriber = m_state == Pending && (drain || m_listener.priority > priority);
        const bool rule = ruleDue(priority, drain, waiting) && (!subscriber || waiting > m_listener.priority);
        if (!rule && !subscriber)
            return true;
        if (rule)
            runRule();
        else if (m_phase != TurnPhaseStarting || subscribed(onTurnActor, m_listener.module))
            visit(-1);
        if (!current()) {
            m_state = Interrupted;
            return false;
        }
        if (!rule && !nextListener(m_listener))
            m_state = Complete;
    }
}

void TurnOrder::heroes(int walk, bool refresh)
{
    int ids[kNumHeroes];
    int count = 0;
    if (walk == WalkRoster) {
        const playerData& p = gpGame->player[m_player];
        if (unsigned(p.numHeroes) > playerData::HERO_SLOT_COUNT) {
            rejectRequest(m_listener, "invalid player roster size");
            return;
        }
        bool seen[kNumHeroes] = {false};
        for (int i = 0; i < p.numHeroes; ++i) {
            const int id = p.heroes[i];
            if (unsigned(id) < kNumHeroes && !seen[id]) {
                seen[id] = true;
                ids[count++] = id;
            }
        }
    } else {
        for (int id = 0; id < kNumHeroes; ++id)
            if (gpGame->GetHero(THeroID(id))->playerOwner == m_player)
                ids[count++] = id;
    }
    // A listener never receives a replacement for a departed hero.
    int slot;
    for (slot = 0; slot < count && current(); ++slot)
        visit(ids[slot], NULL, walk);
    if (refresh && current())
        refreshDialog();
    const bool rank = walk == WalkRanking;
    if ((!rank && walk != WalkHeroesThenSummary) || !current())
        return;

    // A grant can level a hero. Reacquire the original actors, including
    // garrisons, before offering the listener their bare primary skills.
    TurnCandidates candidates = {0};
    for (slot = 0; rank && slot < count && candidates.count < 20 && current(); ++slot) {
        const MemoryActor actor = MemoryActor::forHero(ids[slot], m_player);
        if (!actor.current())
            continue;
        TurnCandidate candidate = {0};
        heroCandidate(candidate, ids[slot]);
        if (actor.current())
            candidates.heroes[candidates.count++] = candidate;
    }
    if (current())
        visit(-1, rank ? &candidates : NULL, walk);
}

// Each pass snapshots its locations before the first delivery. Later
// passes see the preceding edits. A moved or removed object is skipped.
void TurnOrder::objects(const Turn& e, const TurnResult& r)
{
    const TurnObjects& request = r.objects;
    if ((e.phase != TurnPhaseDay && e.phase != TurnPhaseBegin && e.phase != TurnPhaseReady &&
         !distribution(e.phase)) || !validSelectors(request)) {
        rejectRequest(m_listener, "invalid object selection or turn phase");
        return;
    }
    NewfullMap& map = gpGame->worldMap;
    const int size = map.GetMapSize();
    if (!NewfullMap::canPlaySize(size) || !map.cell(0, 0, 0))
        return;
    if (!objectWalkReady(m_listener, e, r))
        return;
    std::vector<SiteMatch> points;
    for (int first = 0; first < request.count; ) {
        int stop = first + 1;
        while (stop < request.count && request.rows[stop].together)
            ++stop;
        points.clear();
        int totals[16] = {0}, replacements[16] = {0};
        for (int z = 0; z < map.GetNumLevels(); ++z)
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    const NewmapCell& c = *map.cell(x, y, z);
                    for (int i = first; i < stop; ++i) {
                        const TurnSelection& s = request.rows[i];
                        if (matchesObject(c, s.kind, s.subtype, s.exposedOnly != 0)) {
                            SiteMatch hit;
                            hit.point = type_point(x, y, z);
                            hit.row = i;
                            hit.subtype = c.objectIndex;
                            hit.object = c.object_type_index;
                            ++totals[i];
                            points.push_back(hit);
                            break;
                        }
                    }
                }
        for (unsigned h = 0; h < points.size(); ++h) {
            if (!current())
                return;
            const SiteMatch& site = points[h];
            const TurnSelection& selector = request.rows[site.row];
            NewmapCell& cell = *map.cell(site.point);
            if (unsigned(cell.object_type_index) != site.object ||
                !matchesObject(cell, selector.kind, site.subtype, selector.exposedOnly != 0))
                continue;
            const int row = site.row;
            if (selector.exposedOnly) {
                if (!visitObject(e, cell, site.point, row, totals[row], replacements[row], request))
                    return;
            } else {
                Uncovered below(&cell);
                if (!visitObject(e, cell, site.point, row, totals[row], replacements[row], request))
                    return;
            }
        }
        first = stop;
    }
    if (current())
        objectWalkDone(m_listener, e, r);
}

bool TurnOrder::visitObject(const Turn& summary, NewmapCell& cell, const type_point& p, int row, int total,
                            int& replacements, const TurnObjects& request)
{
    Turn e = summary;
    e.subject = TurnSubjectObject;
    e.interactive = false;
    e.step = e.reply = 0;
    e.site.row = row;
    e.site.total = total;
    e.site.replacements = replacements;
    e.site.x = p.x;
    e.site.y = p.y;
    e.site.z = p.z;
    e.site.kind = cell.type;
    e.site.subtype = cell.objectIndex;
    if (distribution(m_phase)) {
        snapshotHarvest(e.harvest,cell,-1);
        e.site.owner = e.harvest.owner;
    }
    if (cell.type == MONSTER)
        turnMonster(e, cell, p, request.upgrades != 0);
    if (cell.type == MINE && unsigned(cell.extraInfo) < gpGame->minePool.size())
        e.site.owner = gpGame->minePool[cell.extraInfo].playerOwner;
    if (cell.type == TOWN && unsigned(cell.extraInfo) < gpGame->townPool.size())
        e.site.owner = gpGame->townPool[cell.extraInfo].playerOwner;
    // A bank refill and a price request each entitle the same listener to
    // one more pass at this site. A quote alone never changes the map.
    for (int pass = 0; pass < 2; ++pass) {
        if (m_phase == TurnPhaseDay) {
            memset(&e.guard, 0, sizeof(e.guard));
            snapshotGuards(e.guard, cell, p);
            e.guard.fresh = pass != 0;
        }
        TurnResult r = {0};
        if (!emitOne(m_listener, e, r) || !current())
            return false;
        const bool quote = r.monster.action == MonsterChangeQuote;
        if (*r.chat || r.dailyNotice || r.offer || r.send || (r.compare && !quote) ||
            creatureRequested(r.creature) || r.refresh || r.claimWeek ||
            r.step || r.prompt.kind != PromptNone || !validPrompt(r.prompt) || walkRequested(r) ||
            rankingRequested(r.ranking) || changeRequested(r) || transferRequested(r.transfer)) {
            rejectRequest(m_listener, "an object response can change only its current site");
            return false;
        }
        if (harvestEdits(r.harvest)) {
            int rows = 0;
            if (!distribution(m_phase) || guardEdits(r.guard) || monsterEdits(r) ||
                gpGame->get_current_turn() != e.day || !checkHarvest(e.harvest,r.harvest,cell,-1,rows)) {
                rejectRequest(m_listener,"invalid delivery or changed stock");
                return false;
            }
            PendingMemory pending;
            if (!prepareMemory(m_listener,m_actor,e.memory,r.memory,pending,rows))
                return false;
            applyHarvest(e.harvest,r.harvest,cell,-1);
            commitMemory(pending);
            return true;
        }
        if ((request.replace && (guardEdits(r.guard) || (monsterEdits(r) && !r.monster.action))) ||
            (!request.replace && r.monster.action)) {
            rejectRequest(m_listener, "a replacement walk accepts only quotes and their replacements");
            return false;
        }
        if (quote) {
            if (!request.replace || pass || r.monster.keepLoot || r.monster.count || r.monster.upgrade ||
                r.monster.recordCap || guardEdits(r.guard) || e.site.kind != MONSTER) {
                rejectRequest(m_listener, "a creature quote must be the first and only request at this stack");
                return false;
            }
            if (e.monster.custom || r.compare == e.site.subtype || !unitAvailable(r.compare))
                return true;
            e.monster.target = r.compare;
            e.monster.comparison = akCreatureTypeTraits[r.compare].baseFightValue;
            continue;
        }
        if (!guardEdits(r.guard))
            return !monsterEdits(r) || applyMonster(m_listener, e, r, cell, p, replacements);
        if (m_phase != TurnPhaseDay || monsterEdits(r) || gpGame->get_current_turn() != e.day ||
            !applyGuards(e.guard, r.guard, cell, p)) {
            rejectRequest(m_listener, "invalid guards, timer or treasure for this object");
            return false;
        }
        if (e.guard.kind != GuardKindBank || r.guard.action != GuardActionRefill)
            return true;
    }
    return true;
}

// Special walks have one authority. A proposal cannot quietly attach
// a withdrawal, a second traversal or a change to an unrelated subject.
static bool isolatedOrder(const TurnResult& r)
{
    return !*r.chat && !r.dailyNotice && !r.step && r.prompt.kind == PromptNone && validPrompt(r.prompt) && !walkRequested(r) &&
           !guardEdits(r.guard) && !harvestEdits(r.harvest) && !monsterEdits(r) && !r.claimWeek && !r.refresh && !creatureRequested(r.creature) && !rankingRequested(r.ranking) &&
           !transferRequested(r.transfer) && !changeRequested(r) && !r.compare;
}

static TArtifact* marketSlot(const TurnOffer& offer)
{
    if (offer.market == -1)
        return &gpGame->marketArtifacts[offer.slot];
    if (unsigned(offer.market) >= gpGame->BlackMarkets.size())
        return NULL;
    return &gpGame->BlackMarkets[offer.market].artifacts[offer.slot];
}

// Share the map's draw-without-replacement pool. A merchant cannot
// fall back to another class when this one has no legal, priced item.
static int marketArtifact(int category)
{
    int eligible[kNumArtifacts], fresh[kNumArtifacts];
    int count = 0, left = 0;
    for (int i = 0; i < kNumArtifacts; ++i) {
        const TArtifactTraits& t = akArtifactTraits[i];
        if (t.m_disabled || !(t.m_class & category) || t.m_cost <= 0 || gpGame->reservedArtifactInfo[i])
            continue;
        eligible[count++] = i;
        if (!gpGame->artifactAllocInfo[i])
            fresh[left++] = i;
    }
    if (!count)
        return eArtifactNone;
    if (!left)
        for (int j = 0; j < count; ++j)
            gpGame->artifactAllocInfo[eligible[j]] = false;
    const int id = left ? fresh[Random(0,left-1)] : eligible[Random(0,count-1)];
    gpGame->artifactAllocInfo[id] = true;
    return id;
}

void TurnOrder::markets(const Turn& summary)
{
    Turn e = summary;
    e.interactive = false;
    e.step = e.reply = 0;
    e.subject = TurnSubjectOffer;
    const int count = gpGame->BlackMarkets.size();
    for (int market = -1; market < count; ++market) {
        for (int slot = 0; slot < MARKET_ARTIFACT_COUNT; ++slot) {
            TurnOffer& offer = e.offer;
            offer.market = market;
            offer.slot = slot;
            offer.attempt = offer.price = 0;
            offer.quality = OfferOrderNone;
            offer.item = eArtifactNone;
            const TArtifact* previous = marketSlot(offer);
            if (!previous || *previous != eArtifactNone)
                continue;
            for (;;) {
                TurnResult r = {0};
                if (!emitOne(m_listener, e, r) || !current())
                    return;
                TArtifact* place = marketSlot(offer);
                if (!place || *place != eArtifactNone || e.day != gpGame->get_current_turn())
                    return;
                if (!isolatedOrder(r) || r.send || (r.offer == OfferOrderAccept && !offer.attempt)) {
                    rejectRequest(m_listener, "a market order requires a vacant slot and a current offer");
                    return;
                }
                if (r.offer == OfferOrderNone)
                    break;
                if (r.offer == OfferOrderAccept) {
                    *place = TArtifact(offer.item);
                    break;
                }
                if (offer.attempt || r.offer < OfferOrderTreasure || r.offer > OfferOrderRelic)
                    break;
                const int item = marketArtifact(1 << r.offer);
                if (unsigned(item) >= kNumArtifacts)
                    break;
                ++offer.attempt;
                offer.quality = r.offer;
                offer.item = item;
                offer.price = akArtifactTraits[item].m_cost;
            }
        }
    }
}

static bool stockView(TurnStock& s, int player)
{
    if (unsigned(s.source) >= gpGame->generatorPool.size() || unsigned(s.town) >= gpGame->townPool.size())
        return false;
    const generator& source = gpGame->generatorPool[s.source];
    const town& target = gpGame->townPool[s.town];
    if (source.get_owner() != player || source.genClass != s.kind || target.playerOwner != player ||
        target.id != s.town || unsigned(target.townType) >= kNumTownTypes)
        return false;
    s.unit = source.type[s.slot];
    s.count = source.population[s.slot];
    if (!unitAvailable(s.unit) || s.count <= 0)
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[s.unit];
    s.faction = t.townType;
    s.fight = t.baseFightValue;
    s.tier = t.level;
    if (unsigned(s.tier) >= kNumCreatureTypesPerTown)
        return false;
    s.townType = target.townType;
    const int better = s.tier + kNumCreatureTypesPerTown;
    s.basic = gDwellingType[s.townType][s.tier];
    s.upgraded = gDwellingType[s.townType][better];
    s.basicBuilt = target.HasBuilding(DWELLING_0_ID + s.tier, true);
    s.upgradeBuilt = target.HasBuilding(DWELLING_0_UPG_ID + s.tier, true);
    s.basicCount = target.population[s.tier];
    s.upgradedCount = target.population[better];
    return true;
}

// Reacquire both ends. Only a dwelling's own unit or its real upgrade
// can be placed. Either the complete stock fits, or neither count moves.
static bool deliverStock(const TurnStock& s, int player, int action)
{
    TurnStock now = s;
    if (!stockView(now, player) || memcmp(&now, &s, sizeof(now)) || s.townType != s.faction)
        return false;
    const bool upgrade = action == StockOrderKindUpgraded;
    if (upgrade ? !s.upgradeBuilt || !unitAvailable(s.upgraded) || (s.unit != s.basic && s.unit != s.upgraded)
                : !s.basicBuilt || s.unit != s.basic)
        return false;
    const int bin = s.tier + (upgrade ? kNumCreatureTypesPerTown : 0);
    short& population = gpGame->townPool[s.town].population[bin];
    if (population < 0 || population > SHRT_MAX - s.count)
        return false;
    population += s.count;
    gpGame->generatorPool[s.source].population[s.slot] = 0;
    return true;
}

void TurnOrder::dwellings(const Turn& summary, int compare)
{
    const playerData& p = gpGame->player[m_player];
    if (unsigned(p.numTowns) > playerData::TOWN_SLOT_COUNT) {
        rejectRequest(m_listener, "invalid town roster size");
        return;
    }
    Turn e = summary;
    e.interactive = false;
    e.step = e.reply = 0;
    e.subject = TurnSubjectStock;
    TurnStock& s = e.stock;
    s.comparison = unitAvailable(compare) ? akCreatureTypeTraits[compare].baseFightValue : -1;
    const int kinds[] = { CREATURE_GENERATOR_1, CREATURE_GENERATOR_4 };
    for (int pass = 0; pass < 2; ++pass) {
        s.kind = kinds[pass];
        for (s.source = 0; s.source < gpGame->generatorPool.size(); ++s.source) {
            const generator& source = gpGame->generatorPool[s.source];
            if (source.genClass != s.kind || source.get_owner() != m_player)
                continue;
            for (s.slot = 0; s.slot < GENERATOR_CREATURE_SLOTS; ++s.slot) {
                if (source.population[s.slot] <= 0)
                    continue;
                for (int i = 0; i < p.numTowns; ++i) {
                    s.town = p.towns[i];
                    if (!stockView(s, m_player))
                        continue;
                    TurnResult r = {0};
                    if (!emitOne(m_listener, e, r) || !current() || e.day != gpGame->get_current_turn())
                        return;
                    if (!isolatedOrder(r) || r.offer) {
                        rejectRequest(m_listener, "a stock order can only move the displayed recruits");
                        return;
                    }
                    if (r.send == StockOrderKindNone)
                        continue;
                    if (r.send != StockOrderKindHold && !deliverStock(s, m_player, r.send)) {
                        rejectRequest(m_listener, "the current town cannot take this dwelling stock");
                        return;
                    }
                    break;
                }
            }
        }
    }
}

// Ordinary walks need equipment IDs only. Read the spellbook, artifact
// tables and army traits only for a listener inspecting the full hero.
void snapshotHero(TurnHero& dst, const hero& h, bool inspect)
{
    memset(&dst, 0, sizeof(dst));
    dst.id = h.id;
    dst.faction = unsigned(h.hero_class) < kNumHeroClasses ? h.hero_class / 2 : -1;
    dst.basic = dst.upgraded = -1;
    if (unsigned(dst.faction) < kNumTownTypes) {
        dst.basic = gDwellingType[dst.faction][0];
        dst.upgraded = gDwellingType[dst.faction][kNumCreatureTypesPerTown];
    }
    dst.level = h.Level;
    dst.luck = h.GetLuck(NULL, false, false);
    dst.specialty = unsigned(h.id) < kNumHeroes && akHeroSpecificAbilities[h.id].m_type == eHeroAbilitySecondarySkill
        ? int(akHeroSpecificAbilities[h.id].m_skill) : -1;
    dst.experience = h.experience;
    dst.mana = h.mana;
    dst.maxMana = manaLimit(h);
    dst.movement = h.currMobility;
    strncpy(dst.name, h.name, sizeof(dst.name) - 1);
    dst.female = h.get_sex() == eSexFemale;
    snapshotInventory(dst.inventory, h);
    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        dst.skills[i] = h.SSLevel[i];
    if (!inspect)
        return;
    inspectPack(dst, h);
    dst.full = h.numSSs >= maxSkills();
    dst.placed = h.mapX >= 0 && h.mapY >= 0;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        dst.raw[i] = h.GetStoredPrimarySkill(i);
        dst.room[i] = primaryRoom(&h, i);
    }
    for (i = 0; i < kNumSpells; ++i)
        dst.spells[i] = h.is_in_spellbook(SpellID(i));
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const int unit = h.heroArmy.armies[i];
        if (unitAvailable(unit))
            dst.attributes[i] = akCreatureTypeTraits[unit].attributes;
    }
}

bool TurnOrder::snapshot(Turn& e, const MemoryActor& actor, int heroId, const TurnCandidates* candidates,
                         bool inspect) const
{
    calendar(e, m_phase, m_player, m_first);
    e.defeated = m_defeated;
    if (m_player >= 0 && !snapshotWallet(e.wallet, m_player))
        return false;
    if (heroId >= 0) {
        const hero& h = *gpGame->GetHero(THeroID(heroId));
        if (h.id != heroId)
            return false;
        e.subject = TurnSubjectHero;
        snapshotHero(e.hero, h, inspect);
        if (!snapshotArmy(e.army, h))
            return false;
    }
    if (candidates) {
        e.subject = TurnSubjectRanking;
        e.candidates = *candidates;
    }
    e.interactive = !candidates && m_phase != TurnPhaseStarting && localTurn(m_phase, m_player);
    return readMemory(m_listener, actor, e.memory);
}

// A step is private to this subject and listener. No VM stack, hero
// reference or transient answer outlives the dispatch that created it.
void TurnOrder::visit(int heroId, const TurnCandidates* candidates, int walk)
{
    const bool roster = walk == WalkRoster;
    const bool afterHeroes = heroId < 0 && (walk == WalkHeroesThenSummary || walk == WalkRanking);
    const bool contracts = m_phase == TurnPhaseBegin && m_player == giCurPlayer && gpAdvManager &&
        provides(m_listener, "contracts");
    MemoryActor actor = heroId < 0 ? m_actor : MemoryActor::forHero(heroId, m_player);
    const int day = gpGame->get_current_turn();
    int step = 0, reply = 0, prompts = 0;
    for (int call = 1; ; ++call) {
        if (!current() || !actor.current() || day != gpGame->get_current_turn() ||
            (roster && !onRoster(m_player, heroId)))
            return;
        Turn e = {0};
        if (!snapshot(e, actor, heroId, candidates, walk == WalkInventories))
            return;
        e.afterActors = walk == WalkActors;
        if (afterHeroes && !candidates) {
            e.subject = TurnSubjectAfterHeroes;
            if (!contracts)
                e.interactive = false;
        }
        if (contracts)
            snapshotContracts(e);
        e.step = step;
        e.reply = reply;
        TurnResult r = {0};
        if (!emitOne(m_listener, e, r) || !current() || !actor.current())
            return;
        if (m_phase == TurnPhaseStarting && (r.step || r.prompt.kind != PromptNone ||
            (r.walk != WalkNone && r.walk != WalkActors) || changeRequested(r) ||
            transferRequested(r.transfer) || rankingRequested(r.ranking))) {
            rejectRequest(m_listener, "the starting phase accepts only an initial actor walk");
            return;
        }
        if (harvestEdits(r.harvest)) {
            rejectRequest(m_listener, "a harvest requires an object walk");
            return;
        }
        if (guardEdits(r.guard)) {
            rejectRequest(m_listener, "guard changes require an object walk");
            return;
        }
        if ((r.step || r.prompt.kind != PromptNone) && (monsterEdits(r) || r.claimWeek || r.refresh ||
            r.offer || r.send || r.compare || creatureRequested(r.creature) || m_phase == TurnPhaseRestore)) {
            rejectRequest(m_listener, "a turn step cannot include a walk or table change");
            return;
        }
        if (!validPrompt(r.prompt)) {
            rejectRequest(m_listener, "invalid turn prompt");
            return;
        }
        if (r.resolve) {
            // A receipt can accompany one encounter. It never grants
            // unrelated edits, a second dialogue or a walk.
            TurnResult only = {0};
            only.resolve = r.resolve;
            only.step = r.step;
            if (r.resolve == ContractAmbush && r.hero.prize.kind == PrizeEncounter)
                only.hero.prize = r.hero.prize;
            if (!contracts || (r.step && call >= 24) || memcmp(&r,&only,sizeof r) || !settleContract(e, r)) {
                rejectRequest(m_listener,"invalid or expired turn contract");
                return;
            }
            if (r.hero.prize.kind == PrizeEncounter) {
                resumeBattle(day);
                if (!current() || !actor.sameMap())
                    return;
                actor = MemoryActor::forHero(heroId, m_player);
            }
            if (!r.step)
                return;
            step = r.step;
            reply = 1;
            continue;
        }
        if (r.scatter || searchRequested(r.search)) {
            const bool alone = !e.step && e.phase == TurnPhaseReady && e.player == giCurPlayer && e.day > 1 &&
                provides(m_listener, "followers") && !r.dailyNotice && !*r.chat &&
                r.prompt.kind == PromptNone && !walkRequested(r) && !rankingRequested(r.ranking) &&
                !monsterEdits(r) && !r.claimWeek && !r.refresh && !r.offer && !r.send && !r.compare &&
                !creatureRequested(r.creature) && !transferRequested(r.transfer) &&
                !gameplayRequested(r) && !memoryRequested(r);
            if (!alone || (r.scatter ? (e.subject != TurnSubjectSummary || searchRequested(r.search)) :
                          (!roster || e.subject != TurnSubjectHero || r.step || !validSearch(r.search)))) {
                rejectRequest(m_listener,"placement or search requires its own ready turn request");
                return;
            }
            if (r.scatter) {
                if (!scatterSite(m_listener) || !r.step)
                    return;
                step = r.step;
                reply = 1;
                continue;
            }
            searchEncounters(m_listener,*gpGame->GetHero(THeroID(heroId)), r.search, e.interactive != 0);
            resumeBattle(day);
            return;
        }
        if (r.dailyNotice || *r.chat) {
            if (!e.interactive || e.phase != TurnPhaseBegin || e.subject != TurnSubjectSummary ||
                r.step || (r.prompt.kind != PromptNone && r.prompt.kind != PromptNotice) ||
                monsterEdits(r) || r.claimWeek || r.refresh || creatureRequested(r.creature) ||
                r.offer || r.send || r.compare || walkRequested(r) || rankingRequested(r.ranking) ||
                transferRequested(r.transfer) || changeRequested(r) || (r.prompt.kind == PromptNotice && prompts >= 16)) {
                rejectRequest(m_listener, "a turn announcement requires a separate local human opening request");
                return;
            }
            if (!postTurnNotice(m_listener, e, r) || r.prompt.kind == PromptNone)
                return;
        }
        if (r.step && call >= 24) {
            rejectRequest(m_listener, "too many turn steps for one subject");
            return;
        }
        if (r.prompt.kind != PromptNone) {
            if (!e.interactive) {
                rejectRequest(m_listener, "a turn prompt requires an active local human");
                return;
            }
            if (monsterEdits(r) || r.claimWeek || walkRequested(r) || rankingRequested(r.ranking) || transferRequested(r.transfer) ||
                changeRequested(r) || (!r.step && r.prompt.kind != PromptNotice)) {
                rejectRequest(m_listener, "a turn prompt requires a separate request and a step for an answer");
                return;
            }
            if (++prompts > 16) {
                rejectRequest(m_listener, "too many turn prompts for one subject");
                return;
            }
            const Prompt prompt = r.prompt;
            reply = showPrompt(prompt);
            if (!current())
                return;
            if (!actor.current() || !localTurn(m_phase, m_player) || day != gpGame->get_current_turn() ||
                (roster && !onRoster(m_player, heroId))) {
                rejectRequest(m_listener, "a turn prompt lost its subject");
                return;
            }
            if (!r.step)
                return;
            if (contracts) {
                const TurnContracts previous = e.contracts;
                snapshotContracts(e);
                if (memcmp(&previous,&e.contracts,sizeof previous))
                    return;
            }
            if (e.hero.inspected) {
                const hero& h = *gpGame->GetHero(THeroID(e.hero.id));
                TurnHero touched;
                snapshotHero(touched, h);
                if (memcmp(&touched, &e.hero, sizeof(touched)) || !matchesArmy(e.army, h.heroArmy)) {
                    rejectRequest(m_listener, "a turn prompt lost its equipment or troops");
                    return;
                }
            }
        } else if (r.step) {
            if (afterHeroes || walkRequested(r) || rankingRequested(r.ranking) ||
                transferRequested(r.transfer) || !gameplayRequested(r)) {
                rejectRequest(m_listener, "a turn step requires a prompt or a gameplay change");
                return;
            }
            if (!applyRequest(m_listener, actor, e, r, reply))
                return;
        } else {
            complete(e, r, actor, candidates);
            return;
        }
        step = r.step;
    }
}

void TurnOrder::complete(const Turn& e, const TurnResult& r, const MemoryActor& actor,
                         const TurnCandidates* candidates)
{
    if (m_phase == TurnPhaseRestore || creatureRequested(r.creature)) {
        if ((m_phase != TurnPhaseDay && m_phase != TurnPhaseRestore) || e.subject != TurnSubjectSummary ||
            monsterEdits(r) || r.claimWeek || r.offer || r.send || r.compare || r.refresh ||
            walkRequested(r) || rankingRequested(r.ranking) ||
            changeRequested(r) || transferRequested(r.transfer) ||
            (creatureRequested(r.creature) && !raiseCreature(m_listener, r.creature)))
            rejectRequest(m_listener, "a creature bonus requires its own day or restore summary");
        return;
    }
    const bool heroWalk = r.walk == WalkHeroes || r.walk == WalkRoster || r.walk == WalkInventories ||
                          r.walk == WalkRanking || r.walk == WalkHeroesThenSummary;
    if (r.refresh && (e.subject != TurnSubjectSummary || (r.walk != WalkHeroes && r.walk != WalkRoster && r.walk != WalkInventories) ||
                      (m_phase != TurnPhaseBegin && m_phase != TurnPhaseReady) ||
                      m_player < 0 || !e.players[m_player].localHuman)) {
        rejectRequest(m_listener, "a refresh requires a local human's hero walk");
    } else if (monsterEdits(r) || (r.claimWeek && r.walk != WalkObjects)) {
        rejectRequest(m_listener, "object changes require an object walk");
    } else if (r.offer || r.send || (r.compare && r.walk != WalkDwellings)) {
        rejectRequest(m_listener, "a market or stock order requires its own subject");
    } else if (r.walk != WalkActors && actorRequested(r.actors)) {
        rejectRequest(m_listener, "actor passes require an actor walk");
    } else if (r.walk != WalkObjects && hasSelectors(r.objects)) {
        rejectRequest(m_listener, "object selectors require an object walk");
    } else if (rankingRequested(r.ranking)) {
        const bool clear = e.subject == TurnSubjectSummary && !r.ranking.count &&
                           m_phase == TurnPhaseBegin && m_player >= 0 && !gpGame->IsHuman(m_player);
        if ((!candidates && !clear) || r.walk != WalkNone || changeRequested(r) || transferRequested(r.transfer))
            rejectRequest(m_listener, "a ranking requires a separate response to the hero list");
        else
            saveHeroRanking(m_listener, actor, e, r);
    } else if (candidates) {
        if (r.walk != WalkNone || changeRequested(r) || transferRequested(r.transfer))
            rejectRequest(m_listener, "a hero list accepts only a ranking");
    } else if (r.walk == WalkNone) {
        int reply;
        if (applyRequest(m_listener, actor, e, r, reply) && r.hero.prize.kind == PrizeEncounter)
            resumeBattle(e.day);
    } else if (e.subject != TurnSubjectSummary || changeRequested(r, heroWalk) || transferRequested(r.transfer)) {
        rejectRequest(m_listener, "a walk requires a separate summary request");
    } else if (r.walk == WalkTavern) {
        tavern(e, r);
    } else if (r.walk == WalkActors) {
        actors(e, r.actors);
    } else if (r.walk == WalkObjects) {
        objects(e, r);
    } else if (r.walk == WalkMarkets) {
        if (m_phase == TurnPhaseDay || (m_phase == TurnPhaseReady && m_first))
            markets(e);
        else
            rejectRequest(m_listener, "a market walk requires a map day or its first active player");
    } else if (m_player < 0) {
        rejectRequest(m_listener, "a walk requires a player");
    } else if (r.walk == WalkDwellings) {
        if (m_phase == TurnPhaseSettle || m_player != m_seat)
            rejectRequest(m_listener, "a dwelling walk requires the acting owner");
        else
            dwellings(e, r.compare);
    } else {
        if (r.walk == WalkRanking && (m_phase != TurnPhaseBegin || gpGame->IsHuman(m_player))) {
            rejectRequest(m_listener, "ranking requires a computer player's opening turn");
            return;
        }
        // A nested battle or level window can start this pass again. Publish
        // the listener's own player memory before visiting the first hero.
        if (memoryRequested(r)) {
            PendingMemory pending;
            if (!prepareMemory(m_listener, actor, e.memory, r.memory, pending, 0))
                return;
            commitMemory(pending);
        }
        heroes(r.walk, r.refresh != 0);
    }
}

} // namespace Era
