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
#include "era_dialog.h"
#include "era_demolition.h"
#include "era_rounds.h"
#include "era_ranks.h"
#include "era_site_battle.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_machines.h"
#include "era_changes.h"
#include "era_actor.h"
#include "era_actions.h"
#include "era_stock.h"
#include "era_store.h"
#include "era_cave.h"
#include "era_commanders.h"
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

enum { ballista, cart, tent, catapult };
static MachineRulesResult s_rules;
static const int s_type[] = {eCreatureBallista,eCreatureAmmoCart,eCreatureFirstAidTent,eCreatureCatapult};
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

// The rules of machine_profiles.luau keep these numbers of a hero. The shop
// and the equipment panel here read and write them by the same names.
static const char* const s_levels[]={"machine_upgrades.ballista","machine_upgrades.cart","machine_upgrades.tent"};
static const char* const s_away[]={"machine_upgrades.ballistaAway","machine_upgrades.cartAway",
                                   "machine_upgrades.tentAway","machine_upgrades.catapultAway"};
enum { MostMachines = 1000000, MachineSlots = 3*kNumHeroes };

void resetMachines()
{
    memset(&s_rules,0,sizeof(s_rules));
    for (int i=0; i<4; ++i)
        s_rules.skills[i]=-1;
}

void resetMachineHistory(int id)
{
    for (int i=0; i<3; ++i)
        store(MachineStockpile,3*id+i,0);
}

void configureMachines()
{
    resetMachines();
    if (!handles(onMachineRules))
        return;
    MachineRules e = {unitAvailable(eCreatureGhost)};
    if (!emit(e,s_rules))
        return;
    for (int i=0; i<3; ++i)
        if (s_rules.prices[i]>0)
            creatureTable[s_type[i]].cost[GOLD] = s_rules.prices[i];
}

static int machineIndex(int type)
{
    for (int i=0; i<4; ++i)
        if (s_type[i]==type)
            return i;
    return -1;
}

static bool equipped(const hero* h, int index)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(index)<3 &&
           h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type==eArtifactBallista+index;
}

static int machineSkill(const hero& h, int index)
{
    const int skill=s_rules.skills[index];
    return unsigned(skill)<kNumSecSkills ? h.SSLevel[skill] : 0;
}

// The first copy is the artifact. Additional copies travel with the equipment.
// Upgrade levels belong to the hero, even when the last machine is lost.
int machineAmount(const hero* h, int index)
{
    if (!equipped(h,index))
        return 0;
    int extra = s_rules.numbers ? read(MachineStockpile,3*h->id+index) : 0;
    return 1+(unsigned(extra)<MostMachines ? extra : 0);
}

static int machineLevel(const hero* h, int index)
{
    if (!s_rules.levels || unsigned(index)>=3 || unsigned(h->id)>=kNumHeroes)
        return 1;
    const int extra = Store::get(s_levels[index],Store::ScopeHero,h->id);
    return 1+(unsigned(extra)<=MostMachines ? extra : 0);
}

static bool campaignEquipment(const hero& source, const hero* receiver, int retained,
                              bool& upgrades, int& copies)
{
    CampaignEquipment e = {{0}};
    const int owner = receiver ? receiver->playerOwner : source.playerOwner;
    if (!handles(onCampaignEquipment) || !campaignActor(e.actor,source,receiver,owner))
        return false;
    e.levels = s_rules.levels;
    e.numbers = s_rules.numbers;
    int i;
    for (i=0; i<3; ++i) {
        e.worn[i] = equipped(&source,i);
        e.retained[i] = (retained & (1<<i)) != 0;
        e.equipped[i] = equipped(receiver,i);
    }
    CampaignEquipmentResult r = {0};
    if (!emit(e,r))
        return false;
    upgrades = r.upgrades != 0;
    copies = 0;
    for (i=0; i<3; ++i) {
        if (!r.copies[i])
            continue;
        // A listener can decline a transfer. It cannot equip a machine
        // or expand a scenario's artifact mask to create one.
        if (!e.numbers || !e.worn[i] || (receiver && (!e.retained[i] || !e.equipped[i]))) {
            report("A campaign rule tried to transfer copies of an unavailable war machine.");
            return false;
        }
        copies |= 1<<i;
    }
    if (upgrades && !e.levels) {
        report("A campaign rule tried to activate disabled war machine upgrades.");
        return false;
    }
    return true;
}

void carryMachines(const hero& source)
{
    bool upgrades;
    int copies;
    if (!campaignEquipment(source,NULL,0,upgrades,copies))
        return;
    const int id = source.id;
    for (int i=0; i<3; ++i) {
        const int key = 3*id+i;
        if (upgrades)
            store(CarriedMachine,key,Store::get(s_levels[i],Store::ScopeHero,id));
        store(CarriedMachine,MachineSlots+key,(copies & (1<<i)) ? read(MachineStockpile,key) : 0);
    }
}

void transferMachines(const hero& source, const hero& recipient, int retained)
{
    bool upgrades;
    int copies;
    if (!campaignEquipment(source,&recipient,retained,upgrades,copies))
        return;
    const int id = recipient.id;
    for (int i=0; i<3; ++i) {
        const int key = 3*id+i;
        if (upgrades)
            Store::set(s_levels[i],Store::ScopeHero,id,read(CarriedMachine,key));
        if (s_rules.numbers)
            store(MachineStockpile,key,(copies & (1<<i)) ? read(CarriedMachine,MachineSlots+key) : 0);
    }
}

static bool disabled(const hero* h, int index)
{
    return s_rules.levels && h && unsigned(h->id)<kNumHeroes &&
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
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(index)>=3 || unsigned(count)>MostMachines)
        return false;
    TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1+index);
    if (!count) {
        if (equipped(h,index))
            h->remove_artifact(slot);
    } else if (!equipped(h,index) && (h->get_artifact(slot).type!=eArtifactNone ||
                   !h->equip_artifact(TArtifact(eArtifactBallista+index),slot)))
        return false;
    store(MachineStockpile,3*h->id+index,count ? count-1 : 0);
    return true;
}

// Upgrades wait for the hero's next machine.
void dropMachine(hero* h, int index)
{
    setMachines(h,index,0);
}

// A lost artifact can no longer carry extra copies. Never change its level.
static void recount(const hero* h)
{
    for (int i=0; i<3; ++i)
        if (!equipped(h,i))
            store(MachineStockpile,3*h->id+i,0);
}

bool collectExtraMachine(hero* h, int artifact)
{
    int index = artifact-eArtifactBallista;
    if (!s_rules.numbers || !h || unsigned(index)>=3)
        return false;
    recount(h);
    if (!equipped(h,index))
        return false;
    return setMachines(h,index,machineAmount(h,index)+1);
}

// Combat already excluded retreats and surrenders. Transfer only surviving
// copies of real equipment. The winner keeps their own workshop level.
bool captureStock(hero* winner, hero* loser, int artifact)
{
    const int index=artifact-eArtifactBallista;
    if (!s_rules.numbers || !captureMachines() || !winner || !loser || winner==loser ||
        unsigned(index)>=3 || unsigned(winner->playerOwner)>=kNumPlayers)
        return false;
    const int held=machineAmount(winner,index), available=machineAmount(loser,index);
    const int take=min(available,MostMachines-held);
    if (take<=0 || !setMachines(winner,index,held+take))
        return false;
    return setMachines(loser,index,available-take);
}

// A negative number brings machines from the second hero to the first.
bool splitMachine(hero* src, hero* dest, int index, int count)
{
    if (!s_rules.numbers || !src || !dest || src->id==dest->id || unsigned(index)>=3 ||
        unsigned(src->id)>=kNumHeroes || unsigned(dest->id)>=kNumHeroes ||
        unsigned(src->playerOwner)>=kNumPlayers || unsigned(dest->playerOwner)>=kNumPlayers ||
        !count || count < -MostMachines || count > MostMachines)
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
    if (owned<count || held>MostMachines-count || !setMachines(dest,index,held+count))
        return false;
    // The donor has a real machine in its slot, so a reduction always fits.
    return setMachines(src,index,owned-count);
}

static const int s_machineItem[] = {eArtifactBallista,eArtifactAmmoCart,eArtifactFirstAidTent,eArtifactCatapult};

static bool machineNote(int kind, const hero* h, int index, int count, int mana, const char* old,
                        MachineNoteResult& r, int commander=-1)
{
    memset(&r,0,sizeof(r));
    if (!handles(onMachineNote))
        return false;
    MachineNote e = {kind,index,machineLevel(h,index),h->Level,machineSkill(*h,index)};
    strncpy(e.name,h->name,sizeof(e.name)-1);
    e.female = !h->IsMale();
    e.disabled = disabled(h,index);
    const TCreatureTypeTraits& t = creatureTable[s_type[index]];
    strncpy(e.title,count>1 ? t.m_plural_name : t.m_name,sizeof(e.title)-1);
    if (old)
        strncpy(e.old,old,sizeof(e.old)-1);
    e.mana = mana;
    e.maximum = h->GetMaxMana();
    e.equipped = h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type==s_machineItem[index];
    e.commander = commander;
    return emit(e,r) && r.text[0];
}

// A click on a machine, or on the empty place of the one that the hero's Commander brings.
static bool manageMachine(hero* h, int index, bool right)
{
    if (!right && (h->playerOwner!=gpGame->GetLocalPlayerGamePos() ||
                   unsigned(h->playerOwner)>=kNumPlayers || !gpGame->IsLocalHuman(h->playerOwner)))
        return false;
    int faction=-1;
    if (h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type!=s_machineItem[index]) {
        Commander c;
        if (!commanderState(h,c))
            return false;
        faction=c.faction;
    }
    MachineNoteResult r;
    if (!machineNote(right ? 1 : 2,h,index,1,0,NULL,r,faction))
        return false;
    const MemoryActor actor=MemoryActor::forHero(h->id,h->playerOwner);
    const bool away=disabled(h,index);
    NormalDialog(r.text,right ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_YESNO,-1,-1,
                 RES_ARTIFACT,s_machineItem[index],-1,0,-1,0,-1,0);
    if (!right && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT && actor.current() &&
        away==disabled(h,index))
        Store::set(s_away[index],Store::ScopeHero,h->id,!away);
    return true;
}

static std::string countText(int kind, const hero* h, int index, int count)
{
    MachineCount e = {kind};
    MachineCountResult r;
    r.text[0] = 0;
    strncpy(e.name,h->name,sizeof(e.name)-1);
    e.count = count;
    const TCreatureTypeTraits& t = creatureTable[s_type[index]];
    strncpy(e.title,count>1 ? t.m_plural_name : t.m_name,sizeof(e.title)-1);
    return emit(e,r) ? r.text : "";
}

static void countPopup(const hero* h, int index)
{
    const int count = machineAmount(h,index);
    NormalDialog(countText(0,h,index,count).c_str(),NORMAL_DIALOG_POPUP,-1,-1,
                 RES_MONSTER,MAKELONG(s_type[index],count),-1,0,-1,0,-1,0);
}

// A left click on a machine at a meeting: a window to divide them, one with Shift, all with Alt. Machines
// can go to an ally's hero, but not come from there.
static void offerMachines(hero* h, hero* other, int index)
{
    const int left = h->playerOwner, right = other->playerOwner;
    if (unsigned(left)>=8 || unsigned(right)>=8 || left!=gpGame->GetLocalPlayerGamePos() ||
        (left!=right && (!gpGame->OnSameTeam(left,right) || gpGame->IsHuman(left)==gpGame->IsHuman(right))))
        return;
    const int owned = machineAmount(h,index);
    const unsigned keys = gpInputManager->GetCurrQuals() &
        (MESSAGE_MODIFIER_SHIFT_KEYS|MESSAGE_MODIFIER_CONTROL_KEYS|MESSAGE_MODIFIER_ALT);
    if (!owned)
        return;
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
            return;
        count = to.numTroops[0]-held;
        if (count<0 && left!=right)
            return;
    } else if (!(keys & ~MESSAGE_MODIFIER_SHIFT_KEYS))
        count = 1;
    else if (keys==MESSAGE_MODIFIER_ALT)
        count = owned;
    if (!keys || count)
        splitMachine(h,other,index,count);
}

bool countsMachines()
{
    return s_rules.numbers!=0;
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
                                       "medfont.fnt",font::PRIMARY,MachineLabel+3*side+index,
                                       font::RIGHT_JUSTIFIED|font::BOTTOM_JUSTIFIED);
    label->status &= ~widget::WIDGET_ACTIVE;
    return label;
}

void labelMachines(heroWindow* window, int side, const hero* h)
{
    if (!s_rules.numbers || !window || !h)
        return;
    for (int i=0; i<3; ++i) {
        char text[16];
        sprintf(text,"%d",machineAmount(h,i));
        // These labels are inactive so clicks reach the artifact underneath.
        // Inactive textWidget::Main ignores WIDGET_SET_TEXT (5 WoG:78 calls SetText).
        textWidget* label = static_cast<textWidget*>(window->GetWidget(MachineLabel+3*side+i));
        if (label)
            label->SetText(text);
    }
}

// Three machines with their numbers below, instead of their names.
static void showCounts(const char* text, const int* counts)
{
    char numbers[3][16];
    const char* names[3];
    int i;
    for (i=0; i<3; ++i) {
        sprintf(numbers[i],"%d",counts[i]);
        names[i] = artifactTable[s_machineItem[i]].m_name;
        artifactTable[s_machineItem[i]].m_name = numbers[i];
    }
    NormalDialog(text,NORMAL_DIALOG_POPUP,-1,-1,RES_ARTIFACT,s_machineItem[0],RES_ARTIFACT,s_machineItem[1],
                 -1,0,RES_ARTIFACT,s_machineItem[2]);
    for (i=0; i<3; ++i)
        artifactTable[s_machineItem[i]].m_name = names[i];
}

// A right click on the quest log button.
bool machineList(const hero* h)
{
    if (!s_rules.numbers || !h)
        return false;
    recount(h);
    int counts[3];
    for (int i=0; i<3; ++i)
        counts[i] = machineAmount(h,i);
    showCounts(countText(1,h,0,0).c_str(),counts);
    return true;
}

static int factoryKey(const type_point& point)
{
    return 1000+3*tile(point);
}

// A right click on a War Machine Factory that a hero has visited this week.
bool factoryStock(const NewmapCell* cell)
{
    if (!s_rules.numbers || !cell || cell->type!=WAR_MACHINE_FACTORY)
        return false;
    const std::vector<CObject>& objects = gpGame->worldMap.Objects;
    if (unsigned(cell->object_type_index)>=objects.size())
        return false;
    const int key = factoryKey(objects[cell->object_type_index].get_trigger());
    const int owner = read(FactoryOwner,key)-1;
    const int viewer = gpGame->GetLocalPlayerGamePos();
    if (unsigned(owner)>=kNumPlayers || unsigned(viewer)>=kNumPlayers ||
        !gpGame->OnSameTeam(owner,viewer))
        return false;
    int counts[3];
    for (int i=0; i<3; ++i)
        counts[i] = read(MachineStock,key+i);
    showCounts(gQuickViewText[WAR_MACHINE_FACTORY],counts);
    return true;
}

bool machineSlot(hero* h, int slot, bool right, hero* other)
{
    int index = slot-eArtifactSlotWarMachine1;
    if (!h || unsigned(index)>=4 || unsigned(h->id)>=kNumHeroes)
        return false;
    if (s_rules.numbers && index<3 && !right && other) {
        offerMachines(h,other,index);
        return true;
    }
    if (s_rules.levels && manageMachine(h,index,right))
        return true;
    if (!s_rules.numbers || index>=3 || !right)
        return false;
    countPopup(h,index);
    return true;
}

// Bind the transaction to one actual source and buyer. A dialog can change
// the turn, occupant, owner, stock, price or equipment, or even load a map.
static bool factoryGate(const type_point& point)
{
    if (unsigned(point.x)>=MAP_WIDTH || unsigned(point.y)>=MAP_HEIGHT ||
        unsigned(point.z)>=gpGame->GetNumMapLevels())
        return false;
    const NewmapCell& cell = *gpGame->get_cell(point);
    if (cell.type==WAR_MACHINE_FACTORY)
        return cell.is_trigger!=0;
    if (cell.type!=HERO || unsigned(cell.GetHeroId())>=kNumHeroes)
        return false;
    const hero* visitor = gpGame->GetHero(cell.GetHeroId());
    return visitor && visitor->obscured_is_trigger() && visitor->get_obscured_type()==WAR_MACHINE_FACTORY;
}

struct StockSource {
    MemoryActor site, actor;
    type_point gate, origin;
    int city, buyer, day, phase, slot, object, visitor, garrison, identity, lastVisitor;
    bool human;

    StockSource(const town* t, const type_point& p, const hero* h, int when, bool manual, int wanted)
        : site(t ? MemoryActor::forTown(t->id,t->playerOwner,true) : MemoryActor::forMap()),
          actor(h ? MemoryActor::forHero(h->id,h->playerOwner) : MemoryActor::forMap()),
          gate(p), origin(h ? h->get_location() : p), city(t ? t->id : -1), buyer(h ? h->id : -1),
          day(gpGame->get_current_turn()), phase(when), slot(wanted),
          object(t ? -1 : int(gpGame->get_cell(p)->object_type_index)),
          visitor(t ? int(t->occupyingHero) : -1), garrison(t ? int(t->garrisonHero) : -1),
          identity(h ? h->m_mapIdentifier : -1), lastVisitor(t ? -1 : read(FactoryOwner,factoryKey(p))), human(manual)
    {
    }

    int key(const StockOffer& offer) const
    {
        return city<0 ? factoryKey(gate)+offer.machine : 2*city+(offer.counter==OrderCounterYard);
    }

    bool snapshot(StockOrder& e, int step) const;
    bool current(const StockOrder& quoted) const;
};

bool StockSource::snapshot(StockOrder& e, int step) const
{
    if (!site.current() || !actor.current() || day!=gpGame->get_current_turn())
        return false;
    const town* t = city<0 ? NULL : &gpGame->townPool[city];
    if (t) {
        if (unsigned(t->townType)>=kNumTownTypes || t->occupyingHero!=visitor || t->garrisonHero!=garrison)
            return false;
    } else if (!factoryGate(gate) || gpGame->get_cell(gate)->object_type_index!=object ||
               read(FactoryOwner,factoryKey(gate))!=lastVisitor) {
        return false;
    }

    memset(&e,0,sizeof(e));
    e.phase = phase;
    e.step = step;
    e.day = day;
    e.dailyLimit = s_rules.dailyLimit;
    e.town = city;
    e.owner = t ? int(t->playerOwner) : -1;
    e.hero = buyer;
    e.slot = slot;
    e.wallet.player = -1;
    const hero* h = buyer<0 ? NULL : gpGame->GetHero(THeroID(buyer));
    if (h) {
        const int owner = h->playerOwner;
        if (h->m_mapIdentifier!=identity || h->get_location()!=origin || human!=gpGame->IsHuman(owner) ||
            (human && owner!=gpGame->GetLocalPlayerGamePos()) || !snapshotWallet(e.wallet,owner))
            return false;
        if (t) {
            if (owner!=e.owner || (visitor!=buyer && (human || garrison!=buyer)))
                return false;
            e.garrison = buyer==garrison;
            e.visitor = unsigned(visitor)<kNumHeroes && gpGame->GetHero(THeroID(visitor))->playerOwner==owner;
            e.used = read(WorkshopDay,city)==day ? read(WorkshopCount,city) : 0;
            if (e.used<0)
                return false;
        }
        e.human = human;
        e.heroLevel = h->Level;
        strncpy(e.name,h->name,sizeof(e.name)-1);
    }
    const int smithy = t ? int(blacksmithArtifactType[t->townType].type)-eArtifactBallista : -1;
    for (int i=0; i<3; ++i) {
        StockOffer& offer = e.offers[i];
        offer.machine = i;
        if (!t) {
            offer.counter = OrderCounterFactory;
            offer.built = true;
        } else {
            const bool yard = t->townType==eTownStronghold && i==ballista;
            if (i!=smithy && !yard)
                continue;
            const int building = yard ? EXTRA_1_ID : BLACKSMITH_ID;
            offer.counter = yard ? OrderCounterYard : OrderCounterSmithy;
            offer.built = hasHall(*t) && t->HasBuilding(building,true);
            if (human) {
                const char* name = GetBuildingName(t->GetTownType(),building);
                if (name)
                    strncpy(offer.building,name,sizeof(offer.building)-1);
            }
        }
        offer.stock = read(MachineStock,key(offer));
        if (unsigned(offer.stock)>SHRT_MAX)
            return false;
        if (!h)
            continue;
        offer.owned = machineAmount(h,i);
        offer.level = machineLevel(h,i);
        offer.skill = machineSkill(*h,i);
        if (offer.owned || h->can_equip_artifact(TArtifact(s_machineItem[i]),TArtifactSlot(eArtifactSlotWarMachine1+i)))
            offer.room = MostMachines-offer.owned;
        GetMonsterCost(TCreatureType(s_type[i]),offer.price);
        for (int j=0; j<NUM_RESOURCES; ++j)
            if (offer.price[j]<0)
                return false;
        const char* title = creatureTable[s_type[i]].m_name;
        if (title)
            strncpy(offer.title,title,sizeof(offer.title)-1);
    }
    return slot<0 || e.offers[slot].built;
}

bool StockSource::current(const StockOrder& quoted) const
{
    StockOrder now;
    if (!snapshot(now,quoted.step))
        return false;
    // Both records start zeroed. Selected quantities belong to the panel.
    for (int i=0; i<3; ++i)
        now.offers[i].selected = quoted.offers[i].selected;
    return memcmp(&now,&quoted,sizeof(now))==0;
}

static bool permitted(const StockOrder& e, const StockOrderResult& r)
{
    const bool replenish = e.phase==OrderPhaseWeekly || e.phase==OrderPhaseFounded;
    const bool improve = r.action==OrderActionImprove;
    if (replenish!=(r.action==OrderActionRefill) || (improve ? !s_rules.levels : !s_rules.numbers))
        return false;
    if ((improve && e.town<0) || (r.action==OrderActionBrowse && (!e.human || e.step!=OrderStepOpen)) ||
        (e.step==OrderStepSelection && r.action!=OrderActionDeliver) ||
        (e.step==OrderStepRepeatOffer && !improve))
        return false;
    int total = 0;
    __int64 price[NUM_RESOURCES+1] = {0};
    for (int i=0; i<3; ++i) {
        const StockOffer& offer = e.offers[i];
        const int count = r.quantities[i];
        if (unsigned(count)>SHRT_MAX)
            return false;
        if (r.action==OrderActionDeliver && e.human && (e.step!=OrderStepSelection || count!=offer.selected))
            return false;
        if (!count)
            continue;
        if (offer.counter==OrderCounterNone || (e.slot>=0 && e.slot!=i))
            return false;
        if (replenish)
            continue;
        if (!offer.built)
            return false;
        if (improve) {
            if (!offer.owned || offer.level+count>r.ceiling || offer.level+count-1>MostMachines)
                return false;
        } else {
            if (r.action!=OrderActionDeliver || count>offer.stock || count>offer.room)
                return false;
            for (int j=0; j<NUM_RESOURCES; ++j)
                price[j] += __int64(count)*offer.price[j];
        }
        total += count;
    }
    if (improve && total) {
        if (total>e.dailyLimit-e.used || r.cost<0 || (e.human && (total!=1 || !r.text[0])))
            return false;
        price[GOLD] = r.cost;
    }
    for (int k=0; k<=NUM_RESOURCES; ++k)
        if (price[k]!=-__int64(r.payment.change[k]))
            return false;
    return replenish || canAdjust(e.wallet,r.payment);
}

static bool confirmUpgrade(const StockOrder& e, const StockOrderResult& r)
{
    if (!r.text[0] || e.slot<0)
        return false;
    const int art = s_machineItem[e.slot];
    const bool offer = r.quantities[e.slot]>0;
    TArtifactTraits& t = artifactTable[art];
    const TArtifactTraits saved = t;
    t.m_name = r.item;
    t.m_description = r.details;
    NormalDialog(r.text,offer ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,-1,-1,
                 RES_ARTIFACT,art,RES_SMALL_GOLD,r.cost,-1,0,-1,0);
    t = saved;
    return offer && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
}

// All lines share a wallet. Verify the whole request before the first
// change and debit only after all equipment slots accept their deliveries.
static bool settle(const StockSource& source, const StockOrder& e, const StockOrderResult& r)
{
    int i;
    if (r.action==OrderActionDeliver) {
        hero* h = gpGame->GetHero(THeroID(e.hero));
        for (i=0; i<3; ++i) {
            if (r.quantities[i] && !setMachines(h,i,e.offers[i].owned+r.quantities[i])) {
                for (int j=0; j<i; ++j)
                    if (r.quantities[j])
                        setMachines(h,j,e.offers[j].owned);
                return false;
            }
        }
    }
    int levels = 0;
    for (i=0; i<3; ++i) {
        const StockOffer& offer = e.offers[i];
        if (offer.counter==OrderCounterNone)
            continue;
        const int quantity = r.quantities[i];
        if (r.action==OrderActionRefill)
            store(MachineStock,source.key(offer),quantity);
        else if (r.action==OrderActionDeliver && quantity)
            store(MachineStock,source.key(offer),offer.stock-quantity);
        else if (r.action==OrderActionImprove && quantity) {
            Store::set(s_levels[i],Store::ScopeHero,e.hero,offer.level-1+quantity);
            levels += quantity;
        }
    }
    if (levels) {
        store(WorkshopDay,e.town,e.day);
        store(WorkshopCount,e.town,e.used+levels);
    }
    if (e.town<0)
        store(FactoryOwner,factoryKey(source.gate),e.wallet.player+1);
    if (e.hero>=0)
        applyChange(e.wallet,r.payment);
    return true;
}

static bool stockOrder(const StockSource& source)
{
    bool handled = false;
    Listener listener;
    for (bool more=firstListener(onStockOrder,listener); more; more=nextListener(listener)) {
        int step = OrderStepOpen;
        for (;;) {
            StockOrder e;
            if (!source.snapshot(e,step))
                return handled;
            StockOrderResult r = {0};
            if (!emitOne(listener,e,r) || r.action==OrderActionPass)
                break;
            handled = true;
            if (!permitted(e,r)) {
                rejectRequest(listener,"unauthorized stock order or inconsistent price");
                return true;
            }
            if (r.action==OrderActionBrowse) {
                StockSelection selection(e);
                chooseStock(gpGame->GetHero(THeroID(e.hero)),e,s_type,selection);
                if (!activeListener(listener) || !source.current(e))
                    return true;
                e.step = OrderStepSelection;
                for (int i=0; i<3; ++i) {
                    const int count = selection.chosen(i);
                    if (count<0 || count>e.offers[i].stock || count>e.offers[i].room)
                        return true;
                    e.offers[i].selected = count;
                }
                memset(&r,0,sizeof(r));
                if (!emitOne(listener,e,r) || r.action==OrderActionPass)
                    return true;
                if (!permitted(e,r)) {
                    rejectRequest(listener,"delivery differs from the accepted stock order");
                    return true;
                }
            }
            const bool ask = e.human && r.action==OrderActionImprove;
            if (ask && !confirmUpgrade(e,r))
                break;
            if (!activeListener(listener) || !source.current(e) || !settle(source,e,r))
                return true;
            if (e.human)
                refreshDialog();
            if (!ask)
                break;
            // Another quote requires a confirmed increase by one level.
            step = OrderStepRepeatOffer;
        }
    }
    return handled;
}

static bool townOrder(const town& site, const hero* h, int phase, int slot=-1)
{
    if (unsigned(site.id)>=gpGame->townPool.size() || &gpGame->townPool[site.id]!=&site ||
        (h && (unsigned(h->id)>=kNumHeroes || gpGame->GetHero(h->id)!=h)))
        return false;
    return stockOrder(StockSource(&site,type_point(site.mapX,site.mapY,site.mapZ),h,phase,
                                  phase==OrderPhaseClick,slot));
}

bool blacksmith(town* site, hero* h, int creature)
{
    const int slot = machineIndex(creature);
    if (!site || !h || unsigned(slot)>=3 || (!s_rules.levels && !s_rules.numbers))
        return false;
    // An allied shop does not grant access to its stock or daily allowance.
    return townOrder(*site,h,OrderPhaseClick,slot) || s_rules.numbers;
}

void machineVisit(hero* h, town* site)
{
    if (h && site && (s_rules.levels || s_rules.numbers))
        townOrder(*site,h,OrderPhaseVisit);
}

bool factory(hero* h, const type_point& point, bool human)
{
    if (!s_rules.numbers)
        return false;
    if (h && unsigned(h->id)<kNumHeroes && gpGame->GetHero(h->id)==h && factoryGate(point) &&
        h->mapZ==point.z && h->get_location().DistanceSquared(point)<=2)
        stockOrder(StockSource(NULL,point,h,OrderPhaseVisit,human,-1));
    return true;
}

void firstMachines(int townId)
{
    if (s_rules.numbers && unsigned(townId)<gpGame->townPool.size())
        townOrder(gpGame->townPool[townId],NULL,OrderPhaseFounded);
}

void mondayMachines()
{
    const int day = gpGame->get_current_turn();
    if (!s_rules.numbers || !s_rules.interval || day<s_rules.firstDelivery ||
        (day-s_rules.firstDelivery)%s_rules.interval)
        return;
    for (int i=0; i<gpGame->townPool.size(); ++i)
        townOrder(gpGame->townPool[i],NULL,OrderPhaseWeekly);
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                const type_point point(x,y,z);
                if (factoryGate(point))
                    stockOrder(StockSource(NULL,point,NULL,OrderPhaseWeekly,false,-1));
            }
}

static void resident(const town& city, int id, int phase)
{
    if (unsigned(id)<kNumHeroes) {
        const hero* h = gpGame->GetHero(THeroID(id));
        if (h && h->playerOwner==city.playerOwner)
            townOrder(city,h,phase);
    }
}

void machineDay(int owner)
{
    if ((!s_rules.levels && !s_rules.numbers) || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner))
        return;
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        const town& city = gpGame->townPool[i];
        if (city.playerOwner==owner) {
            resident(city,city.garrisonHero,OrderPhaseMorning);
            resident(city,city.occupyingHero,OrderPhaseMorning);
        }
    }
}

void machineEvening(int owner)
{
    if ((!s_rules.levels && !s_rules.numbers) || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner))
        return;
    const playerData& player = gpGame->player[owner];
    for (int i=0; i<player.numTowns; ++i) {
        const int id = player.towns[i];
        if (unsigned(id)>=gpGame->townPool.size())
            continue;
        const town& city = gpGame->townPool[id];
        if (city.playerOwner==owner) {
            resident(city,city.occupyingHero,OrderPhaseEvening);
            resident(city,city.garrisonHero,OrderPhaseEvening);
        }
    }
}

// Called while the hero still stands on the hex it leaves. The points come before the step is paid.
void cartStep(hero* h)
{
    if (!h || !handles(onMachineRules) || !h->get_location().is_valid())
        return;
    const bool water=gpGame->get_cell(h->get_location())->GroundSet==eTerrainWater;
    const int* gains=water ? s_rules.waterMovement : s_rules.landMovement;
    for (int i=0; i<3; ++i)
        if (gains[i] && equipped(h,i))
            h->currMobility=min(INT_MAX-gains[i],h->currMobility)+gains[i];
}

// A lost artifact takes its extra copies along before they are deployed.
void machineStart(combatManager& battle)
{
    for (int i=0; i<2; ++i)
        if (battle.Heroes[i] && s_rules.numbers)
            recount(battle.Heroes[i]);
}

int extraMachineLimit() { return s_rules.extraLimit; }

// Merge with an existing stack before asking for a new rear position. The
// guards of a bank stand there, and a fortress has no place for a Ballista.
int addMachines(combatManager& battle, hero* h, int side, int index, int type, int number, bool bank)
{
    const int which = machineIndex(type);
    if (!h || which<0 || unsigned(side)>=2 || unsigned(index)>combatManager::MAX_COMBAT_ARMIES ||
        number<1 || disabled(h,which))
        return 0;
    for (int i=0; i<index; ++i) {
        army& a = battle.Armies[side][i];
        if (a.armyType==type) {
            if (a.numTroops > INT_MAX-number || a.origNumTroops > INT_MAX-number)
                return 0;
            a.numTroops += number;
            a.origNumTroops += number;
            return 0;
        }
    }
    if (index >= combatManager::MAX_COMBAT_ARMIES || bank ||
        (which==ballista && side==COMBAT_DEFENDER && battle.fortificationLevel!=eFortificationNone))
        return 0;
    static const int hexes[2][2] = {{153,169}, {51,67}};
    army& a = battle.Armies[side][index];
    a.Init(TCreatureType(type),number,h,ECombatSide(side),index,hexes[which==ballista][side],-1);
    a.LoadResources();
    return 1;
}

// Only a rule can bring a Catapult to a battle in the open, where it shoots
// at stacks. At a siege it has the walls.
bool fieldCatapult(const army* a)
{
    return (s_rules.levels || s_rules.field) && a && a->armyType==eCreatureCatapult && gpCombatManager &&
        gpCombatManager->fortificationLevel==eFortificationNone && !gpCombatManager->IsSurrounded && !skipMachines();
}

static char s_notes[2][combatManager::MAX_COMBAT_ARMIES+1][1001];

// The creature window tells what the level of a machine means.
void describeMachines(combatManager& battle)
{
    if (!s_rules.levels || battle.IsQuickCombat())
        return;
    const bool siege = battle.fortificationLevel!=eFortificationNone;
    for (int side=0; side<2; ++side) {
        const hero* h = battle.Heroes[side];
        for (int i=0; h && i<battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            const int which = machineIndex(a.armyType);
            MachineNoteResult r;
            if (which<0 || a.numTroops<1 || (which==catapult && siege) ||
                !machineNote(3,h,which,a.numTroops,h->mana,which==catapult ? NULL : a.sMonInfo.special_ability,r))
                continue;
            strcpy(s_notes[side][i],r.text);
            a.sMonInfo.special_ability = s_notes[side][i];
        }
    }
}

// Added to the line that the mouse shows.
void machineHover(const combatManager& battle, int hex, char* text)
{
    if (!s_rules.levels || !battle.ValidHex(hex) || !battle.cell[hex].HasArmy())
        return;
    const army& a = battle.Armies[battle.cell[hex].armyGroup][battle.cell[hex].armyIndex];
    const hero* h = battle.Heroes[a.group];
    const int which = machineIndex(a.armyType);
    MachineNoteResult note;
    if (h && which>=0 && (which!=catapult || fieldCatapult(&a)) && machineNote(0,h,which,a.numTroops,0,NULL,note) &&
        strlen(text)+strlen(note.text)+2<sizeof(gText)) {
        strcat(text," ");
        strcat(text,note.text);
    }
}
}
