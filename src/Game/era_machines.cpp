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
#include "era_rule_settings.h"
#include "era_rules.h"
#include "sskilltraits.h"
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
static const int s_type[] = {eCreatureBallista,eCreatureAmmoCart,eCreatureFirstAidTent,eCreatureCatapult};
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

// The rules of machine_profiles.luau keep these numbers of a hero. The shop
// and the equipment panel here read and write them by the same names.
static const char* const s_levels[]={"machine_upgrades.ballista","machine_upgrades.cart","machine_upgrades.tent"};
static const char* const s_away[]={"machine_upgrades.ballistaAway","machine_upgrades.cartAway",
                                   "machine_upgrades.tentAway","machine_upgrades.catapultAway"};
enum { MostLevels = 1000000, MachineSlots = 3*kNumHeroes };

static int mostMachines() { return setting(World::SettingMachines); }
bool countsMachines() { return mostMachines() > 1; }

void resetMachineHistory(int id)
{
    for (int i=0; i<3; ++i)
        store(MachineStockpile,3*id+i,0);
}

void configureMachines()
{
    static const World::Setting prices[] = {World::SettingBallistaPrice, World::SettingCartPrice, World::SettingTentPrice};
    for (int i=0; i<3; ++i)
        if (setting(prices[i]) > 0)
            creatureTable[s_type[i]].cost[GOLD] = setting(prices[i]);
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
    static const int skills[] = {eSecSkillBattlefieldBallistics, eSecSkillFirstAid, eSecSkillFirstAid, eSecSkillSiegeBallistics};
    return h.SSLevel[skills[index]];
}

// The first copy is the artifact. Additional copies travel with the equipment.
// Upgrade levels belong to the hero, even when the last machine is lost.
int machineAmount(const hero* h, int index)
{
    if (!equipped(h,index))
        return 0;
    int extra = countsMachines() ? read(MachineStockpile,3*h->id+index) : 0;
    return 1+(unsigned(extra)<unsigned(mostMachines()) ? extra : 0);
}

static int machineLevel(const hero* h, int index)
{
    if (unsigned(index)>=3 || unsigned(h->id)>=kNumHeroes)
        return 1;
    const int extra = Store::get(s_levels[index],Store::ScopeHero,h->id);
    return 1+(unsigned(extra)<=MostLevels ? extra : 0);
}

static bool campaignEquipment(const hero& source, const hero* receiver, int retained,
                              bool& upgrades, int& copies)
{
    CampaignEquipment e = {{0}};
    const int owner = receiver ? receiver->playerOwner : source.playerOwner;
    if (!handles(onCampaignEquipment) || !campaignActor(e.actor,source,receiver,owner))
        return false;
    e.levels = handles(onMachineNote);
    e.numbers = countsMachines();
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
        if (countsMachines())
            store(MachineStockpile,key,(copies & (1<<i)) ? read(CarriedMachine,MachineSlots+key) : 0);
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
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(index)>=3 || unsigned(count)>unsigned(mostMachines()))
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
    if (!countsMachines() || !h || unsigned(index)>=3)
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
    if (!countsMachines() || !captureMachines() || !winner || !loser || winner==loser ||
        unsigned(index)>=3 || unsigned(winner->playerOwner)>=kNumPlayers)
        return false;
    const int held=machineAmount(winner,index), available=machineAmount(loser,index);
    const int take=min(available,mostMachines()-held);
    if (take<=0 || !setMachines(winner,index,held+take))
        return false;
    return setMachines(loser,index,available-take);
}

// A negative number brings machines from the second hero to the first.
bool splitMachine(hero* src, hero* dest, int index, int count)
{
    if (!countsMachines() || !src || !dest || src->id==dest->id || unsigned(index)>=3 ||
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
    if (!countsMachines() || !window || !h)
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
    if (!countsMachines() || !h)
        return false;
    recount(h);
    int counts[3];
    for (int i=0; i<3; ++i)
        counts[i] = machineAmount(h,i);
    showCounts(countText(1,h,0,0).c_str(),counts);
    return true;
}

bool machineSlot(hero* h, int slot, bool right, hero* other)
{
    int index = slot-eArtifactSlotWarMachine1;
    if (!h || unsigned(index)>=4 || unsigned(h->id)>=kNumHeroes)
        return false;
    if (countsMachines() && index<3 && !right && other) {
        offerMachines(h,other,index);
        return true;
    }
    if (manageMachine(h,index,right))
        return true;
    if (!countsMachines() || index>=3 || !right)
        return false;
    countPopup(h,index);
    return true;
}

// A lost artifact takes its extra copies along before they are deployed.
void machineStart(combatManager& battle)
{
    for (int i=0; i<2; ++i)
        if (battle.Heroes[i] && countsMachines())
            recount(battle.Heroes[i]);
}

int extraMachineLimit() { return setting(World::SettingExtraMachines); }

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

// At a siege a Catapult has the walls. In the open, where only a rule can
// bring one, it shoots at stacks.
bool fieldCatapult(const army* a)
{
    return a && a->armyType==eCreatureCatapult && gpCombatManager &&
        gpCombatManager->fortificationLevel==eFortificationNone && !gpCombatManager->IsSurrounded && !skipMachines();
}

static char s_notes[2][combatManager::MAX_COMBAT_ARMIES+1][1001];

// The creature window tells what the level of a machine means.
void describeMachines(combatManager& battle)
{
    if (!handles(onMachineNote) || battle.IsQuickCombat())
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
    if (!handles(onMachineNote) || !battle.ValidHex(hex) || !battle.cell[hex].HasArmy())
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
