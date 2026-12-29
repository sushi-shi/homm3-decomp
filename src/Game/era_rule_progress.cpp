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
#include "era_commanders.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_classes.h"
#include "era_hero_view.h"
#include "era_inventory.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "era_rule_events.h"
#include "era_rule_world.h"

namespace Era {
namespace Rules {

static void earned(hero& h, Track track, int before, int after)
{
    if (after <= before || !available(Earned) || unsigned(h.id) >= kNumHeroes ||
        gpGame->GetHero(h.id) != &h || unsigned(h.playerOwner) >= kNumPlayers)
        return;
    Facts facts = {0};
    if (!snapshotHero(h, facts))
        return;
    facts.before = before;
    facts.after = after;
    std::vector<Call> calls;
    const Api* api = active();
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source == Earned && t.track == track && eligible(t, facts))
            calls.push_back(delivery(i, h.playerOwner, h.id, h.id, facts));
    }
    if (calls.empty())
        return;
    Wallet wallet;
    WorldOrder order(h.playerOwner, h.id, true);
    if (snapshotWallet(wallet, h.playerOwner) && order.prepare(calls, wallet))
        order.accept(calls, wallet);
}

void gainedExperience(hero& who, int before)
{
    earned(who, Xp, before, who.experience);
}

void gainedLevels(hero& who, int before)
{
    earned(who, Level, before, who.Level);
}

// Commit earned amounts against their real caps. Only then deliver the
// intervals. The linker includes the native experience -> level edge in
// its cycle check, so a gain cannot feed itself through a second rule.
void award(hero& who, const int* amounts)
{
    int start[Tracks] = {0}, finish[Tracks] = {0};
    int i;
    for (i = Credit; i < Tracks; ++i) {
        const int n = amounts[i];
        if (!n)
            continue;
        if (i == Credit || i == Practice) {
            Field key = i == Credit ? RuleCredits : RulePractice;
            start[i] = read(key, who.id);
            finish[i] = start[i] + min(n, INT_MAX - start[i]);
            store(key, who.id, finish[i]);
        } else {
            const int skill = i - AttackPoints;
            const int prior = who.GetStoredPrimarySkill(skill);
            const int cap = archRepairs() ? 249 : kMaxPrimarySkillLevel;
            if (prior >= cap)
                continue;
            start[i] = prior;
            finish[i] = prior + min(n, cap - prior);
            who.SetPrimarySkill(skill, finish[i]);
        }
    }
    for (i = Credit; i < Tracks; ++i)
        if (finish[i] > start[i])
            earned(who, Track(i), start[i], finish[i]);
    if (amounts[Xp])
        who.GiveExperience(amounts[Xp], CHECK_LEVEL_NOW, false);
}

}
}
namespace Era {
namespace Rules {

int heroValue(const hero& h, Source source, int base, int low, int high, int object, int subtype, int resource)
{
    if (!available(source) || unsigned(h.id) >= kNumHeroes || gpGame->GetHero(h.id) != &h)
        return base;
    Facts facts = {0};
    if (!snapshotHero(h, facts))
        return base;
    facts.base = base;
    if (unsigned(resource) < Resources)
        facts.amount = priceOf(resource);
    const Api* api = active();
    std::vector<Call> calls;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source == source && (t.object < 0 || t.object == object) &&
            (t.subtype < 0 || t.subtype == subtype) && eligible(t, facts))
            calls.push_back(delivery(i, h.playerOwner, h.id, h.id, facts));
    }
    Decision number;
    return number.prepare(calls, low, high) && number.count() == 1 ? number.branch(0).value : base;
}

int recovery(const hero& h, int base)
{
    return heroValue(h, Recovery, base, 0, SHRT_MAX);
}

int mastery(const hero& h, int rank)
{
    return rank == eMasteryExpert ? heroValue(h, Mastery, rank, eMasteryExpert, 5) : rank;
}

static bool mayTrain(const hero* who, bool ai)
{
    if (!who || (!available(Training) && (ai || !handles(onInventoryQuote))) ||
        unsigned(who->id) >= kNumHeroes ||
        unsigned(who->playerOwner) >= kNumPlayers || who->playerOwner != giCurPlayer ||
        gpGame->GetHero(who->id) != who || gpGame->playerDead[who->playerOwner])
        return false;
    return ai ? !gpGame->IsHuman(giCurPlayer) : localTurn(giCurPlayer);
}

bool trainingOffered(const hero* who)
{
    return mayTrain(who, false);
}

static Call lesson(int index, const hero& h, const Facts& initial)
{
    return invoice(index, h, h.id, initial);
}

struct ItemOffer {
    int item, spell;
    ItemUse use;
    std::string title, label;
};

struct ItemMenu {
    Listener author;
    std::vector<ItemOffer> offers;
};

// Keep ordinary equipment clicks free for moving items. Training offers
// each copy separately, with the current reward and its actual location.
static bool quote(const hero& h, const Listener& service, int slot, bool packed, ItemOffer& offer)
{
    if (holding_artifact.type != eArtifactNone)
        return false;
    HeroCommand item = {0};
    item.slot = slot;
    item.artifact.packed = packed;
    if (!artifactControl(h, item))
        return false;
    InventoryQuote e = {h.id, h.playerOwner, h.Level, slot};
    e.artifact = item.artifact;
    e.manaRoom = SHRT_MAX - h.mana;
    e.experienceRoom = experienceRoom(h);
    InventoryQuoteResult r = {{0}};
    if (!emitOne(service, e, r) || !useRequested(r.use))
        return false;
    if (!r.title[0] || !r.label[0] || r.use.slot != slot || (r.use.packed != 0) != packed ||
        (r.use.gain == ItemGainExperience && r.use.amount > e.experienceRoom) ||
        (r.use.gain == ItemGainMana && r.use.amount > e.manaRoom) ||
        !canUseItem(h, r.use, e.artifact.item, e.artifact.spell)) {
        rejectRequest(service, "invalid inventory offer or reward");
        return false;
    }
    offer.item = e.artifact.item;
    offer.spell = e.artifact.spell;
    offer.use = r.use;
    offer.title = r.title;
    char position[32];
    sprintf(position, "%s %d   ", packed ? "Pack" : "Worn", slot + 1);
    offer.label = std::string(position) + r.label;
    return true;
}

// A listener can offer the same slot as another listener, even under the
// same heading. Keep the exact author, including its subscription index.
static void inventoryMenus(const hero& who, std::vector<ItemMenu>& menus)
{
    Listener service;
    for (bool more = firstListener(onInventoryQuote, service); more; more = nextListener(service)) {
        const unsigned first = menus.size();
        for (int i = 0; i < kNumArtifactSlots + HERO_BACKPACK_CAPACITY; ++i) {
            const bool packed = i >= kNumArtifactSlots;
            ItemOffer offer;
            if (!quote(who, service, packed ? i - kNumArtifactSlots : i, packed, offer))
                continue;
            unsigned index = first;
            while (index < menus.size() && menus[index].offers[0].title != offer.title)
                ++index;
            if (index == menus.size()) {
                ItemMenu group;
                group.author = service;
                menus.push_back(group);
            }
            menus[index].offers.push_back(offer);
        }
    }
}

// The experience icon offers all training. A skill icon shows just the
// actions bound to that skill, through the same quote and commit path.
static bool train(hero& who, bool ai, int skill)
{
    if (!mayTrain(&who, ai))
        return false;
    const int player = who.playerOwner;
    const THeroID id = who.id;
    const MemoryActor actor = MemoryActor::forHero(id, player);
    const unsigned session = generation();
    const int day = gpGame->get_current_turn();
    Facts view = {0};
    Wallet wallet;
    if (!actor.current() || !snapshotHero(who, view) || !snapshotDay(player, wallet, view.day))
        return false;
    const Api* api = active();
    Menu menu(player, id);
    std::string heading = "{Training}  ";
    heading += who.name;
    bool shown = false;
    for (unsigned i = 0; api && i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Training || (skill >= 0 && t.skill != skill) || !eligible(t, view) ||
            (t.controller != EitherController && t.controller != (ai ? ComputerController : HumanController)) ||
            (t.owner == Companion && !commanderGuards(id)))
            continue;
        // Never toggle an AI preference back and forth every morning.
        // Leave paid alternatives to explicit purchasing decisions.
        if (ai && (!t.choiceCount || !amountList(t.bill, false).empty()))
            continue;
        if (!ai && t.owner == Companion && !shown) {
            char credits[80];
            sprintf(credits, "\nCompanion credits  %d", read(RuleCredits, id));
            heading += credits;
            shown = true;
        }
        const Call c = lesson(i, who, view);
        char state[513];
        if (!ai && api->describe(api->session, i, c.owner, state, sizeof(state))) {
            heading += "\n";
            if (!t.choiceCount) {
                heading += t.labels[0];
                heading += " - ";
            }
            heading += state;
        }
        menu.add(wallet, c);
    }
    std::vector<ItemMenu> groups;
    if (skill >= 0 && !menu.size())
        return false;
    if (!ai && skill < 0)
        inventoryMenus(who, groups);
    if (!menu.size() && groups.empty()) {
        if (!ai)
            NormalDialog((heading + "\n\nNo new training is available.").c_str(), NORMAL_DIALOG_DEFAULT);
        return true;
    }
    int selected = 0;
    if (!ai) {
        std::vector<Option> rows;
        for (int i = 0; i < menu.size(); ++i)
            rows.push_back(menu.option(i));
        for (unsigned group = 0; group < groups.size(); ++group)
            rows.push_back(Option(-1, 0, 0, groups[group].offers[0].title.c_str()));
        selected = !menu.size() && groups.size() == 1 ? 0 : selectOption(heading.c_str(), rows);
    }
    if (selected < 0 || session != generation() || !actor.current() || day != gpGame->get_current_turn())
        return true;
    if (selected >= menu.size()) {
        const unsigned group = selected - menu.size();
        if (group >= groups.size())
            return true;
        const Listener& service = groups[group].author;
        const std::vector<ItemOffer>& offers = groups[group].offers;
        if (!activeListener(service))
            return true;
        std::vector<Option> items;
        for (unsigned i = 0; i < offers.size(); ++i)
            items.push_back(Option(i, 0, 0, offers[i].label.c_str()));
        const std::string caption = "{" + offers[0].title + "}";
        int pick = selectOption(caption.c_str(), items);
        if (unsigned(pick) >= offers.size() || session != generation() || !actor.current() ||
            day != gpGame->get_current_turn() || !activeListener(service))
            return true;
        const ItemOffer& offer = offers[pick];
        if (!confirm("Consume this item?\n\n" + offer.label) || session != generation() ||
            !actor.current() || day != gpGame->get_current_turn() || !activeListener(service))
            return true;
        hero& owner = *gpGame->GetHero(id);
        ItemOffer now;
        if (mayTrain(&owner, false) && quote(owner, service, offer.use.slot, offer.use.packed != 0, now) &&
            activeListener(service) && actor.current() && offer.title == now.title && offer.label == now.label &&
            offer.item == now.item && offer.spell == now.spell && !memcmp(&offer.use, &now.use, sizeof(ItemUse)))
            useItem(owner, offer.use, offer.item, offer.spell);
        return true;
    }
    if (!ai && (!menu.confirmChoice(selected, *gpGame->GetHero(id), wallet, heading) ||
                session != generation() || !actor.current()))
        return true;
    const hero& fresh = *gpGame->GetHero(id);
    Facts now = {0};
    if (!mayTrain(&fresh, ai) || !snapshotHero(fresh, now) || !snapshotDay(player, wallet, now.day))
        return true;
    const int index = menu.option(selected).index;
    const Trigger& selectedRule = active()->triggers[index];
    if (eligible(selectedRule, now) && (selectedRule.owner != Companion || commanderGuards(id)))
        menu.commit(selected, wallet, lesson(index, fresh, now));
    return true;
}

bool training(hero& actor, int skill) { return train(actor, false, skill); }
void chooseTraining(hero& actor) { train(actor, true, -1); }

}
}
