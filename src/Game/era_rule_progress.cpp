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
#include "era_world_api.h"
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
    if (!who || (!available(Training) && (ai || !handles(onHeroServices))) ||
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

// What the rules offer behind the experience icon, one title for each.
struct RuleOffer {
    Listener author;
    std::string title;
};

static void services(const hero& who, std::vector<RuleOffer>& found)
{
    // Keep ordinary equipment clicks free for moving items.
    if (holding_artifact.type != eArtifactNone)
        return;
    Listener author;
    for (bool more = firstListener(onHeroServices, author); more; more = nextListener(author)) {
        HeroServices e = { who.id };
        HeroServicesResult r = {{0}};
        if (!emitOne(author, e, r) || !r.title[0])
            continue;
        RuleOffer service;
        service.author = author;
        service.title = r.title;
        found.push_back(service);
    }
}

// The rule that made the offer goes on by itself.
static void serve(const hero& who, const Listener& author)
{
    Listener rule;
    for (bool more = firstListener(onServiceChosen, rule); more; more = nextListener(rule))
        if (!strcmp(rule.module, author.module)) {
            ServiceChosen e = { who.id };
            ServiceChosenResult r;
            emitOne(rule, e, r);
            World::settle();
            return;
        }
    rejectRequest(author, "an offer needs a handler for ServiceChosen");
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
    std::vector<RuleOffer> offers;
    if (skill >= 0 && !menu.size())
        return false;
    if (!ai && skill < 0)
        services(who, offers);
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
        for (unsigned j = 0; j < offers.size(); ++j)
            rows.push_back(Option(-1, 0, 0, offers[j].title.c_str()));
        selected = !menu.size() && offers.size() == 1 ? 0 : selectOption(heading.c_str(), rows);
    }
    if (selected < 0 || session != generation() || !actor.current() || day != gpGame->get_current_turn())
        return true;
    if (selected >= menu.size()) {
        const unsigned index = selected - menu.size();
        if (index < offers.size() && activeListener(offers[index].author) && mayTrain(gpGame->GetHero(id), false))
            serve(*gpGame->GetHero(id), offers[index].author);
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
