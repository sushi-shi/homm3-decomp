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

static int notes(int id)
{
    return (id * 100 + 57) * 8;
}

static hero* foreignHero(int id, int owner)
{
    if (unsigned(id) >= kNumHeroes)
        return NULL;
    hero* other = gpGame->GetHero(THeroID(id));
    return unsigned(other->playerOwner) < kNumPlayers && other->playerOwner != owner ? other : NULL;
}

static int wanted(hero* who, int& score)
{
    RogueTarget e = {0};
    for (int i=0; i<kNumArtifactSlots; ++i)
        e.items[i] = who->get_artifact(TArtifactSlot(i)).type;
    RogueTargetResult r = {-1};
    if (!emit(e,r) || r.slot<0 || r.priority<=score || e.items[r.slot]<7)
        return -1;
    score = r.priority;
    return r.slot;
}

// A tenth of the hit points of every stack, rounded down one by one.
static int strength(const hero* who)
{
    int sum = 0;
    for (int slot = 0; slot < 7; ++slot) {
        int unit = who->heroArmy.armies[slot];
        if (unitAvailable(unit))
            sum += akCreatureTypeTraits[unit].hitPoints * who->heroArmy.numTroops[slot] / 10;
    }
    return sum;
}

void caveOffers(Visit& e)
{
    e.mine = e.victim = e.thief = e.loot = -1;
    if (e.site != 57 || !handles(onRogueTarget))
        return;
    int i, last = -1;
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        const mine& pit = gpGame->minePool[i];
        if (pit.type != GOLD || unsigned(pit.playerOwner) >= kNumPlayers || pit.playerOwner == e.player ||
            read(RobbedMine, pit.playerOwner))
            continue;
        int at = (pit.mapZ * MAP_HEIGHT + pit.mapY) * MAP_WIDTH + pit.mapX;
        if (at > last) {
            last = at;
            e.mine = i;
            e.mineOwner = pit.playerOwner;
        }
    }
    int priority = 0;
    e.victimStrength = 32767;
    for (i = 0; i < kNumHeroes; ++i) {
        const hero* other = foreignHero(i, e.player);
        if (!other)
            continue;
        int power = strength(other);
        if (!read(RoguePlans, 2 * i) && power < e.victimStrength) {
            e.victimStrength = power;
            e.victim = i;
            e.victimOwner = other->playerOwner;
            e.victimSex = other->get_sex() != eSexMale;
            sprintf(e.victimName, "%.31s", other->name);
        }
        if (!read(RoguePlans, 2 * i + 1)) {
            int slot = wanted(gpGame->GetHero(THeroID(i)), priority);
            if (slot >= 0) {
                e.thief = i;
                e.loot = other->get_artifact(TArtifactSlot(slot)).type;
                sprintf(e.thiefName, "%.31s", other->name);
                sprintf(e.lootName, "%.63s", akArtifactTraits[e.loot].m_name);
            }
        }
    }
}

static CaveJournal journal(int id)
{
    CaveJournal j={{0}};
    for (int i=0; i<8; ++i)
        j.cargo[i]=read(CaveGoods,id*8+i);
    j.pools=read(CaveWeek,id*3+1)&15;
    j.altars=read(CaveWeek,id*3+2)&15;
    return j;
}

void caveJournal(Visit& e, VisitResult& r)
{
    if (e.site==57)
        r.journal=e.journal=journal(e.hero);
}

static void orb(int owner,int job)
{
    const bool obscure=job>=7;
    const bool towns=job==6 || job==8;
    const int amount=towns ? gpGame->townPool.size() : kNumHeroes;
    for (int i=0; i<amount; ++i) {
        int player=towns ? gpGame->townPool[i].playerOwner : gpGame->GetHero(THeroID(i))->playerOwner;
        if ((player==owner)!=obscure || (!towns && unsigned(player)>=kNumPlayers))
            continue;
        type_point p=towns ? gpGame->townPool[i].get_location() : gpGame->GetHero(THeroID(i))->get_location();
        if (p.x<0 || p.y<0 || p.x>=MAP_WIDTH || p.y>=MAP_HEIGHT || p.z<0 || p.z>=gpGame->GetNumMapLevels())
            continue;
        if (obscure)
            gpGame->ResetVisibility(p.x,p.y,p.z,owner,towns ? 16 : 9);
        else
            gpGame->SetVisibility(p.x,p.y,p.z,owner,towns ? 4 : 3,false);
    }
}

bool caveJob(hero* who,const Visit& e,const VisitResult& r)
{
    if (!who || who->id!=e.hero || unsigned(who->playerOwner)>=kNumPlayers || who->playerOwner!=e.player)
        return false;
    switch (r.job) {
    case 1: {
        if (e.mine<0 || e.mine>=gpGame->minePool.size())
            return false;
        mine& m=gpGame->minePool[e.mine];
        if (m.type!=GOLD || unsigned(m.playerOwner)>=kNumPlayers || m.playerOwner!=e.mineOwner ||
            m.playerOwner==e.player || read(RobbedMine,m.playerOwner))
            return false;
        // The owner hears of it at the start of the next own turn.
        store(RobbedMine,m.playerOwner,e.mine+1);
        m.m_guards.Initialize();
        gpGame->ClaimMine(e.mine,e.player,const_normal_action);
        gpGame->SetVisibility(m.mapX,m.mapY,m.mapZ,e.player,3,false);
        break;
    }
    case 2:
        if (!foreignHero(e.victim,e.player) || read(RoguePlans,e.victim*2))
            return false;
        store(RoguePlans,e.victim*2,e.hero+1);
        break;
    case 3: {
        if (!foreignHero(e.thief,e.player) || read(RoguePlans,e.thief*2+1))
            return false;
        hero* target=gpGame->GetHero(THeroID(e.thief));
        int score=0, slot=wanted(target,score);
        if (slot<0 || target->get_artifact(TArtifactSlot(slot)).type!=e.loot)
            return false;
        if (!canReceiveArtifact(who, e.loot, true) ||
            !who->add_to_backpack(type_artifact(TArtifact(e.loot)))) {
            if (e.human)
                NormalDialog(who->get_backpack_error(TArtifact(e.loot)).c_str(), NORMAL_DIALOG_DEFAULT);
            return false;
        }
        target->remove_artifact(TArtifactSlot(slot));
        store(RoguePlans,e.thief*2+1,e.loot);
        break;
    }
    case 4:
        if (e.found && e.search==4)
            store(RogueLead,e.player,read(RogueLead,e.player)|1<<(r.memo[0]&3));
        break;
    case 5: case 6: case 7: case 8:
        orb(e.player,r.job);
        break;
    }
    for (int i=0; i<8; ++i)
        store(CaveGoods,e.hero*8+i,r.journal.cargo[i]);
    const int first = ((gpGame->get_current_turn() - 1) / 7) * 7 + 1;
    store(CaveWeek,e.hero*3,r.journal.pools || r.journal.altars ? first : 0);
    store(CaveWeek,e.hero*3+1,r.journal.pools);
    store(CaveWeek,e.hero*3+2,r.journal.altars);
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
    if (!handles(onCaveTrail) || !who || unsigned(who->playerOwner) >= kNumPlayers)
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
    CaveTrailResult r = {0};
    r.leads = e.leads;
    r.prizes[0] = r.prizes[1] = -1;
    if (!emit(e, r))
        return;
    store(RogueLead, who->playerOwner, r.leads);
    if (!r.prompt[0])
        return;
    for (int i = 0; i < 2; ++i) {
        const int id = r.prizes[i];
        if (id >= 0 && (visitArtifactBan(id) || !akArtifactTraits[id].m_name || akArtifactTraits[id].m_disabled)) {
            r.prizes[i] = -1;
            r.gold += 1000;
        }
    }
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
        if (e.subject != TurnSubjectSummary || e.step || e.weekday != 1)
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
    int i;
    for (i = 0; i < 4; ++i)
        e.lessons[i] = read(PersonalState, notes(id) + i);
    for (i = 0; i < 8; ++i)
        e.cargo[i] = read(CaveGoods, id * 8 + i);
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
    if (unsigned(who.id) >= kNumHeroes)
        return;
    for (int i = 0; i < 4; ++i)
        facts.lessons[i] = read(PersonalState, notes(who.id) + i);
    const CaveJournal j = journal(who.id);
    facts.pools = j.pools;
    facts.altars = j.altars;
}
} // namespace Era
