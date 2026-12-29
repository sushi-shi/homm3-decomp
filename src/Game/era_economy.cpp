#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "advmgr.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_skills.h"
#include "module_memory.h"
#include "era_ranks.h"
#include "era_factions.h"
#include "era_cells.h"
#include "era_dialog.h"
#include "era_calendar.h"
#include "era_mithril.h"
#include "era_charter.h"
#include "soundmgr.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_language.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static int hall(const town& site)
{
    if (site.HasBuilding(HALL_CAPITOL_ID, false)) return 4;
    if (site.HasBuilding(HALL_CITY_ID, false)) return 3;
    return site.HasBuilding(HALL_TOWN_ID, false) ? 2 : 1;
}

static int workersIncome(const town& site)
{
    return haveWorkers() ? read(Peons, site.id) : 0;
}

static bool specializes(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillEstates;
}

static void addEstates(TownIncome& e, int heroId, int focus)
{
    if (unsigned(heroId) >= kNumHeroes)
        return;
    const hero* who = gpGame->GetHero(THeroID(heroId));
    const int rank = who->SSLevel[eSecSkillEstates] + specializes(who);
    e.estates += rank;
    if (heroId == focus)
        e.focused += rank;
}

// Each town rounds separately. The income query reports the selected
// hero's contribution to that same payment, including employed troops.
static TownIncomeResult calculateIncome(const town& site, int base, int focus)
{
    TownIncomeResult r = {base};
    if (!handles(onTownIncome))
        return r;
    TownIncome e = {hall(site), site.HasBuilding(HOLY_GRAIL_ID, true),
                    workersIncome(site), 0, base};
    if (unsigned(site.playerOwner) < kNumPlayers && townEstates()) {
        const playerData& p = gpGame->player[site.playerOwner];
        int i;
        for (i = 0; i < p.numHeroes; ++i)
            addEstates(e, p.heroes[i], focus);
        for (i = 0; i < p.numTowns; ++i)
            addEstates(e, gpGame->GetTown(p.towns[i])->garrisonHero, focus);
    }
    if (!emit(e, r)) {
        r.total = base;
        r.contribution = 0;
    }
    return r;
}

int townIncome(const town& site, int base)
{
    return calculateIncome(site, base, -1).total;
}

int estatesBonus(const hero& who)
{
    if (!townEstates() || unsigned(who.playerOwner) >= kNumPlayers)
        return 0;
    const playerData& p = gpGame->player[who.playerOwner];
    __int64 total = 0;
    for (int i = 0; i < p.numTowns; ++i) {
        const town& site = *gpGame->GetTown(p.towns[i]);
        total += calculateIncome(site, site.baseGoldIncome(), who.id).contribution;
    }
    return total > INT_MAX ? INT_MAX : int(total);
}

static bool readWorkers(WorkerArmy& army, int id, const armyGroup& group, int owner)
{
    if (id >= 0 && (id >= kNumHeroes || gpGame->GetHero(THeroID(id))->playerOwner != owner))
        return false;
    army.hero = id;
    if (!snapshotArmy(army.slots, group))
        return false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const int unit = army.slots[i].unit;
        if (unit < 0)
            continue;
        const TCreatureTypeTraits& type = akCreatureTypeTraits[unit];
        army.fight[i] = type.baseFightValue;
        strncpy(army.names[i], type.m_plural_name, sizeof(army.names[i]) - 1);
    }
    return true;
}

static bool workforce(town& site, Workforce& e)
{
    e.town = site.id;
    e.owner = site.playerOwner;
    e.current = workersIncome(site);
    if (!readWorkers(e.defenders, site.garrisonHero, site.defenders(), e.owner))
        return false;
    e.visitor.hero = -1;
    const int guest = site.occupyingHero;
    if (unsigned(guest) < kNumHeroes) {
        const hero& who = *gpGame->GetHero(THeroID(guest));
        if (who.playerOwner == e.owner && !readWorkers(e.visitor, guest, who.heroArmy, e.owner))
            return false;
    }
    return true;
}

// The original checkbox numbers identify slots, including gaps. Snapshot
// both armies again to bind the order to the same hero, stack generations,
// ranks, and banners. Nothing is dismissed if any part has changed.
static bool employ(const Listener& listener, const MemoryActor& actor, const Workforce& e,
                   const WorkforceResult& r, const BoxResult& marked)
{
    if (!actor.current() || !activeListener(listener) || giCurPlayer != e.owner)
        return false;
    town& live = gpGame->townPool[e.town];
    Workforce now = {0};
    if (!workforce(live, now) || now.current != e.current ||
        memcmp(&now.defenders, &e.defenders, sizeof(now.defenders)) ||
        memcmp(&now.visitor, &e.visitor, sizeof(now.visitor)))
        return false;
    const bool visitor = r.source == WorkerSourceVisitor;
    const WorkerArmy& army = visitor ? e.visitor : e.defenders;
    bool selected = false, stays = false;
    int total = e.current;
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (!marked.marks[slot]) {
            if (army.slots[slot].count > 0)
                stays = true;
            continue;
        }
        const WorkOffer& offer = r.offers[slot];
        if (!offer.label[0] || army.slots[slot].count <= 0 || offer.wage > INT_MAX - total)
            return false;
        selected = true;
        total += offer.wage;
    }
    if (!selected)
        return false;
    if (!stays && army.hero >= 0) {
        const char* text = findModText("es.785.keepTroops");
        NormalDialog(text ? text : "A hero must keep at least one stack.", NORMAL_DIALOG_DEFAULT);
        return false;
    }
    PendingMemory pending;
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, int(!e.current && total)))
        return false;
    armyGroup& group = visitor ? gpGame->GetHero(THeroID(army.hero))->heroArmy : live.defenders();
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        if (marked.marks[slot])
            removeStack(group, slot);
    store(Peons, e.town, total);
    commitMemory(pending);
    return true;
}

bool workers(town& site)
{
    Listener listener;
    if (site.playerOwner != giCurPlayer || !firstListener(onWorkforce, listener))
        return false;
    const MemoryActor actor = MemoryActor::forTown(site.id, site.playerOwner);
    Workforce e = {0};
    if (!actor.current() || &site != &gpGame->townPool[site.id] || !workforce(site, e))
        return false;
    do {
        WorkforceResult r = {0};
        if (!readMemory(listener, actor, e.memory) || !emitOne(listener, e, r) || r.source == WorkerSourcePass)
            continue;
        if (r.source == WorkerSourceEmpty) {
            if (r.title[0])
                NormalDialog(r.title, NORMAL_DIALOG_DEFAULT);
            return false;
        }
        const bool visitor = r.source == WorkerSourceVisitor;
        if (visitor && (e.visitor.hero < 0 || site.defenders().HasCreatures())) {
            rejectRequest(listener, "a visitor may supply workers only in a town without defenders");
            continue;
        }
        Box box;
        beginBox(box, BoxCheck, r.title);
        box.count = armyGroup::ARMY_GROUP_SLOT_COUNT;
        for (int i = 0; i < box.count; ++i)
            strcpy(box.rows[i], r.offers[i].label);
        BoxResult marked;
        if (showBox(box, marked) <= 0)
            return false;
        return employ(listener, actor, e, r, marked);
    } while (nextListener(listener));
    return false;
}

void treasury(town& site, int newOwner, bool visible)
{
    const int former = site.playerOwner;
    if (newOwner == former)
        return;
    // The rule reads both treasuries and moves the spoils itself.
    TownCaptured e = {0};
    e.town = site.id;
    e.former = unsigned(former) < kNumPlayers ? former : -1;
    e.incoming = unsigned(newOwner) < kNumPlayers ? newOwner : -1;
    e.visible = visible;
    e.gift = handover();
    e.tyrant = e.former >= 0 && read(TyrantPlayer, 0) == former + 1;
    TownCapturedResult r;
    emit(e, r);
}

}
