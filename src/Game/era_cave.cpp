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
#include "era_rounds.h"
#include "era_creatures.h"
#include "era_cave.h"
#include "era_changes.h"
#include "era_site_battle.h"
#include "era_dialog.h"
#include "era_landmarks.h"
#include "era_inventory.h"
#include "army.h"
#include "cmbtmgr.h"
#include "path.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include "combatwindow.h"
#include "soundmgr.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// The contract owner identifies the landmark whose personal cells also
// appear in the hero journal. Keep the existing per-hero save layout.
static int s_journalSite;

void configureJournal()
{
    s_journalSite = 0;
    Listener owner;
    if (!provider(onRogueTarget, "contracts", owner))
        return;
    RogueTarget e = {ContractSubjectJournal};
    RogueTargetResult r = {0};
    r.slot = -1;
    if (emitOne(owner,e,r))
        s_journalSite = r.site;
}

void journalLessons(int id, int* lessons)
{
    const bool active = s_journalSite && unsigned(id) < kNumHeroes && hasProvider("contracts");
    for (int i = 0; i < 4; ++i)
        lessons[i] = active ? read(PersonalState, (id * 100 + s_journalSite) * 8 + i) : 0;
}

static hero* foreignHero(int id, int owner)
{
    if (unsigned(id) >= kNumHeroes)
        return NULL;
    hero* other = gpGame->GetHero(THeroID(id));
    return unsigned(other->playerOwner) < kNumPlayers && other->playerOwner != owner ? other : NULL;
}

static bool transferable(int item)
{
    return item >= eArtifactCentaursAxe && item < kNumArtifactTypes &&
           (item < kNumArtifacts || item >= eArtifactAxeOfSmashing) && akArtifactTraits[item].m_name;
}

// Enumerate before the first question. A later confirmation cannot
// silently select a replacement hero, mine or piece of equipment.
static void caveOffers(Visit& e)
{
    Listener owner;
    if (!provider(onRogueTarget, "contracts", owner))
        return;
    int i, bestMine = 0, bestAmbush = 0, bestItem = 0;
    RogueTarget candidate = {ContractSubjectMine};
    candidate.site = e.site;
    candidate.visitor = e.hero;
    candidate.player = e.player;
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        const mine& pit = gpGame->minePool[i];
        if (unsigned(pit.type) >= NUM_RESOURCES || unsigned(pit.playerOwner) >= kNumPlayers ||
            pit.playerOwner == e.player || read(RobbedMine,pit.playerOwner) ||
            pit.mapX >= MAP_WIDTH || pit.mapY >= MAP_HEIGHT || pit.mapZ >= gpGame->GetNumMapLevels())
            continue;
        candidate.candidate = i;
        candidate.owner = pit.playerOwner;
        candidate.resource = pit.type;
        candidate.position = (pit.mapZ * MAP_HEIGHT + pit.mapY) * MAP_WIDTH + pit.mapX;
        RogueTargetResult score = {0};
        score.slot = -1;
        if (!emitOne(owner,candidate,score))
            return;
        if (score.mine > bestMine) {
            bestMine = score.mine;
            e.mine = i;
            e.mineOwner = pit.playerOwner;
            e.mineResource = pit.type;
        }
    }

    candidate.subject = ContractSubjectHero;
    candidate.resource = -1;
    candidate.position = 0;
    for (i = 0; i < kNumHeroes; ++i) {
        hero* other = foreignHero(i,e.player);
        if (!other)
            continue;
        candidate.candidate = i;
        candidate.owner = other->playerOwner;
        int slot;
        for (slot = 0; slot < 7; ++slot) {
            ContractTroop& t = candidate.army[slot];
            const int unit = other->heroArmy.armies[slot];
            t.unit = unitAvailable(unit) ? unit : -1;
            t.health = t.unit >= 0 ? max(0,akCreatureTypeTraits[unit].hitPoints) : 0;
            t.count = t.unit >= 0 ? max(0,other->heroArmy.numTroops[slot]) : 0;
        }
        for (slot = 0; slot < kNumArtifactSlots; ++slot) {
            const int id = other->get_artifact(TArtifactSlot(slot)).type;
            candidate.items[slot] = transferable(id) ? id : -1;
        }
        RogueTargetResult score = {0};
        score.slot = -1;
        if (!emitOne(owner,candidate,score))
            return;
        if (!read(RoguePlans,2*i) && score.ambush > bestAmbush) {
            bestAmbush = score.ambush;
            e.victimStrength = score.strength;
            e.victim = i;
            e.victimOwner = candidate.owner;
            e.victimSex = other->get_sex() != eSexMale;
            sprintf(e.victimName, "%.31s", other->name);
        }
        if (!read(RoguePlans,2*i+1) && score.priority > bestItem && score.slot >= 0 &&
            candidate.items[score.slot] >= 0) {
            bestItem = score.priority;
            e.thief = i;
            e.thiefOwner = candidate.owner;
            e.lootSlot = score.slot;
            e.loot = candidate.items[score.slot];
            sprintf(e.thiefName, "%.31s", other->name);
            sprintf(e.lootName, "%.63s", akArtifactTraits[e.loot].m_name);
        }
    }
}

static CaveJournal journal(int id)
{
    CaveJournal j = {{0}};
    for (int i = 0; i < 8; ++i)
        j.cargo[i] = max(0,read(CaveGoods,id*8+i));
    j.pools = read(CaveWeek,id*3+1) & 15;
    j.altars = read(CaveWeek,id*3+2) & 15;
    j.since = max(0,read(CaveWeek,id*3));
    return j;
}

void caveJournal(const Listener& listener, Visit& e, VisitResult& r)
{
    const bool available = s_journalSite && e.site == s_journalSite && provides(listener,"contracts");
    if (!e.contracts || !available) {
        e.mine = e.victim = e.thief = e.loot = -1;
        e.mineOwner = e.victimOwner = e.thiefOwner = e.mineResource = e.lootSlot = -1;
        e.victimName[0] = e.thiefName[0] = e.lootName[0] = 0;
        e.victimStrength = e.victimSex = 0;
        if (available)
            caveOffers(e);
    }
    e.contracts = available;
    if (available)
        e.journal = journal(e.hero);
    else
        memset(&e.journal,0,sizeof e.journal);
    r.journal = e.journal;
}

static void visibility(int owner, int job, int radius)
{
    const bool obscure = job == VisitJobHideHeroes || job == VisitJobHideTowns;
    const bool towns = job == VisitJobRevealTowns || job == VisitJobHideTowns;
    const int amount = towns ? gpGame->townPool.size() : kNumHeroes;
    for (int i = 0; i < amount; ++i) {
        int player = towns ? gpGame->townPool[i].playerOwner : gpGame->GetHero(THeroID(i))->playerOwner;
        if ((player == owner) != obscure || (!towns && unsigned(player) >= kNumPlayers))
            continue;
        type_point p = towns ? gpGame->townPool[i].get_location() : gpGame->GetHero(THeroID(i))->get_location();
        if (p.x < 0 || p.y < 0 || p.x >= MAP_WIDTH || p.y >= MAP_HEIGHT || p.z < 0 || p.z >= gpGame->GetNumMapLevels())
            continue;
        if (obscure)
            gpGame->ResetVisibility(p.x,p.y,p.z,owner,radius);
        else
            gpGame->SetVisibility(p.x,p.y,p.z,owner,radius,false);
    }
}

bool caveJob(hero* who, const Visit& e, const VisitResult& r)
{
    if (!e.contracts)
        return !r.job && !r.lead && !r.radius && !memcmp(&r.journal,&e.journal,sizeof e.journal);
    if (!who || who->id != e.hero || unsigned(who->playerOwner) >= kNumPlayers || who->playerOwner != e.player ||
        e.site != s_journalSite || !hasProvider("contracts") || gpGame->get_current_turn() != e.day)
        return false;
    const CaveJournal current = journal(e.hero);
    if (memcmp(&current,&e.journal,sizeof current) || r.journal.since > e.day ||
        (r.lead && r.job != VisitJobTrail) ||
        (r.radius && r.job != VisitJobTakeMine && r.job < VisitJobRevealHeroes))
        return false;
    switch (r.job) {
    case VisitJobNone:
        break;
    case VisitJobTakeMine: {
        if (e.mine < 0 || e.mine >= gpGame->minePool.size())
            return false;
        mine& m = gpGame->minePool[e.mine];
        if (unsigned(m.type) >= NUM_RESOURCES || m.type != e.mineResource ||
            unsigned(m.playerOwner) >= kNumPlayers || m.playerOwner != e.mineOwner ||
            m.playerOwner == e.player || read(RobbedMine,m.playerOwner) ||
            m.mapX >= MAP_WIDTH || m.mapY >= MAP_HEIGHT || m.mapZ >= gpGame->GetNumMapLevels())
            return false;
        store(RobbedMine,m.playerOwner,e.mine+1);
        m.m_guards.Initialize();
        gpGame->ClaimMine(e.mine,e.player,const_normal_action);
        if (r.radius)
            gpGame->SetVisibility(m.mapX,m.mapY,m.mapZ,e.player,r.radius,false);
        break;
    }
    case VisitJobAttack: {
        hero* target = foreignHero(e.victim,e.player);
        if (!target || target->playerOwner != e.victimOwner || read(RoguePlans,e.victim*2))
            return false;
        store(RoguePlans,e.victim*2,e.hero+1);
        break;
    }
    case VisitJobSteal: {
        hero* target = foreignHero(e.thief,e.player);
        if (!target || target->playerOwner != e.thiefOwner || read(RoguePlans,e.thief*2+1) ||
            unsigned(e.lootSlot) >= kNumArtifactSlots || !transferable(e.loot) ||
            target->get_artifact(TArtifactSlot(e.lootSlot)).type != e.loot)
            return false;
        if (!canReceiveArtifact(who,e.loot,true) || !who->add_to_backpack(type_artifact(TArtifact(e.loot)))) {
            if (e.human)
                NormalDialog(who->get_backpack_error(TArtifact(e.loot)).c_str(), NORMAL_DIALOG_DEFAULT);
            return false;
        }
        target->remove_artifact(TArtifactSlot(e.lootSlot));
        store(RoguePlans,e.thief*2+1,e.loot);
        break;
    }
    case VisitJobTrail:
        if (e.search != LookupObelisk || !matchesTarget(e))
            return false;
        store(RogueLead,e.player,read(RogueLead,e.player) | (1 << r.lead));
        break;
    case VisitJobRevealHeroes: case VisitJobRevealTowns:
    case VisitJobHideHeroes: case VisitJobHideTowns:
        visibility(e.player,r.job,r.radius);
        break;
    default:
        return false;
    }
    for (int i = 0; i < 8; ++i)
        store(CaveGoods,e.hero*8+i,r.journal.cargo[i]);
    store(CaveWeek,e.hero*3,r.journal.since);
    store(CaveWeek,e.hero*3+1,r.journal.pools);
    store(CaveWeek,e.hero*3+2,r.journal.altars);
    // Keep the original save row for older readers.
    store(HermitWealth,e.hero,r.personal[0]);
    return true;
}

// The two artifacts can be collected separately. An empty byte means paid.
static void trailPrizes(hero* who, int key, int pending, bool returning)
{
    int blocked = -1;
    for (int i = 0; i < 2; ++i) {
        const int shift = 8 * i;
        const int id = ((pending >> shift) & 255) - 1;
        if (id < 0)
            continue;
        if (!canReceiveArtifact(who, id, true) || !who->add_to_backpack(type_artifact(TArtifact(id)))) {
            blocked = id;
            continue;
        }
        pending &= ~(255 << shift);
        if (returning)
            NormalDialog(akArtifactTraits[id].m_name, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT, id);
    }
    store(CaveTreasure, key, pending);
    if (blocked >= 0)
        NormalDialog(who->get_backpack_error(TArtifact(blocked)).c_str(), NORMAL_DIALOG_DEFAULT,
                     -1, -1, RES_ARTIFACT, blocked);
}

// A rogue who begged for his life told of a treasure at an obelisk.
void caveTrail(hero* who, const type_point& point)
{
    Listener owner;
    if (!who || unsigned(who->playerOwner) >= kNumPlayers || !provider(onCaveTrail,"contracts",owner))
        return;
    const int key = tile(point) * kNumPlayers + who->playerOwner;
    const int pending = read(CaveTreasure, key);
    if (pending) {
        trailPrizes(who, key, pending, true);
        return;
    }
    CaveTrail e = {0};
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                const NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (!cell->is_trigger || cell->type != OBELISK)
                    continue;
                ++e.obelisks;
                if (point.x == x && point.y == y && point.z == z)
                    e.here = e.obelisks;
            }
    e.leads = read(RogueLead, who->playerOwner) & 15;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.goldLimit = INT_MAX - max(0,gpGame->player[e.player].resources[GOLD]);
    for (int item = 0; item < kNumArtifactTypes; ++item)
        e.allowed[item] = transferable(item) && !visitArtifactBan(item) && !akArtifactTraits[item].m_disabled;
    CaveTrailResult r = {0};
    r.leads = e.leads;
    r.prizes[0] = r.prizes[1] = -1;
    if (!emitOne(owner,e,r))
        return;
    if ((r.leads & ~e.leads) || r.gold > e.goldLimit ||
        (r.prizes[0] >= 0 && !e.allowed[r.prizes[0]]) || (r.prizes[1] >= 0 && !e.allowed[r.prizes[1]]) ||
        ((r.gold || r.prizes[0] >= 0 || r.prizes[1] >= 0) && (!r.prompt[0] || !e.here || r.leads == e.leads))) {
        rejectRequest(owner,"invalid trail reward or unconsumed clue");
        return;
    }
    store(RogueLead, e.player, r.leads);
    if (!r.prompt[0])
        return;
    NormalDialog(r.prompt, NORMAL_DIALOG_DEFAULT, -1, -1, r.gold ? GOLD : -1, r.gold,
                 r.prizes[0] >= 0 ? RES_ARTIFACT : -1, r.prizes[0], -1, 0,
                 r.prizes[1] >= 0 ? RES_ARTIFACT : -1, r.prizes[1]);
    trailPrizes(who, key, (r.prizes[0] + 1) | ((r.prizes[1] + 1) << 8), false);
    who->GiveResource(GOLD, r.gold);
}

static bool onMap(const hero& h)
{
    return h.mapX >= 0 && h.mapY >= 0 && h.mapZ >= 0 &&
           h.mapX < MAP_WIDTH && h.mapY < MAP_HEIGHT && h.mapZ < gpGame->GetNumMapLevels();
}

void snapshotContracts(Turn& e)
{
    memset(&e.contracts,0,sizeof e.contracts);
    e.contracts.active = true;
    if (e.subject == TurnSubjectAfterHeroes) {
        e.contracts.mine = read(RobbedMine, e.player);
    } else if (e.subject == TurnSubjectHero) {
        const int id = e.hero.id;
        e.hero.placed = onMap(*gpGame->GetHero(THeroID(id)));
        e.contracts.stolen = read(RoguePlans, 2 * id + 1);
        const int buyer = e.contracts.buyer = read(RoguePlans, 2 * id);
        if (buyer > 0 && buyer <= kNumHeroes)
            sprintf(e.contracts.customer, "%.31s", gpGame->GetHero(THeroID(buyer-1))->name);
    }
}

// Commit a pending order before its own battle can cause another turn
// or a rematch. The caller takes a fresh snapshot after every notice.
bool settleContract(const Turn& e, const TurnResult& r)
{
    if (!gpAdvManager || e.phase != TurnPhaseBegin || e.player != giCurPlayer)
        return false;
    if (r.resolve == ContractExpire) {
        if (e.subject != TurnSubjectSummary || e.step)
            return false;
        for (int i = 0; i < kNumHeroes; ++i) {
            if (read(CaveWeek, i*3) == e.day)
                continue;
            store(CaveWeek, i*3, 0);
            store(CaveWeek, i*3+1, 0);
            store(CaveWeek, i*3+2, 0);
        }
        return true;
    }
    const TurnContracts& orders = e.contracts;
    if (r.resolve == ContractMine) {
        if (e.subject != TurnSubjectAfterHeroes || !orders.mine || orders.mine != read(RobbedMine, e.player))
            return false;
        store(RobbedMine, e.player, 0);
        if (e.interactive && orders.mine <= gpGame->minePool.size()) {
            const mine& pit = gpGame->minePool[orders.mine - 1];
            gpAdvManager->showPlace(type_point(pit.mapX + 1, pit.mapY, pit.mapZ), 0);
        }
        return true;
    }
    const int id = e.hero.id;
    if (e.subject != TurnSubjectHero || unsigned(id) >= kNumHeroes)
        return false;
    hero& victim = *gpGame->GetHero(THeroID(id));
    if (victim.id != id || victim.playerOwner != e.player)
        return false;
    if (r.resolve == ContractTheft) {
        if (!orders.stolen || orders.stolen != read(RoguePlans, 2*id+1))
            return false;
        store(RoguePlans, 2*id+1, 0);
        return true;
    }
    if (r.resolve != ContractAmbush || !orders.buyer || orders.buyer != read(RoguePlans, 2*id))
        return false;
    const TurnPrize& p = r.hero.prize;
    if (p.kind && (p.kind != PrizeEncounter || !ordinaryUnit(p.id) || !p.amount ||
                   !onMap(victim) || !victim.heroArmy.HasCreatures() || !matchesArmy(e.army, victim.heroArmy)))
        return false;
    store(RoguePlans, 2*id, 0);
    if (p.kind) {
        int survivors;
        rescueFight(victim, victim.get_location(), p.id, p.amount, -1, 0, survivors);
    }
    return true;
}

// The papyrus messages survive in the hero's lessons and cargo. The bundled
// quest dialog neither displays these notes nor enables its button for them.
int heroNotes(int id, std::vector<std::string>& lines)
{
    if (!handles(onHeroNotes) || unsigned(id) >= kNumHeroes)
        return 0;
    HeroNotes e = {{0}};
    journalLessons(id,e.lessons);
    int i;
    if (hasProvider("contracts"))
        for (i = 0; i < 8; ++i)
            e.cargo[i] = max(0,read(CaveGoods,id * 8 + i));
    HeroNotesResult r = {{{0}}};
    if (!emit(e, r))
        return 0;
    for (i = 0; i < 12; ++i)
        if (r.lines[i][0])
            lines.push_back(r.lines[i]);
    return lines.size();
}

void describeStudies(const hero& who, BattleStudy& facts)
{
    if (unsigned(who.id) >= kNumHeroes || !hasProvider("contracts"))
        return;
    journalLessons(who.id,facts.lessons);
    const CaveJournal j = journal(who.id);
    facts.pools = j.pools;
    facts.altars = j.altars;
}
} // namespace Era
