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
    if (!who || (!available(Training) && (ai || !subscribed(onHeroCommand, "sacrifice"))) ||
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

struct Sacrifice {
    int item, spell;
    ItemUse use;
    std::string label;
};

// Keep ordinary equipment clicks free for moving items. Training offers
// each copy separately, with the current reward and its actual location.
static bool quote(const hero& h, const Listener& service, int slot, bool packed, Sacrifice& offer)
{
    HeroCommand e = {0};
    e.view = SheetHero;
    e.control = ControlArtifact;
    e.hero = h.id;
    e.owner = e.viewer = h.playerOwner;
    e.held = holding_artifact.type;
    e.interactive = true;
    e.slot = slot;
    e.artifact.packed = packed;
    if (!artifactControl(h, e))
        return false;
    e.room = e.artifact.item == eArtifactSpellScroll ? SHRT_MAX - h.mana : experienceRoom(h);
    HeroCommandResult r = {0};
    if (!emitOne(service, e, r) || r.action != CommandConfirm || !r.prompt[0] ||
        r.use.slot != slot || (r.use.packed != 0) != packed ||
        !canUseItem(h, r.use, e.artifact.item, e.artifact.spell))
        return false;
    offer.item = e.artifact.item;
    offer.spell = e.artifact.spell;
    offer.use = r.use;
    char position[32];
    sprintf(position, "%s %d   ", packed ? "Pack" : "Worn", slot + 1);
    offer.label = std::string(position) + r.prompt;
    return true;
}

static void sacrifices(const hero& who, Listener& service, std::vector<Sacrifice>& offers)
{
    if (!firstListener(onHeroCommand, service))
        return;
    while (strcmp(service.module, "sacrifice"))
        if (!nextListener(service))
            return;
    for (int i = 0; i < kNumArtifactSlots + HERO_BACKPACK_CAPACITY; ++i) {
        const bool packed = i >= kNumArtifactSlots;
        Sacrifice offer;
        if (quote(who, service, packed ? i - kNumArtifactSlots : i, packed, offer))
            offers.push_back(offer);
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
    Listener service;
    std::vector<Sacrifice> offers;
    if (skill >= 0 && !menu.size())
        return false;
    if (!ai && skill < 0)
        sacrifices(who, service, offers);
    if (!menu.size() && offers.empty()) {
        if (!ai)
            NormalDialog((heading + "\n\nNo new training is available.").c_str(), NORMAL_DIALOG_DEFAULT);
        return true;
    }
    int selected = 0;
    if (!ai) {
        std::vector<Option> rows;
        for (int i = 0; i < menu.size(); ++i)
            rows.push_back(menu.option(i));
        if (!offers.empty())
            rows.push_back(Option(-1, 0, 0, "Sacrifice an artifact"));
        selected = !menu.size() ? 0 : selectOption(heading.c_str(), rows);
    }
    if (selected < 0 || session != generation() || !actor.current())
        return true;
    if (selected == menu.size()) {
        std::vector<Option> items;
        for (unsigned i = 0; i < offers.size(); ++i)
            items.push_back(Option(i, 0, 0, offers[i].label.c_str()));
        int pick = selectOption("{Sacrifice an artifact}", items);
        if (pick < 0 || session != generation() || !actor.current() || !activeListener(service))
            return true;
        const Sacrifice& offer = offers[pick];
        if (!confirm("Consume this item?\n\n" + offer.label) || session != generation() ||
            !actor.current() || !activeListener(service))
            return true;
        hero& owner = *gpGame->GetHero(id);
        Sacrifice now;
        if (mayTrain(&owner, false) && quote(owner, service, offer.use.slot, offer.use.packed != 0, now) &&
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
