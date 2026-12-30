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
#include "era_site_battle.h"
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
} // namespace Era
