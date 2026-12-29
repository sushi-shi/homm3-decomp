#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "spelldefs.h"
#include "era.h"
#include "era_turn_order.h"
#include "era_career.h"
#include "era_dialog.h"
#include "era_difficulty.h"
#include "era_changes.h"
#include "era_human_ai.h"
#include "era_relics.h"
#include "module_memory.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {
namespace {

bool receives(int owner, int player, int scope)
{
    return unsigned(owner) < kNumPlayers && !gpGame->playerDead[owner] &&
           (scope == TurnScopeAll || (scope == TurnScopeComputers ? !gpGame->IsHuman(owner) : owner == player));
}

// Upgraded dwellings draw from their own population bin.
int dwelling(town& city, int tier)
{
    if (city.HasBuilding(DWELLING_0_UPG_ID + tier, true))
        return tier + kNumCreatureTypesPerTown;
    return city.HasBuilding(DWELLING_0_ID + tier, true) ? tier : -1;
}

void describeTown(TurnTown& out, town& city, int index)
{
    out.id = index;
    out.faction = city.townType;
    for (int i = 0; i < 7; ++i) {
        const int slot = dwelling(city, i);
        out.dwelling[i] = slot >= 0;
        if (slot >= 0)
            out.population[i] = city.population[slot];
    }
}

// Save the actor's private edits after validating the whole proposal and
// before invoking any game action that can re-enter a rule (notably XP).
struct ActorMemory {
    const Listener* listener;
    const MemoryActor* subject;
    const int* cells;
    const MemoryEdit* edits;

    bool commit(int rows = 0) const
    {
        PendingMemory pending;
        if (!prepareMemory(*listener, *subject, cells, edits, pending, rows))
            return false;
        commitMemory(pending);
        return true;
    }
};

bool grow(town& city, const TurnTown& before, const int* gains, const ActorMemory& memory)
{
    int slots[7], i;
    for (i = 0; i < 7; ++i) {
        if (!gains[i])
            continue;
        slots[i] = dwelling(city, i);
        if (!before.dwelling[i] || slots[i] < 0 || city.population[slots[i]] != before.population[i] ||
            gains[i] > SHRT_MAX - before.population[i])
            return false;
    }
    if (!memory.commit())
        return false;
    for (i = 0; i < 7; ++i)
        if (gains[i])
            city.population[slots[i]] = short(before.population[i] + gains[i]);
    return true;
}

bool validOrder(const TurnActor& e, const TurnActorResult& r, bool supplied)
{
    const int action = r.action;
    const bool supply = action == ActorActionSupply;
    if (!validPrompt(r.prompt) || (r.prompt.kind != PromptNone && (!supply || r.prompt.kind != PromptNotice)) ||
        ((r.trackGrowth || r.join.count || r.join.unit) && !supply) ||
        (r.join.count && (r.join.unit < 0 || r.troops[r.slot] || e.army[r.slot].count)) ||
        (!r.join.count && r.join.unit) ||
        (r.slot && action != ActorActionBless && !r.join.count) || (r.successor && action != ActorActionReplace) ||
        (action != ActorActionPass && (action == ActorActionReplace) != bool(e.founders.active)))
        return false;
    const bool equip = action == ActorActionPrefer || action == ActorActionStow;
    const bool magic = action == ActorActionMagic || action == ActorActionExchange;
    if (action != ActorActionPass && (action == ActorActionGrow) != (e.subject == ActorSubjectTown))
        return false;
    // A grant can finish after a level-up. Dressing can advance through
    // a preference list. Neither continuation can request another grant.
    if (e.cursor && action != ActorActionPass && (supplied ? action != ActorActionMagic : !equip))
        return false;
    if ((r.cursor && ((!equip && action != ActorActionSupply) || r.cursor <= e.cursor)) ||
        (r.experience && action != ActorActionSupply) ||
        ((r.mana || r.book) && action != ActorActionMagic) ||
        (r.count && !magic) || (r.forget && action != ActorActionExchange) ||
        (r.item && !equip) || (r.previous && action != ActorActionPrefer) ||
        (r.keep && action != ActorActionStow))
        return false;
    for (int i = 0; i < 7; ++i)
        if ((r.goods[i] && !supply) || (r.troops[i] && action != ActorActionGrow && !supply))
            return false;
    for (int j = 0; j < 4; ++j) {
        if ((r.primary[j] && action != ActorActionReduce) ||
            (j >= r.count && r.spells[j]))
            return false;
        for (int k = 0; k < j && j < r.count; ++k)
            if (r.spells[j] == r.spells[k])
                return false;
    }
    return true;
}

bool grant(hero& h, const TurnActor& e, const TurnActorResult& r, const ActorMemory& memory)
{
    int i;
    switch (r.action) {
    case ActorActionReplace:
        // A successor is a different hero. Never transfer the founder's state.
        for (i = 0; i < 16; ++i)
            if (r.memory[i].write)
                return false;
        return replaceFounder(h,e,r.successor);
    case ActorActionBless: {
        const int unit = e.army[r.slot].unit;
        if (unit < 0 || !matchesInventory(e.hero.inventory, h) || !matchesArmy(e.army, h.heroArmy) ||
            !memory.commit(!read(PrayerWeek, unit)))
            return false;
        store(PrayerWeek, unit, (gpGame->get_current_turn() - 1) / 7 + 1);
        return true;
    }
    case ActorActionSupply: {
        VisitStack edits[7] = {{0}};
        int growth[7] = {0};
        for (i = 0; i < 7; ++i) {
            if (!r.troops[i])
                continue;
            edits[i].kind = VisitUnitAdjust;
            edits[i].count = r.troops[i];
            const int tier = e.army[i].level;
            if (r.trackGrowth && unsigned(tier) < 7)
                growth[tier] += min(r.troops[i], INT_MAX - growth[tier]);
        }
        if (r.join.count) {
            VisitStack& arrival = edits[r.slot];
            arrival.kind = VisitUnitRecruit;
            arrival.unit = r.join.unit;
            arrival.count = r.join.count;
        }
        PendingArmy troops;
        if (h.experience != e.hero.experience || h.Level != e.hero.level ||
            h.experience > INT_MAX - r.experience || !troops.prepare(h.id, e.player, e.army, edits, false))
            return false;
        int rows = troops.rows();
        for (i = 0; i < 7; ++i)
            if (growth[i] && !read(GatheredTroops, h.id * 7 + i))
                ++rows;
        if (!memory.commit(rows))
            return false;
        troops.apply();
        for (i = 0; i < 7; ++i) {
            if (growth[i]) {
                const int key = h.id * 7 + i;
                const int current = max(0, read(GatheredTroops, key));
                store(GatheredTroops, key, current + min(growth[i], INT_MAX - current));
            }
            if (r.goods[i]) {
                i32& stock = gpGame->player[e.player].resources[i];
                stock = min(i32(INT_MAX - r.goods[i]), stock) + r.goods[i];
            }
        }
        if (r.experience)
            h.GiveExperience(r.experience, true, false);
        return true;
    }
    case ActorActionMagic:
        if (h.mana != e.hero.mana || h.mana + r.mana > SHRT_MAX || (r.mana < 0 && h.mana + r.mana < 0))
            return false;
        if (!memory.commit())
            return false;
        h.mana = short(h.mana + r.mana);
        if (r.book && !h.IsWieldingArtifact(eArtifactSpellbook))
            h.GiveArtifact(eArtifactSpellbook, false, false);
        for (i = 0; i < r.count; ++i)
            h.SetSpellAccess(SpellID(r.spells[i]), true, true);
        return true;
    case ActorActionExchange:
        if (r.count != 1 || r.forget == r.spells[0] || !h.is_in_spellbook(SpellID(r.forget)))
            return false;
        if (!memory.commit())
            return false;
        h.ForgetSpell(SpellID(r.forget));
        h.SetSpellAccess(SpellID(r.spells[0]), true, true);
        return true;
    case ActorActionReduce:
        for (i = 0; i < 4; ++i)
            if (r.primary[i] && (h.GetStoredPrimarySkill(i) != e.hero.raw[i] || r.primary[i] > e.hero.raw[i]))
                return false;
        if (!memory.commit())
            return false;
        for (i = 0; i < 4; ++i)
            if (r.primary[i])
                h.AdjustPrimarySkill(i, -r.primary[i]);
        return true;
    case ActorActionPrefer:
    case ActorActionStow:
        if (r.item < 7 || !matchesInventory(e.hero.inventory, h))
            return false;
        if (r.action == ActorActionPrefer) {
            if (artifactCopies(&h, r.item, false) != 1 || artifactCopies(&h, r.item, true) ||
                (r.previous >= 0 && (r.previous < 7 || artifactCopies(&h, r.previous, true) != 1)))
                return false;
            if (!memory.commit())
                return false;
            preferArtifact(&h, r.item, r.previous);
        } else {
            if (artifactCopies(&h, r.item, true) <= r.keep)
                return false;
            if (!memory.commit())
                return false;
            stowWornArtifacts(&h, r.item, r.keep);
        }
        return true;
    }
    return false;
}

} // namespace

// The Turn listener owns its ordered walks. Other modules receive no
// callbacks for them, even when they supply their own actor handlers.
void TurnOrder::actors(const Turn& e, const TurnActors& plan)
{
    Listener handler;
    const bool found = handlerFor(onTurnActor, handler);
    const bool starting = e.phase == TurnPhaseStarting;
    const bool eligible = starting ?
        e.first && e.day == 1 && plan.scope == TurnScopeComputers && plan.count == 1 &&
        !plan.passes[0].towns && !plan.claim && !plan.publish && !plan.doors :
        e.phase == TurnPhaseDay ?
        plan.scope == TurnScopeAll && plan.count && !plan.claim && !plan.publish && !plan.doors :
        e.phase == TurnPhaseBegin && (plan.scope != TurnScopeAll || e.first);
    if (!found || e.afterActors || !eligible || e.step || !current()) {
        rejectRequest(m_listener, "an actor walk requires its own opening listener and handler");
        return;
    }
    for (int i = 0; i < 5; ++i) {
        const TurnPass& row = plan.passes[i];
        if (i >= plan.count && (row.token || row.towns)) {
            rejectRequest(m_listener, "unused actor passes must stay empty");
            return;
        }
    }
    if (!beginActorOrder(m_listener, e, plan))
        return;
    for (int pass = 0; pass < plan.count; ++pass) {
        const TurnPass& row = plan.passes[pass];
        bool resources = false;
        // Starting heroes are visited by player, then by hero ID. Daily
        // grants visit the whole roster in hero ID order regardless of seat.
        const int size = row.towns ? int(gpGame->townPool.size()) :
                         starting ? kNumPlayers * kNumHeroes : kNumHeroes;
        for (int index = 0; index < size; ++index) {
            const int id = starting ? index % kNumHeroes : index;
            if (!current() || gpGame->get_current_turn() != e.day)
                return;
            if (row.towns && unsigned(id) >= gpGame->townPool.size())
                return;
            hero* h = row.towns ? NULL : gpGame->GetHero(THeroID(id));
            if (!row.towns && (!h || h->id != id))
                continue;
            const int owner = h ? h->playerOwner : gpGame->townPool[id].playerOwner;
            if ((starting && owner != index / kNumHeroes) || !receives(owner, m_player, plan.scope))
                continue;
            int cursor = 0;
            bool supplied = false;
            do {
                if (!current() || gpGame->get_current_turn() != e.day || !activeListener(handler))
                    return;
                TurnActor view = {0};
                view.player = owner;
                view.day = e.day;
                view.weekday = e.weekday;
                view.token = row.token;
                view.cursor = cursor;
                challenge(view.options);
                if (h) {
                    if (h->id != id || h->playerOwner != owner || !receives(owner, m_player, plan.scope))
                        break;
                    if (starting && !describeFounders(*h,view))
                        break;
                    view.subject = ActorSubjectHero;
                    view.levelLimit = gpGame->sMapHeader.m_maxHeroLevel;
                    snapshotHero(view.hero, *h);
                    adventurer(h, view.leader);
                    if (!snapshotArmy(view.army, *h))
                        break;
                } else {
                    view.subject = ActorSubjectTown;
                    describeTown(view.town, gpGame->townPool[id], id);
                }
                const MemoryActor actor = h ? MemoryActor::forHero(id, owner) : MemoryActor::forTown(id, owner);
                TurnActorResult r = {0};
                if (!readMemory(handler, actor, view.memory) || !emitOne(handler, view, r) ||
                    !current() || !actor.current() || !activeListener(handler))
                    return;
                const ActorMemory memory = {&handler, &actor, view.memory, r.memory};
                if (!validOrder(view, r, supplied) ||
                    !(r.action == ActorActionPass ? memory.commit() :
                      h ? grant(*h, view, r, memory) : grow(gpGame->townPool[id], view.town, r.troops, memory))) {
                    rejectRequest(handler, "invalid actor grant or equipment request");
                    return;
                }
                cursor = r.cursor;
                supplied = r.action == ActorActionSupply;
                if (supplied && current() && owner == m_player && gpGame->IsLocalHuman(owner)) {
                    for (int kind = 0; kind < NUM_RESOURCES; ++kind)
                        if (r.goods[kind])
                            resources = true;
                    if (r.prompt.kind == PromptNotice)
                        showPrompt(r.prompt);
                }
            } while (cursor);
        }
        if (resources && current())
            refreshMapResources();
    }
    if (!starting && current() && gpGame->get_current_turn() == e.day) {
        finishActorOrder(plan);
        visit(-1, NULL, WalkActors);
    }
}

} // namespace Era
