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
#include "era_cave.h"
#include "era_commanders.h"
#include "era_bank.h"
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

struct Machine {
    const army* stack;
    MachineStackResult stats;
    int start, generation;
};
static Machine s_deployed[2][4];
static int s_mana[2];
// The numbers of the machines do not count in this battle.
static bool s_apart;
enum { MostMachines = 1000000, MachineSlots = 3*kNumHeroes };

void clearTreatment()
{
    BattleTurns& turns = BattleStorage::turns();
    memset(&turns.treatment, 0, sizeof turns.treatment);
    turns.healer.generation = 0;
}

void prepareTreatment(const BattleStack& healer, const BattleTreatment& treatment)
{
    BattleTurns& turns = BattleStorage::turns();
    turns.healer = healer;
    turns.treatment = treatment;
}

// The same amount and owner must govern the cursor, target and actual cure.
static const BattleTreatment* heldTreatment(const army* expected = NULL)
{
    const BattleTurns& turns = BattleStorage::turns();
    const army* healer = turns.treatment.power > 0 ? resolveStack(turns.healer) : NULL;
    if (!healer || (expected && expected != healer) || healer->numTroops < 1 ||
        healer->get_controlling_side() != turns.healer.controller)
        return NULL;
    return &turns.treatment;
}

void resetMachines()
{
    memset(&s_rules,0,sizeof(s_rules));
    memset(s_deployed,0,sizeof(s_deployed));
    clearTreatment();
    s_apart = false;
}

void resetMachineHistory(int id)
{
    for (int i=0; i<3; ++i) {
        store(MachineLevel,3*id+i,0);
        store(MachineStockpile,3*id+i,0);
        store(MachineDisabled,3*id+i,0);
    }
    store(CatapultDisabled,id,0);
}

void configureMachines()
{
    resetMachines();
    if (!handles(onMachineRules))
        return;
    MachineRules e = {unitAvailable(eCreatureGhost)};
    if (!emit(e,s_rules))
        return;
    if (s_rules.numbers)
        store(MachineStockpile,MachineSlots,1);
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

static bool anyRules()
{
    return s_rules.levels || s_rules.field || s_rules.numbers;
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
    if (!s_rules.levels || unsigned(index)>=3)
        return 1;
    const int extra = read(MachineLevel,3*h->id+index);
    return 1+(unsigned(extra)<=MostMachines ? extra : 0);
}

// Older 73 saves used the same three cells for quantities and upgrades.
// Save both interpretations before overwriting either. The old level
// lookup swapped Cart with Tent, and counted the worn item as an upgrade.
static void importMachines(int id, const hero& source, Field field, int retained, bool upgrades)
{
    int extra[3];
    int i;
    for (i=0; i<3; ++i) {
        const int value = read(field,3*id+i);
        extra[i] = unsigned(value)<MostMachines ? value : 0;
    }
    for (i=0; i<3; ++i) {
        const int previous = i==cart ? tent : i==tent ? cart : ballista;
        const int level = extra[previous]+equipped(&source,previous);
        store(MachineLevel,3*id+i,upgrades ? level : 0);
        store(MachineStockpile,3*id+i,(retained & (1<<i)) && equipped(&source,i) ? extra[i] : 0);
    }
}

void loadMachineStockpiles()
{
    if (!s_rules.numbers || read(MachineStockpile,MachineSlots))
        return;
    for (int id=0; id<kNumHeroes; ++id)
        importMachines(id,*gpGame->GetHero(THeroID(id)),MachineLevel,7,s_rules.levels != 0);
    store(MachineStockpile,MachineSlots,1);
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
            store(CarriedMachine,key,read(MachineLevel,key));
        store(CarriedMachine,MachineSlots+key,(copies & (1<<i)) ? read(MachineStockpile,key) : 0);
    }
    // This marker identifies the two-array layout even when both rules
    // are off. Otherwise a later chapter imports a worn item as a level.
    store(CarriedMachine,2*MachineSlots+id,1);
}

void transferMachines(const hero& source, const hero& recipient, int retained)
{
    bool upgrades;
    int copies;
    if (!campaignEquipment(source,&recipient,retained,upgrades,copies))
        return;
    const int id = recipient.id;
    if (s_rules.numbers && !read(CarriedMachine,2*MachineSlots+id)) {
        importMachines(id,source,CarriedMachine,copies,upgrades);
        return;
    }
    for (int i=0; i<3; ++i) {
        const int key = 3*id+i;
        if (upgrades)
            store(MachineLevel,key,read(CarriedMachine,key));
        if (s_rules.numbers)
            store(MachineStockpile,key,(copies & (1<<i)) ? read(CarriedMachine,MachineSlots+key) : 0);
    }
}

static bool disabled(const hero* h, int index)
{
    return s_rules.levels && h && unsigned(h->id)<kNumHeroes &&
           (index==catapult ? read(CatapultDisabled,h->id) : read(MachineDisabled,3*h->id+index));
}

bool machineEnabled(const hero& h, int type)
{
    const int which = machineIndex(type);
    return which>=0 && !disabled(&h,which);
}

bool deployedMachine(const army& stack)
{
    const int which = machineIndex(stack.armyType);
    if (which<0 || unsigned(stack.group)>=2)
        return false;
    const Machine& m = s_deployed[stack.group][which];
    return m.stack==&stack && m.generation==stackGeneration(stack);
}

static bool setAmount(hero* h, int index, int count)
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
    setAmount(h,index,0);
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
    return setAmount(h,index,machineAmount(h,index)+1);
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
    if (take<=0 || !setAmount(winner,index,held+take))
        return false;
    return setAmount(loser,index,available-take);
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
    if (owned<count || held>MostMachines-count || !setAmount(dest,index,held+count))
        return false;
    // The donor has a real machine in its slot, so a reduction always fits.
    return setAmount(src,index,owned-count);
}

void shareMachines(hero* left, hero* right, bool human)
{
    if (!s_rules.numbers || human || !left || !right || left->playerOwner!=right->playerOwner)
        return;
    double strength = 0;
    int i;
    for (i=0; i<7; ++i)
        strength += double(left->heroArmy.numTroops[i])-right->heroArmy.numTroops[i];
    hero* src = strength>0 ? right : left;
    hero* dst = strength>0 ? left : right;
    for (i=0; i<3; ++i)
        splitMachine(src,dst,i,machineAmount(src,i));
}

static const int s_machineItem[] = {eArtifactBallista,eArtifactAmmoCart,eArtifactFirstAidTent,eArtifactCatapult};
static const int s_machineSkill[] = {eSecSkillBattlefieldBallistics,eSecSkillFirstAid,eSecSkillFirstAid,
                                     eSecSkillSiegeBallistics};

static bool machineNote(int kind, const hero* h, int index, int count, int mana, const char* old, MachineNoteResult& r)
{
    r.text[0] = 0;
    if (!handles(onMachineNote))
        return false;
    MachineNote e = {kind,index,machineLevel(h,index),h->Level,h->SSLevel[s_machineSkill[index]]};
    strncpy(e.name,h->name,sizeof(e.name)-1);
    e.female = !h->IsMale();
    e.disabled = disabled(h,index);
    const TCreatureTypeTraits& t = creatureTable[s_type[index]];
    strncpy(e.title,count>1 ? t.m_plural_name : t.m_name,sizeof(e.title)-1);
    if (old)
        strncpy(e.old,old,sizeof(e.old)-1);
    e.mana = mana;
    return emit(e,r) && r.text[0];
}

// A click on a machine, or on the empty place of the one that the hero's Commander brings.
static bool manageMachine(hero* h, int index, bool right)
{
    if (!right && (h->playerOwner!=gpGame->GetLocalPlayerGamePos() ||
                   unsigned(h->playerOwner)>=kNumPlayers || !gpGame->IsLocalHuman(h->playerOwner)))
        return false;
    if (h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type!=s_machineItem[index]) {
        Commander c;
        if (!commanderState(h,c) || !(index==tent ? c.faction==eTownRampart :
                                      index==ballista && c.faction==eTownStronghold))
            return false;
    }
    MachineNoteResult r;
    if (!machineNote(right ? 1 : 2,h,index,1,0,NULL,r))
        return false;
    const MemoryActor actor=MemoryActor::forHero(h->id,h->playerOwner);
    const bool away=disabled(h,index);
    NormalDialog(r.text,right ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_YESNO,-1,-1,
                 RES_ARTIFACT,s_machineItem[index],-1,0,-1,0,-1,0);
    if (!right && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT && actor.current() &&
        away==disabled(h,index))
        store(index==catapult ? CatapultDisabled : MachineDisabled,index==catapult ? h->id : 3*h->id+index,
              !away);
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
        offer.skill = h->SSLevel[s_machineSkill[i]];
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
            if (!offer.owned || offer.level+count>e.heroLevel)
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
        if (total>3-e.used || r.cost<0 || (e.human && (total!=1 || !r.text[0])))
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
            if (r.quantities[i] && !setAmount(h,i,e.offers[i].owned+r.quantities[i])) {
                for (int j=0; j<i; ++j)
                    if (r.quantities[j])
                        setAmount(h,j,e.offers[j].owned);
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
            store(MachineLevel,3*e.hero+i,offer.level-1+quantity);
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
    if (!s_rules.numbers || gpGame->get_current_turn()%7!=1)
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
    if (!s_rules.levels || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner))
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
    if (!s_rules.numbers || unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner))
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
    if (s_rules.cartMovement && equipped(h,cart) &&
        gpGame->get_cell(h->get_location())->GroundSet!=eTerrainWater)
        h->currMobility += s_rules.cartMovement;
}

void machineStart(combatManager& battle)
{
    memset(s_deployed,0,sizeof(s_deployed));
    s_apart = false;
    for (int i=0; i<2; ++i) {
        hero* h = battle.Heroes[i];
        if (h && s_rules.numbers)
            recount(h);
        s_mana[i] = h ? h->mana : 0;
    }
}

// A cart with levels does not go beyond the hero's own limit.
static int cartLimit(const hero* h, int side)
{
    const int most = h->GetMaxMana();
    return s_mana[side]<most ? s_mana[side] : most;
}

static void equip(Machine& m, army& a, int which)
{
    const MachineStackResult& r = m.stats;
    m.stack = &a;
    m.generation = stackGeneration(a);
    if (r.health)
        a.sMonInfo.hitPoints = a.origHitPoints = r.health;
    if (r.full)
        a.origNumTroops = r.full;
    if (which==catapult) {
        a.sMonInfo.damageLowBound = r.low;
        a.sMonInfo.damageHighBound = r.high;
        if (r.shots)
            a.sMonInfo.numShots = r.shots;
    }
}

static MachineStack describe(const hero* h, int which, int count)
{
    MachineStack e = {which,h->Level,h->GetStoredPrimarySkill(ePriSkillAttack),
        h->GetStoredPrimarySkill(ePriSkillDefense),h->SSLevel[s_machineSkill[which]],count,machineLevel(h,which),
        handles(onBattleExperience) && factionPolicy().enhanced,disabled(h,which)};
    return e;
}

// How many machines of a kind a hero brings, with their values in s_deployed.
static int prepareMachine(hero* h, int which, int base, int side)
{
    Machine& m = s_deployed[side][which];
    MachineStackResult& r = m.stats;
    memset(&m,0,sizeof(m));
    r.count = base;
    r.damagePercent = 100;
    // A Catapult already present as a troop stays with that formation.
    const bool troop=which==catapult && base>0;
    if (!troop && disabled(h,which))
        return 0;
    if (s_rules.levels || s_rules.field) {
        MachineStack e=describe(h,which,r.count);
        if (troop)
            e.away=false;
        if (!emit(e,r))
            r.count = base;
    }
    if (s_rules.numbers) {
        // settleMachines counts them when everybody stands on the field.
        const bool wild = side==COMBAT_DEFENDER && randomLeader();
        if (wild && which!=catapult)
            r.count = 1;
        m.start = wild ? 0 : machineAmount(h,which);
    }
    return r.count;
}

int deployMachine(army& a, hero* h, int type, int base, int side, int index, int hex)
{
    int which = machineIndex(type);
    if (!h || which<0 || unsigned(side)>=2)
        return 0;
    const int count = prepareMachine(h,which,base,side);
    if (count<=0)
        return 0;
    a.Init(TCreatureType(type),count,h,ECombatSide(side),index,hex,-1);
    equip(s_deployed[side][which],a,which);
    a.LoadResources();
    return 1;
}

// Field and siege Catapults share their real creature identity. In the
// open, use an existing troop before reserving a new rear hex.
static void rollCatapults(combatManager& battle)
{
    static const int hexes[2] = {119,135};
    for (int side=0; side<2; ++side) {
        hero* h = battle.Heroes[side];
        if (!h)
            continue;
        army* a=NULL;
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& candidate=battle.Armies[side][i];
            if (candidate.armyType==eCreatureCatapult && candidate.numTroops>0) {
                a=&candidate;
                break;
            }
        }
        const int count=prepareMachine(h,catapult,a ? a->numTroops : 0,side);
        if (!a && count>0)
            a=battle.AddArmy(ECombatSide(side),eCreatureCatapult,count,hexes[side],0,0);
        if (a)
            equip(s_deployed[side][catapult],*a,catapult);
    }
}

int extraMachineLimit() { return s_rules.extraLimit; }

// A Hierophant brings tents and an Ogre Leader ballistas (npc.cpp, PlaceNPC2).
// They join the hero's own stack or stand on two rear hexes. "game bug fixes
// extended" (0x76b889, 0x76b97b) refuses a new stack in a creature bank, and
// new ballistas behind the walls of a town.
int addMachines(combatManager& battle, hero* h, int side, int index, int type, int number, bool bank)
{
    int which = machineIndex(type);
    if (!h || which<0 || unsigned(side)>=2 || number<1 || disabled(h,which))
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
        (which==ballista && side==COMBAT_DEFENDER && battle.fortificationLevel>eFortificationNone))
        return 0;
    static const int hexes[2][2] = {{153,169}, {51,67}};
    army& a = battle.Armies[side][index];
    Machine& m = s_deployed[side][which];
    memset(&m,0,sizeof(m));
    m.stats.count = number;
    m.stats.damagePercent = 100;
    if (s_rules.levels || s_rules.field) {
        emit(describe(h,which,number),m.stats);
        m.stats.count = number;
    }
    a.Init(TCreatureType(type),number,h,ECombatSide(side),index,hexes[which==ballista][side],-1);
    equip(m,a,which);
    a.LoadResources();
    return 1;
}

static const MachineStackResult* stats(const army* a)
{
    if (!anyRules() || !a || unsigned(a->group)>=2)
        return NULL;
    int which = machineIndex(a->armyType);
    if (which<0)
        return NULL;
    const Machine& m = s_deployed[a->group][which];
    if (deployedMachine(*a))
        return &m.stats;
    // Troops and equipment use the same hero's upgrades.
    return s_rules.levels && which!=catapult && a->origPos>=0 && m.stats.health ? &m.stats : NULL;
}

bool fieldCatapult(const army* a)
{
    return a && a->armyType==eCreatureCatapult && stats(a)!=NULL;
}

int machineArmor(const army* a, int defense)
{
    const MachineStackResult* r = stats(a);
    return r ? defense-int(double(defense)*r->penetration/100) : defense;
}

bool longShot(const army* a)
{
    const MachineStackResult* r = stats(a);
    return r && r->noRange;
}

int machineDamage(const army* a, const army* target, int damage, int base, bool simulated)
{
    const MachineStackResult* r = stats(a);
    if (!r)
        return damage;
    const hero* h = a->get_controller();
    if (!simulated && h && handles(onMachineHit) && gpCombatManager->fortificationLevel==eFortificationNone) {
        MachineHit e = {machineIndex(a->armyType),a->numTroops,h->Level,target->numTroops};
        MachineHitResult hit = {0};
        if (emit(e,hit) && hit.slain && target->numTroops>1) {
            // Let the hit resolve the extra casualty so shields, casualty
            // accounting and reactions all see the same blow.
            const int hp = target->sMonInfo.hitPoints;
            if (hp>0)
                damage = damage>INT_MAX-hp ? INT_MAX : damage+hp;
            if (hit.note[0] && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow) {
                gpCombatManager->mainWindow->combat_message(hit.note,true,false);
                gpCombatManager->SpellEffect(82,const_cast<army*>(target),100,false);
            }
        }
    }
    // A real shot counts only as the action of the turn.
    if (r->damagePercent<=100 || (!simulated && gpCombatManager->giNextAction!=COMBAT_ACTION_ARMY_SHOOT_ATTACK))
        return damage;
    const double amount = damage+double(r->damagePercent-100)*base/100;
    return amount<=damage ? damage : amount>=INT_MAX ? INT_MAX : int(amount);
}

static bool watched()
{
    return !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow;
}

void machineShot(army* a, army* target)
{
    const int which = a ? machineIndex(a->armyType) : -1;
    const hero* h = a ? a->get_controller() : NULL;
    if (which<0 || !h || !stats(a) || !handles(onMachineDone) || !target || target->numTroops<=0 || a->numTroops<=0)
        return;
    MachineDone e = {which,h->SSLevel[s_machineSkill[which]],target->armyType,target->numTroops,target->sMonInfo.speed};
    MachineDoneResult r = {e.speed};
    if (!emit(e,r))
        return;
    if (r.note[0] && watched()) {
        gpCombatManager->mainWindow->combat_message(r.note,true,false);
        launch_sample("muckmire");
        gpCombatManager->SpellEffect(eSpellEffectMuckAndMire,target,100,false);
    }
    target->sMonInfo.speed = r.speed;
    if (r.fireball && gpCombatManager->ValidSpellTargetArmy(eSpellSpontaneousCombustion,a->group,target,true,
                                                  combatManager::eCasterCreature))
        gpCombatManager->CastSpell(eSpellSpontaneousCombustion,target->gridIndex,
                                   combatManager::eCasterCreature,-1,TSkillMastery(e.skill),3);
}

// The hero's stack gets the other machines, over those that a Commander has brought. A hero who leads wild
// creatures has some for their hit points.
static void countMachines(combatManager& battle)
{
    for (int side=0; side<2; ++side) {
        const hero* h = battle.Heroes[side];
        const bool wild = side==COMBAT_DEFENDER && randomLeader();
        double crowd = 0;
        int i;
        for (i=0; wild && i<battle.numArmies[side]; ++i) {
            const army& a = battle.Armies[side][i];
            if (a.numTroops>0 && !a.Is(creatureSiegeWeapon))
                crowd += double(a.numTroops)*a.sMonInfo.hitPoints;
        }
        for (i=0; h && i<3; ++i) {
            Machine& m = s_deployed[side][i];
            if (!m.stack || (!wild && !m.start))
                continue;
            army& a = const_cast<army&>(*m.stack);
            MachineNumber e = {i,a.numTroops,m.start,s_apart,crowd>=INT_MAX ? INT_MAX : int(crowd)};
            MachineNumberResult r = {a.numTroops};
            if (emit(e,r)) {
                a.origNumTroops += r.count-a.numTroops;
                a.numTroops = r.count;
            }
        }
    }
}

// TrainerX 2048-2097 can give a hero machines as ordinary troops. WoG 24:353
// checks every live stack. The deployment switch only removes equipment.
static bool setupMachine(army& a, const hero* h, int which, bool siege)
{
    Machine& m = s_deployed[a.group][which];
    if (m.stack==&a)
        return true;
    if (a.origPos<0 || (which==catapult && siege))
        return false;
    MachineStack e = describe(h,which,a.numTroops);
    e.away = false;
    MachineStackResult r = {0};
    r.count = a.numTroops;
    r.damagePercent = 100;
    if (!emit(e,r) || !r.health)
        return false;
    a.sMonInfo.hitPoints = a.origHitPoints = r.health;
    a.residualDamage = 0;
    // Keep ownership, losses and the option 73 count with the equipped stack.
    if (which!=catapult && !m.stack)
        m.stats = r;
    return true;
}

static char s_notes[2][combatManager::MAX_COMBAT_ARMIES+1][1001];

// Right after all machines are in place.
void settleMachines(combatManager& battle, bool bank)
{
    if ((s_rules.levels || s_rules.field) && !bank && !skipMachines() &&
        battle.fortificationLevel==eFortificationNone)
        rollCatapults(battle);
    if (s_rules.numbers) {
        int site = battle.EventCell ? battle.EventCell->type : NOTHING;
        if (site==HERO && battle.Heroes[0])
            site = battle.Heroes[0]->get_obscured_type();
        s_apart = bank || site==PYRAMID;
        countMachines(battle);
    }
    if (!s_rules.levels && !s_rules.field)
        return;
    const bool siege = battle.fortificationLevel!=eFortificationNone;
    const bool visible = !battle.IsQuickCombat();
    for (int side=0; side<2; ++side) {
        const hero* h = battle.Heroes[side];
        for (int i=0; h && i<battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            if (!s_rules.levels)
                continue;
            const int which = machineIndex(a.armyType);
            if (which<0 || a.numTroops<1 || !setupMachine(a,h,which,siege))
                continue;
            if (!visible)
                continue;
            MachineNoteResult r;
            if (machineNote(3,h,which,a.numTroops,cartLimit(h,side),which==catapult ? NULL : a.sMonInfo.special_ability,r)) {
                strcpy(s_notes[side][i],r.text);
                a.sMonInfo.special_ability = s_notes[side][i];
            }
        }
    }
}

static __int64 smaller(__int64 a, __int64 b)
{
    return a<b ? a : b;
}

// How many creatures of a stack come back when a tent heals this much.
static int revived(const army& a, int power)
{
    const int hp = a.sMonInfo.hitPoints;
    if (power<=a.residualDamage || hp<1 || a.numTroops>=a.origNumTroops)
        return 0;
    const __int64 then = smaller(__int64(a.numTroops)*hp-a.residualDamage+power,__int64(a.origNumTroops)*hp);
    return int((then+hp-1)/hp)-a.numTroops;
}

static void addNote(char* line, const char* note)
{
    if (strlen(line)+strlen(note)+2<sizeof(gText)) {
        strcat(line," ");
        strcat(line,note);
    }
}

// Added to the line that the mouse shows.
void machineHover(const combatManager& battle, int hex, int command, char* text)
{
    if (!anyRules() || !battle.ValidHex(hex) || !battle.cell[hex].HasArmy())
        return;
    const army& a = battle.Armies[battle.cell[hex].armyGroup][battle.cell[hex].armyIndex];
    const hero* h = battle.Heroes[a.group];
    const int which = machineIndex(a.armyType);
    MachineNoteResult note;
    if (s_rules.levels && h && which>=0 && stats(&a) && machineNote(0,h,which,a.numTroops,0,NULL,note))
        addNote(text,note.text);
    const BattleTreatment* care = command == SELECT_FIRST_AID ? heldTreatment() : NULL;
    if (care && handles(onTentNote)) {
        const int loss = tentLoss(&a);
        const int low = min(care->low, loss), high = min(care->high, loss);
        TentNote e = {low,high,revived(a,low),revived(a,high)};
        TentNoteResult r;
        r.text[0] = 0;
        if (emit(e,r) && r.text[0])
            addNote(text,r.text);
    }
}

void machineRound(combatManager& battle)
{
    if (!anyRules() || roundNow()<1)
        return;
    for (int i=0; i<2; ++i) {
        hero* h = battle.Heroes[i];
        if (!h)
            continue;
        if (s_rules.levels) {
            const int limit = cartLimit(h,i);
            for (int j=0; j<battle.numArmies[i]; ++j) {
                army& a = battle.Armies[i][j];
                if (a.armyType!=eCreatureAmmoCart || a.numTroops<=0 || a.Is(creatureDead) ||
                    !stats(&a) || h->mana>=limit)
                    continue;
                const int mana = h->mana+stats(&a)->mana;
                h->mana = short(mana<limit ? mana : limit);
                if (watched()) {
                    launch_sample("MagChFil");
                    battle.SpellEffect(eSpellEffectMagicChannel_Spew,&a,100,false);
                }
            }
        }
        const Machine& m = s_deployed[i][cart];
        if (s_rules.numbers && !s_apart && m.stack && deployedMachine(*m.stack) && m.stack->numTroops>0 &&
            !m.stack->Is(creatureDead) && h->mana<s_mana[i])
            h->mana = short(min(h->mana+m.stack->numTroops,s_mana[i]));
    }
}

// The winner and a hero who has surrendered keep the machines that are left, but not more than they had. One of
// each kind comes along on a retreat.
void collectMachines(combatManager& b, int winner)
{
    for (int side=0; side<2; ++side)
        for (int i=0; i<3; ++i) {
            Machine& m = s_deployed[side][i];
            hero* h = b.Heroes[side];
            if (!s_rules.numbers || s_apart || !h || !m.start || !m.stack)
                continue;
            int left = deployedMachine(*m.stack) ? m.stack->numTroops : 0;
            if (left>m.start)
                left = m.start;
            if (side!=winner && !b.SideSurrendered[side]) {
                // LootDeadHero transfers surviving equipment after this
                // settlement. Leave those copies on the defeated hero.
                if (b.SideRetreated[side] && left>1)
                    left = 1;
                else if (!b.SideRetreated[side] &&
                         (!captureMachines() || unsigned(winner)>=2 || !b.Heroes[winner]))
                    left = 0;
            }
            setAmount(h,i,left>0 ? left : 0);
        }
    memset(s_deployed,0,sizeof(s_deployed));
    clearTreatment();
}

static bool wounded(const combatManager& battle, int side)
{
    for (int i=0; i<battle.numArmies[side]; ++i) {
        const army& a = battle.Armies[side][i];
        if (a.armyType>=0 && a.numTroops>0 && (a.origNumTroops>a.numTroops || a.residualDamage>0))
            return true;
    }
    return false;
}

void snapshotAid(const combatManager& battle, const army& stack, BattleAid& e, BattleTreatment& current)
{
    const int side = stack.get_controlling_side();
    if (unsigned(side) >= 2)
        return;
    const BattleTreatment* care = heldTreatment(&stack);
    if (care)
        current = *care;
    const hero* h = battle.Heroes[side];
    if (h) {
        const THeroSpecificAbility& a = akHeroSpecificAbilities[h->id];
        e.level = h->Level;
        e.skill = h->SSLevel[eSecSkillFirstAid];
        e.specialist = a.m_type==eHeroAbilitySecondarySkill && a.m_skill==eSecSkillFirstAid;
        // The hero sheet already applies the cap and interprets negative
        // Defense, including GEM's reserved bytes 250 through 255.
        e.defense = h->GetPrimarySkill(ePriSkillDefense);
        e.owned = machineLevel(h,tent);
    }
    e.wounded = wounded(battle,side);
}

bool tentRepairs()
{
    const BattleTreatment* care = heldTreatment();
    return care && care->machines;
}

int tentLoss(const army* target)
{
    if (!heldTreatment() || target->numTroops>=target->origNumTroops)
        return target->residualDamage;
    double total = double(target->origNumTroops-target->numTroops)*target->sMonInfo.hitPoints+
                   target->residualDamage;
    return total>=INT_MAX ? INT_MAX : int(total);
}

// The stack that has lost the most hit points, the first one of equals.
int tentTarget(const combatManager& battle, int side)
{
    int best = NO_COMBAT_STACK;
    double most = 0;
    const BattleTreatment* care = heldTreatment();
    if (!care)
        return best;
    for (int i=0; i<battle.numArmies[side]; ++i) {
        const army& a = battle.Armies[side][i];
        if (a.armyType<0 || a.Is(creatureDead) || a.numTroops<1 || (a.Is(creatureSiegeWeapon) && !care->machines))
            continue;
        const int loss = tentLoss(&a);
        if (loss>most) {
            most = loss;
            best = i;
        }
    }
    return best;
}

// Consume one scripted treatment against the original wound. Health
// gained from other effects is never part of the resurrection limit.
int tentHeals(army* target)
{
    const BattleTreatment* care = heldTreatment();
    if (!care)
        return -1;
    const int healed = min(tentLoss(target), care->power);
    clearTreatment();
    if (target->numTroops<1 || target->Is(creatureDead) || target->sMonInfo.hitPoints<1)
        return 0;
    const int raised = revived(*target, healed);
    target->numTroops += raised;
    target->residualDamage = int(__int64(raised)*target->sMonInfo.hitPoints + target->residualDamage - healed);
    return healed;
}
}
