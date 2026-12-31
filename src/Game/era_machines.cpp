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
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_battle_hooks.h"
#include "era_machines.h"
#include "era_rule_settings.h"
#include "era_rules.h"
#include "sskilltraits.h"
#include "era_changes.h"
#include "era_actor.h"
#include "era_actions.h"
#include "era_stock.h"
#include "era_store.h"
#include "era_strikes.h"
#include "castle.h"
#include "recruit.h"
#include "exec.h"
#include "inputmgr.h"
#include "textwdgt.h"
#include "iconwdgt.h"
#include "adventureobjecttype.h"
#include "era_factions.h"
#include "soundmgr.h"
#include "era_balance.h"
#include "bridge.h"
#include "battle_turns.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// A hero can have several of the first three. The Catapult comes after them.
static const int s_type[] = {eCreatureBallista,eCreatureAmmoCart,eCreatureFirstAidTent,eCreatureCatapult};
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

// The rules of machine_profiles.luau keep these numbers of a hero.
static const char* const s_away[]={"machine_upgrades.ballistaAway","machine_upgrades.cartAway",
                                   "machine_upgrades.tentAway","machine_upgrades.catapultAway"};

static int mostMachines() { return setting(World::SettingMachines); }
bool countsMachines() { return mostMachines() > 1; }

void resetMachineHistory(int id)
{
    for (int i=0; i<StockedMachines; ++i)
        store(MachineStockpile,StockedMachines*id+i,0);
}

void configureMachines()
{
    static const World::Setting prices[] = {World::SettingBallistaPrice, World::SettingCartPrice, World::SettingTentPrice};
    for (int i=0; i<StockedMachines; ++i)
        if (setting(prices[i]) > 0)
            creatureTable[s_type[i]].cost[GOLD] = setting(prices[i]);
}

static int machineIndex(int type)
{
    for (int i=0; i<AllMachines; ++i)
        if (s_type[i]==type)
            return i;
    return -1;
}

static bool equipped(const hero* h, int index)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(index)<StockedMachines &&
           h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type==eArtifactBallista+index;
}

// The first copy is the artifact. Additional copies travel with the equipment.
// Upgrade levels belong to the hero, even when the last machine is lost.
int machineAmount(const hero* h, int index)
{
    if (!equipped(h,index))
        return 0;
    int extra = countsMachines() ? read(MachineStockpile,StockedMachines*h->id+index) : 0;
    return 1+(unsigned(extra)<unsigned(mostMachines()) ? extra : 0);
}

// Extra copies go with their machine to the next campaign map. "retained" are
// the machines that the scenario let the hero bring. A machine that waits
// there in the same place is another one.
void carryMachines(const hero& source)
{
    for (int i=0; i<StockedMachines; ++i)
        store(CarriedMachine,StockedMachines*source.id+i,max(0,machineAmount(&source,i)-1));
}

void transferMachines(const hero& source, const hero& recipient, int retained)
{
    if (!running() || !countsMachines() || recipient.playerOwner<0 || recipient.id!=source.id)
        return;
    for (int i=0; i<StockedMachines; ++i) {
        const bool kept = (retained & (1<<i)) && equipped(&recipient,i);
        store(MachineStockpile,StockedMachines*recipient.id+i,kept ? read(CarriedMachine,StockedMachines*source.id+i) : 0);
    }
}

static bool disabled(const hero* h, int index)
{
    return h && unsigned(h->id)<kNumHeroes &&
           Store::get(s_away[index],Store::ScopeHero,h->id);
}

bool machineEnabled(const hero& h, int type)
{
    const int which = machineIndex(type);
    return which>=0 && !disabled(&h,which);
}

bool deployedMachine(const army& stack)
{
    return machineIndex(stack.armyType)>=0 && stack.origPos<0;
}

bool setMachines(hero* h, int index, int count)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(index)>=StockedMachines || unsigned(count)>unsigned(mostMachines()))
        return false;
    TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1+index);
    if (!count) {
        if (equipped(h,index))
            h->remove_artifact(slot);
    } else if (!equipped(h,index) && (h->get_artifact(slot).type!=eArtifactNone ||
                   !h->equip_artifact(TArtifact(eArtifactBallista+index),slot)))
        return false;
    store(MachineStockpile,StockedMachines*h->id+index,count ? count-1 : 0);
    return true;
}

// A lost artifact can no longer carry extra copies. Never change its level.
static void recount(const hero* h)
{
    for (int i=0; i<StockedMachines; ++i)
        if (!equipped(h,i))
            store(MachineStockpile,StockedMachines*h->id+i,0);
}

bool collectExtraMachine(hero* h, int artifact)
{
    int index = artifact-eArtifactBallista;
    if (!countsMachines() || !h || unsigned(index)>=StockedMachines)
        return false;
    recount(h);
    if (!equipped(h,index))
        return false;
    return setMachines(h,index,machineAmount(h,index)+1);
}

// A negative number brings machines from the second hero to the first.
static bool splitMachine(hero* src, hero* dest, int index, int count)
{
    if (!countsMachines() || !src || !dest || src->id==dest->id || unsigned(index)>=StockedMachines ||
        unsigned(src->id)>=kNumHeroes || unsigned(dest->id)>=kNumHeroes ||
        unsigned(src->playerOwner)>=kNumPlayers || unsigned(dest->playerOwner)>=kNumPlayers ||
        !count || count < -mostMachines() || count > mostMachines())
        return false;
    if (src->playerOwner!=dest->playerOwner &&
        (count<0 || src->playerOwner!=gpGame->GetLocalPlayerGamePos() ||
         !gpGame->OnSameTeam(src->playerOwner,dest->playerOwner) ||
         gpGame->IsHuman(src->playerOwner)==gpGame->IsHuman(dest->playerOwner)))
        return false;
    if (count < 0)
        return splitMachine(dest,src,index,-count);
    const int owned = machineAmount(src,index);
    const int held = machineAmount(dest,index);
    if (owned<count || held>mostMachines()-count || !setMachines(dest,index,held+count))
        return false;
    // The donor has a real machine in its slot, so a reduction always fits.
    return setMachines(src,index,owned-count);
}

// A left click on a machine at a meeting: a window to divide them, one with Shift, all with Alt. Machines
// can go to an ally's hero, but not come from there. False for other places and where nobody counts them.
bool offerMachines(hero* h, hero* other, int slot)
{
    const int index = slot-eArtifactSlotWarMachine1;
    if (!countsMachines() || !h || !other || unsigned(index)>=StockedMachines || unsigned(h->id)>=kNumHeroes)
        return false;
    const int left = h->playerOwner, right = other->playerOwner;
    if (unsigned(left)>=kNumPlayers || unsigned(right)>=kNumPlayers || left!=gpGame->GetLocalPlayerGamePos() ||
        (left!=right && (!gpGame->OnSameTeam(left,right) || gpGame->IsHuman(left)==gpGame->IsHuman(right))))
        return true;
    const int owned = machineAmount(h,index);
    const unsigned keys = gpInputManager->GetCurrQuals() &
        (MESSAGE_MODIFIER_SHIFT_KEYS|MESSAGE_MODIFIER_CONTROL_KEYS|MESSAGE_MODIFIER_ALT);
    if (!owned)
        return true;
    int count = 0;
    if (!keys) {
        armyGroup from, to;
        from.armies[0] = to.armies[0] = TCreatureType(s_type[index]);
        from.numTroops[0] = owned;
        const int held = machineAmount(other,index);
        to.numTroops[0] = held;
        from.SplitArmy(0,&to,0,false,false);
        if (h->playerOwner!=left || other->playerOwner!=right ||
            machineAmount(h,index)!=owned || machineAmount(other,index)!=held || to.numTroops[0]<0)
            return true;
        count = to.numTroops[0]-held;
        if (count<0 && left!=right)
            return true;
    } else if (!(keys & ~MESSAGE_MODIFIER_SHIFT_KEYS))
        count = 1;
    else if (keys==MESSAGE_MODIFIER_ALT)
        count = owned;
    if (!keys || count)
        splitMachine(h,other,index,count);
    return true;
}

bool giveMachines(hero* h, hero* other, int slot)
{
    const int index = slot-eArtifactSlotWarMachine1;
    if (!countsMachines() || unsigned(index)>=StockedMachines)
        return false;
    const int count = min(machineAmount(h,index),mostMachines()-machineAmount(other,index));
    if (count > 0)
        splitMachine(h,other,index,count);
    return true;
}

void exchangeMachines(hero& left, hero& right)
{
    for (int i=0; i<StockedMachines; ++i) {
        const int held = machineAmount(&left,i), offered = machineAmount(&right,i);
        setMachines(&left,i,offered);
        setMachines(&right,i,held);
    }
}

// Numbers over the places of the three machines on the hero screen and, for both heroes, at a meeting.
//
//   +-----------+
//   |  machine  |  44 pixels
//   |        12 |
//   +-----------+
enum { MachineLabel = 0x260 };
textWidget* machineLabel(int x, int y, int side, int index)
{
    const int size = 20;
    textWidget* label = new textWidget(x+ARTIFACT_ICON_SIZE-size-2,y+ARTIFACT_ICON_SIZE-size,size,size,"",
                                       "medfont.fnt",font::PRIMARY,MachineLabel+StockedMachines*side+index,
                                       font::RIGHT_JUSTIFIED|font::BOTTOM_JUSTIFIED);
    label->status &= ~widget::WIDGET_ACTIVE;
    return label;
}

void labelMachines(heroWindow* window, int side, const hero* h)
{
    if (!countsMachines() || !window || !h)
        return;
    for (int i=0; i<StockedMachines; ++i) {
        char text[16];
        sprintf(text,"%d",machineAmount(h,i));
        // These labels are inactive so clicks reach the artifact underneath.
        // Inactive textWidget::Main ignores WIDGET_SET_TEXT (5 WoG:78 calls SetText).
        textWidget* label = static_cast<textWidget*>(window->GetWidget(MachineLabel+StockedMachines*side+i));
        if (label)
            label->SetText(text);
    }
}

// A lost artifact takes its extra copies along before they are deployed.
void machineStart(combatManager& battle)
{
    for (int i=0; i<2; ++i)
        if (battle.Heroes[i] && countsMachines())
            recount(battle.Heroes[i]);
}

// At a siege a Catapult has the walls. In the open, where only a rule can
// bring one, it shoots at stacks.
bool fieldCatapult(const army* a)
{
    return a && a->armyType==eCreatureCatapult && gpCombatManager &&
        gpCombatManager->fortificationLevel==eFortificationNone && !gpCombatManager->IsSurrounded && !fieldWithoutMachines();
}
}
