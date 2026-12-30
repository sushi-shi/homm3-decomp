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
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_town_menu.h"
#include "era_gear.h"
#include "era_changes.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "module_memory.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "armygrp.h"
#include "era_career.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "path.h"
#include "advmgr.h"
#include "townmgr.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <memory>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static bool s_temporary;

BattleGear::BattleGear(Phase phase) : m_previous(s_temporary)
{
    s_temporary=phase==Temporary;
}

BattleGear::~BattleGear()
{
    s_temporary=m_previous;
}

bool temporaryEquipment() { return s_temporary; }

// A hero who starts anew has all weekly effects switched on (stdlib line 205).
void enableGear(int id)
{
    if (unsigned(id)<kNumHeroes)
        store(GearDisabled,id,0);
}

// The fourth row holds the pledged item plus one. In older saves every
// existing pledge was a Gate Key and this row was empty.
enum { GateLocked, GateHeld, GateHero, GateItem, GATE_FIELDS=4 };

bool gateLocked(const NewmapCell& cell)
{
    return running() && cell.type==TOWN && cell.is_trigger && read(TownGate,cell.extraInfo*GATE_FIELDS+GateLocked)>0;
}

static bool validGateOffer(const TownCommand& e,const TownCommandResult& r)
{
    const GateOffer& offer=r.gate;
    if (r.action!=TownResponseSecure || !offer.text[0] || constructionRequested(r) ||
        r.view.count || r.view.box.kind ||
        r.upgrade.rank || r.upgrade.index || r.upgrade.expected)
        return false;
    for (int i=0; i<=NUM_RESOURCES; ++i)
        if (r.payment.change[i])
            return false;
    const int item=e.arrival.inventory.body[offer.slot];
    if (item<eArtifactCentaursAxe || (item>=kNumArtifacts && item<eArtifactAxeOfSmashing) ||
        (offer.slot>=eArtifactSlotWarMachine1 && offer.slot<=eArtifactSlotSpellbook))
        return false;
    if (!offer.days)
        return !offer.recovery;
    return !e.arrival.locked && !e.arrival.recovery && offer.recovery>0;
}

void offerGateKey(hero* who,town* city)
{
    Listener listener;
    if (!who || !city || !firstListener(onTownCommand,listener) ||
        unsigned(who->playerOwner)>=kNumPlayers || unsigned(who->id)>=kNumHeroes ||
        city->playerOwner!=who->playerOwner || !gpGame->IsLocalHuman(who->playerOwner) ||
        unsigned(city->id)>=gpGame->townPool.size() || &gpGame->townPool[city->id]!=city ||
        unsigned(city->townType)>=kNumTownTypes || gpGame->GetHero(THeroID(who->id))!=who)
        return;

    const MemoryActor visitor=MemoryActor::forHero(who->id,who->playerOwner);
    const MemoryActor townOwner=MemoryActor::forTown(city->id,city->playerOwner);
    const int key=city->id*GATE_FIELDS;
    const int day=gpGame->get_current_turn();
    TownCommand e={{0}};
    if (!visitor.current() || !townOwner.current() || !snapshotTownCommand(e,*city,who->playerOwner,who))
        return;
    e.origin=TownSourceArrival;
    e.arrival.locked=read(TownGate,key+GateLocked);
    e.arrival.recovery=read(TownGate,key+GateHeld);
    snapshotInventory(e.arrival.inventory,*who);

    std::auto_ptr<TownCommandResult> storage(new TownCommandResult);
    TownCommandResult& r=*storage;
    do {
        memset(&r,0,sizeof(r));
        if (!emitOne(listener,e,r) || !r.action)
            continue;
        if (!validGateOffer(e,r)) {
            rejectRequest(listener,"invalid town lock or pledged item");
            continue;
        }
        const GateOffer& offer=r.gate;
        const int item=e.arrival.inventory.body[offer.slot];
        NormalDialog(offer.text,offer.days ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,-1,-1,
                     RES_BUILDING_TT_0+city->townType,offer.building,RES_ARTIFACT,item,-1,0,-1,0);
        if (!offer.days || gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return;
        if (!visitor.current() || !townOwner.current() || !activeListener(listener) ||
            day!=gpGame->get_current_turn() || city->townType!=e.city.faction ||
            read(TownGate,key+GateLocked) || read(TownGate,key+GateHeld) ||
            !matchesInventory(e.arrival.inventory,*who)) {
            rejectRequest(listener,"town, hero or equipment changed during the offer");
            return;
        }
        const int rows=2+int(!read(TownGate,key+GateItem))+
                       int(who->id && !read(TownGate,key+GateHero));
        if (!fitsState(rows)) {
            rejectRequest(listener,"no room for the town lock");
            return;
        }
        store(TownGate,key+GateLocked,offer.days);
        store(TownGate,key+GateHeld,offer.recovery);
        store(TownGate,key+GateHero,who->id);
        store(TownGate,key+GateItem,item+1);
        gpAdvManager->GetCell(city->get_location())->IsBlocked=1;
        who->remove_artifact(TArtifactSlot(offer.slot));
        return;
    } while (nextListener(listener));
}

// A full backpack delays the return for this town alone.
void gateDay()
{
    if (!running())
        return;
    for (int i=0; i<int(gpGame->townPool.size()); ++i) {
        town& city=gpGame->townPool[i];
        const int key=city.id*GATE_FIELDS;
        const int locked=read(TownGate,key+GateLocked), held=read(TownGate,key+GateHeld);
        if (locked>0) {
            store(TownGate,key+GateLocked,locked-1);
            if (locked==1)
                gpAdvManager->GetCell(city.get_location())->IsBlocked=0;
        } else if (held>0) {
            if (held==1) {
                const int id=read(TownGate,key+GateHero);
                const int saved=read(TownGate,key+GateItem);
                const int item=saved ? saved-1 : eArtifactGateKey;
                hero* h=unsigned(id)<kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
                if (!canReceiveArtifact(h,item,true) || !h->add_to_backpack(type_artifact(TArtifact(item)),-1))
                    continue;
                store(TownGate,key+GateHero,0);
                store(TownGate,key+GateItem,0);
            }
            store(TownGate,key+GateHeld,held-1);
        }
    }
}

} // namespace Era
