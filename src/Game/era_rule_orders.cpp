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
#include "era_actor.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "era_mithril.h"
#include "era_skills.h"
#include "era_rule_events.h"

namespace Era {
namespace Rules {

bool snapshotDay(int player, Wallet& wallet, DayView& day)
{
    if (!snapshotWallet(wallet, player))
        return false;
    memset(&day, 0, sizeof(day));
    day.day = gpGame->get_current_turn();
    if (day.day < 1)
        return false;
    int i;
    day.levelLimit = gpGame->sMapHeader.m_maxHeroLevel;
    day.mithril = hasMithril();
    for (i = 0; i < kNumPlayers; ++i)
        if (!gpGame->playerDead[i])
            ++day.players;
    for (i = 0; i < Resources; ++i) {
        if (wallet.resources[i] < 0)
            return false;
        day.funds[i] = wallet.resources[i];
    }
    dailyIncome(player, day.income);
    return day.income[GOLD] >= 0;
}

bool snapshotHero(const hero& actor, Facts& out)
{
    if (unsigned(actor.id) >= kNumHeroes || unsigned(actor.playerOwner) >= kNumPlayers)
        return false;
    out.hero = 1;
    Party& p = out.party;
    memset(&p, 0, sizeof(p));
    p.level = actor.Level;
    p.experience = actor.experience;
    const THeroSpecificAbility& specialty = akHeroSpecificAbilities[actor.id];
    p.specialty = specialty.m_type == eHeroAbilitySecondarySkill ? specialty.m_subject : -1;
    p.power = actor.GetAdventurePrimarySkill(ePriSkillPower);
    p.mana = max(0, actor.mana);
    p.maxMana = max(0, actor.GetMaxMana());
    p.movement = max(0, actor.currMobility);
    int i;
    for (i = 0; i < Skills; ++i)
        p.skills[i] = max(0, actor.SSLevel[i]);
    for (i = 0; i < kNumArtifactSlots; ++i) {
        const int id = actor.get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < Items)
            ++p.worn[id];
    }
    for (i = 0; i < ArmySize; ++i) {
        const int id = actor.heroArmy.armies[i];
        const int count = actor.heroArmy.numTroops[i];
        if (unsigned(id) < Creatures && count > 0) {
            if (count > INT_MAX - p.troops[id])
                return false;
            p.troops[id] += count;
        }
    }
    return true;
}

bool eligible(const Trigger& t, const Facts& facts)
{
    return (t.skill < 0 || (facts.hero && facts.party.skills[t.skill] > 0)) &&
           (t.worn < 0 || (facts.hero && facts.party.worn[t.worn] > 0));
}

// Use actual stationing, including a selected visitor hiding the town
// entrance. A hero outside a town cannot use that town's buildings.
static void location(int player, int heroId, Party& party)
{
    if (unsigned(player) >= kNumPlayers || unsigned(heroId) >= kNumHeroes)
        return;
    const playerData& p = gpGame->player[player];
    for (int i = 0; i < p.numTowns; ++i) {
        if (unsigned(p.towns[i]) >= gpGame->townPool.size())
            continue;
        const town* site = gpGame->GetTown(p.towns[i]);
        if (site->playerOwner != player)
            continue;
        if (site->garrisonHero != heroId && site->occupyingHero != heroId &&
            (p.currHero != heroId || !(gpGame->GetHero(p.currHero)->get_location() == site->get_location())))
            continue;
        party.inTown = 1;
        party.garrison = site->garrisonHero == heroId;
        party.schools = studyBuildings(site, party.guild);
        return;
    }
}

Call delivery(int index, int player, int heroId, unsigned subject, const Facts& view)
{
    const Trigger& t = active()->triggers[index];
    Call c = {0};
    c.trigger = index;
    c.owner = t.owner == Stateless ? 0 : heroId;
    c.subject = subject;
    c.view = view;
    if (view.hero && (t.moment == Dawn || t.moment == Dusk || t.moment == Use))
        location(player, heroId, c.view.party);
    if (t.living && (t.source == Service || t.source == CloseHero || t.source == Training)) {
        for (int id = 0; id < Creatures; ++id)
            if (c.view.party.troops[id] && !(akCreatureTypeTraits[id].attributes & creatureAlive))
                c.view.party.troops[id] = 0;
    }
    c.view.rank = t.skill < 0 ? t.rank : view.party.skills[t.skill];
    // Eligibility and career scores use learned skills. A rank sourced
    // by a different ability can benefit from the current mastery.
    if (view.hero && unsigned(heroId) < kNumHeroes && t.source != Mastery &&
        t.source != Training && t.skill >= 0 && c.view.rank == eMasteryExpert) {
        c.view.rank = mastery(*gpGame->GetHero(THeroID(heroId)), c.view.rank);
        c.view.party.skills[t.skill] = c.view.rank;
    }
    return c;
}

bool payment(const Wallet& wallet, const Branch& branch, ResourceDelta& change)
{
    __int64 totals[Resources] = {0};
    for (unsigned i = 0; i < branch.count; ++i) {
        const Effect& e = branch.effects[i];
        if (e.op == Resource)
            totals[e.id] += e.amount;
    }
    for (int j = 0; j < Resources; ++j) {
        if (totals[j] < INT_MIN || totals[j] > INT_MAX)
            return false;
        change.change[j] = int(totals[j]);
    }
    return canAdjust(wallet, change) && fitsState(walletRows(wallet, change));
}

bool localTurn(int player)
{
    return gpGame && player == giCurPlayer && gpGame->IsLocalHuman(player) &&
           player == gpGame->GetLocalPlayerGamePos();
}

int selectOption(const char* question, const std::vector<Option>& rows)
{
    const int player = giCurPlayer;
    if (rows.empty() || !localTurn(player))
        return -1;
    const unsigned session = generation();
    const int day = gpGame->get_current_turn();
    const MemoryActor actor = MemoryActor::forPlayer(player);
    int base = 0;
    for (;;) {
        const char* labels[11];
        const int left = int(rows.size()) - base;
        const int page = left <= 11 ? left : 10;
        int n = 0;
        while (n < page) {
            labels[n] = rows[base + n].label.c_str();
            ++n;
        }
        if (left > page)
            labels[n++] = "More...";
        const int selected = choose(question, labels, n);
        // A page may contain a private balance. Do not show the next
        // page or a confirmation once another player has the screen.
        if (selected < 0 || selected >= n || !localTurn(player) || session != generation() ||
            !actor.current() || day != gpGame->get_current_turn())
            return -1;
        if (selected < page)
            return base + selected;
        base += page;
    }
}

}
}
