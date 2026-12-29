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
#include "era_career.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_relics.h"
#include "era_gear.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_creature_bank.h"
#include "era_ranks.h"
#include "cmbtmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

int wornBonus(int item,int skill,int level)
{
    return g_artifactPrimarySkillBonuses[item][skill] + artifactBonus(item,skill) + gearBonus(item,skill)
        + (item==eArtifactArmorOfTheDamned ? armorBonus(level) : 0);
}

static ItemSlot position(const type_artifact& artifact)
{
    ItemSlot item;
    item.item=unsigned(artifact.type)<kNumArtifactTypes ? artifact.type : -1;
    item.spell=item.item==eArtifactSpellScroll && unsigned(artifact.spell)<kNumSpells ? artifact.spell : -1;
    return item;
}

void snapshotInventory(Inventory& inventory,const hero& who)
{
    for (int i=0; i<kNumArtifactSlots; ++i) {
        const ItemSlot item=position(who.get_artifact(TArtifactSlot(i)));
        inventory.body[i]=item.item;
        inventory.bodySpells[i]=item.spell;
    }
    for (int j=0; j<HERO_BACKPACK_CAPACITY; ++j) {
        const ItemSlot item=position(who.get_backpack(j));
        inventory.pack[j]=item.item;
        inventory.packSpells[j]=item.spell;
    }
    inventory.switches=unsigned(who.id)<kNumHeroes ? read(GearDisabled,who.id) : 0;
}

bool matchesInventory(const Inventory& inventory,const hero& who)
{
    Inventory live;
    snapshotInventory(live,who);
    return !memcmp(&inventory,&live,sizeof(live));
}

static int copies(const hero* h,int item,int exclude)
{
    int n=0;
    for (int i=0; i<kNumArtifactSlots; ++i)
        if (i!=exclude && h->get_artifact(TArtifactSlot(i)).type==item)
            ++n;
    return n;
}

int carried(const hero* h,int item)
{
    int n=copies(h,item,-1);
    for (int i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (h->get_backpack(i).type==item)
            ++n;
    return n;
}

// Match equip_artifact without taking the hero's gear off. The combination
// grants each component's built-in stats and only the product's script bonuses.
int equippedBonus(const hero& who,int skill)
{
    int bonus=0;
    for (int slot=0; slot<kNumArtifactSlots; ++slot) {
        const int id=who.get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(id)>=kNumArtifactTypes)
            continue;
        bonus+=wornBonus(id,skill,who.Level);
        const int combo=akArtifactTraits[id].m_comboType;
        if (combo!=NO_ARTIFACT_COMBINATION) {
            const std::bitset<kNumArtifactTypes>& pieces=g_combinationArtifacts[combo].m_components;
            for (int part=0; part<kNumArtifactTypes; ++part)
                if (pieces[part])
                    bonus+=g_artifactPrimarySkillBonuses[part][skill];
        }
    }
    return bonus;
}

static void equipmentView(Equipment& e,const hero& who,EquipmentPhaseNames phase,int slot,
                          const type_artifact& changed,int loan)
{
    e.phase=phase;
    e.hero=who.id;
    e.owner=who.playerOwner;
    const int player=unsigned(e.owner)<kNumPlayers ? e.owner : giCurPlayer;
    e.human=gpGame && unsigned(player)<kNumPlayers && gpGame->IsHuman(player);
    snapshotInventory(e.inventory,who);
    e.slot=slot;
    e.changed=position(changed);
    e.temporary=temporaryEquipment();
    for (int i=0; i<kNumSecSkills; ++i)
        e.skills[i]=unsigned(who.SSLevel[i])<=eMasteryExpert ? who.SSLevel[i] : 0;
    e.assigned=gearLesson(e.changed.item);
    e.loan=loan;
    e.week=read(CurrentMagicWeek,0);
    e.nativePower=phase==EquipmentPhaseCombat ? equippedBonus(who,ePriSkillPower) : 0;
}

static bool altersStats(const EquipmentResult& r)
{
    for (int i=0; i<kNumPrimarySkills; ++i)
        if (r.stats[i])
            return true;
    return false;
}

static int equipmentPower(const hero* who)
{
    Listener listener;
    if (!who || !firstListener(onEquipment,listener))
        return 0;
    int total=0;
    do {
        Equipment e={0};
        equipmentView(e,*who,EquipmentPhaseCombat,-1,type_artifact(),-1);
        EquipmentResult r={{0}};
        if (!emitOne(listener,e,r) || !activeListener(listener))
            continue;
        if (altersStats(r) || r.morale || r.luck || r.rank!=EquipmentRankNone) {
            rejectRequest(listener,"a combat equipment query permits only temporary Power");
            continue;
        }
        total=min(249,total+r.extraPower);
    } while (nextListener(listener));
    return total;
}

static const BattleEquipment* s_equipment;

BattleEquipment::BattleEquipment(const hero* left,const hero* right,const combatManager* battle)
    : m_previous(s_equipment), m_battle(battle)
{
    m_owners[0]=left;
    m_owners[1]=right;
    m_power[0]=equipmentPower(left);
    m_power[1]=equipmentPower(right);
    s_equipment=m_power[0] || m_power[1] ? this : NULL;
}

BattleEquipment::~BattleEquipment()
{
    s_equipment=m_previous;
}

int combatPower(const hero* who,int base)
{
    const BattleEquipment* fight=s_equipment;
    if (!fight || (fight->m_battle && fight->m_battle->bBattleOver))
        return base;
    for (int side=0; side<2; ++side)
        if (who==fight->m_owners[side])
            return min(primaryCap(),base+fight->m_power[side]);
    return base;
}

// Only a single listener may claim a rank from one slot. A removal must
// address the exact skill lent on equip, even if assignments have changed.
static bool validEquipment(const Equipment& e,const EquipmentResult& r,const hero& who,bool claimed)
{
    if (r.extraPower || (e.phase==EquipmentPhaseRestore && altersStats(r)))
        return false;
    const int morale=who.moraleBonus+r.morale, luck=who.luckBonus+r.luck;
    if (morale<SCHAR_MIN || morale>SCHAR_MAX || luck<SCHAR_MIN || luck>SCHAR_MAX)
        return false;
    if (r.rank==EquipmentRankNone)
        return true;
    if (claimed || e.temporary || e.slot<0 || who.SSLevel[r.skill]!=e.skills[r.skill])
        return false;
    if (r.rank==EquipmentRankRelease)
        return e.phase==EquipmentPhaseRemove && e.skills[r.skill]>0 &&
               (e.loan==r.skill || (e.loan==-2 && e.assigned==r.skill));
    return e.phase==EquipmentPhaseEquip && e.skills[r.skill]<eMasteryExpert;
}

static void applyEquipment(hero& who,int slot,const type_artifact& item,EquipmentPhaseNames phase)
{
    Listener listener;
    if (!firstListener(onEquipment,listener))
        return;
    // GearSeed keys 0..10 hold assignments. A real worn slot stores the
    // borrowed skill + 1, or -1 if the grant was declined or permanent.
    // Old saves have no record. A trial hero never writes to the original.
    const bool saved=slot>=0 && !temporaryEquipment() && gpGame && unsigned(who.id)<kNumHeroes &&
                     &who==gpGame->GetHero(who.id);
    const int key=16+who.id*kNumArtifactSlots+slot;
    const int grant=saved ? read(GearSeed,key) : 0;
    const int loan=phase!=EquipmentPhaseRemove ? -1 : !grant ? -2 :
                   grant>0 && grant<=kNumSecSkills ? grant-1 : -1;
    bool claimed=false;
    int lent=-1;
    do {
        Equipment e={0};
        equipmentView(e,who,phase,slot,item,loan);
        EquipmentResult r={{0}};
        if (!emitOne(listener,e,r) || !activeListener(listener))
            continue;
        if (who.id!=e.hero || who.playerOwner!=e.owner || !matchesInventory(e.inventory,who) ||
            !validEquipment(e,r,who,claimed)) {
            rejectRequest(listener,"equipment request exceeds its current slot, grant or phase");
            continue;
        }
        if (r.rank!=EquipmentRankNone) {
            claimed=true;
            const int level=e.skills[r.skill]+(r.rank==EquipmentRankRelease ? -1 : 1);
            setSkill(&who,r.skill,level);
            if (r.rank==EquipmentRankLend)
                lent=r.skill;
        }
        for (int i=0; i<kNumPrimarySkills; ++i)
            if (r.stats[i])
                who.AdjustPrimarySkill(i,r.stats[i]);
        who.moraleBonus+=r.morale;
        who.luckBonus+=r.luck;
    } while (nextListener(listener));
    if (saved && (grant || claimed || gearLesson(item.type)>=0))
        store(GearSeed,key,phase==EquipmentPhaseRemove ? 0 : lent>=0 ? lent+1 : -1);
    // Refresh a chosen path when its last qualifying piece changes. A
    // temporary undressing or an AI copy cannot commit a class decision.
    if (saved && advancedClasses() && careerValue(who.id,ChosenPath))
        reviewCareer(&who,false);
}

void changeEquipment(hero* who,int slot,const type_artifact& item,bool equip)
{
    // Equipment won in battle goes through the same transition as a manual change.
    if (unsigned(slot)<kNumArtifactSlots && unsigned(item.type)<kNumArtifactTypes)
        applyEquipment(*who,slot,item,equip ? EquipmentPhaseEquip : EquipmentPhaseRemove);
}

void restoreEquipment(hero* who)
{
    applyEquipment(*who,-1,type_artifact(),EquipmentPhaseRestore);
}

bool relicList(const hero* h,int item,std::string& text)
{
    if (!h || unsigned(item)>=kNumArtifactTypes || !handles(onHeroSheet))
        return false;
    HeroDetail detail={0};
    detail.topic=TopicArtifact;
    ArtifactRecipe& recipe=detail.recipe;
    recipe.item=item;
    recipe.product=-1;
    snapshotInventory(recipe.inventory,*h);
    const int combo=akArtifactTraits[item].m_targetCombo;
    if (unsigned(combo)<kNumCombinationArtifacts) {
        const TArtifactComboTraits& whole=g_combinationArtifacts[combo];
        int product=whole.m_artifactId;
        if (unsigned(product)<kNumArtifactTypes && akArtifactTraits[product].m_name) {
            recipe.product=product;
            recipe.named=text.find(akArtifactTraits[product].m_name)!=std::string::npos;
            for (int i=0; i<kNumArtifactTypes; ++i) {
                if (!whole.m_components[i])
                    continue;
                if (recipe.count>=12)
                    return false;
                recipe.parts[recipe.count++]=i;
            }
        }
    }
    DetailNote note;
    if (!heroDetail(*h,detail,note))
        return false;
    text+=note.text;
    return true;
}

bool eagleSet(const hero* h)
{
    return advancedClasses() && h && h->IsWieldingArtifact(eArtifactBirdOfPerception) &&
        h->IsWieldingArtifact(eArtifactStoicWatchman) && h->IsWieldingArtifact(eArtifactEmblemOfCognizance);
}

// The AI estimate skips battlefield setup. Capture both sides before
// that branch, including battles against an unled army.
void battleOwners(const hero* attacker,const hero* defender)
{
    store(BattleOwner,0,attacker ? attacker->playerOwner : -1);
    store(BattleOwner,1,defender ? defender->playerOwner : -1);
}

bool keptOwner(const hero* h,int side)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(h->playerOwner)<kNumPlayers &&
        h->playerOwner==read(BattleOwner,side);
}

// The names and the order of the choices in schema.py.
enum { prizeCornucopia, prizeTomes, prizeTrophy, prizeRelic, prizeMedal, prizeBoots, prizeSummoner };

static void prize(hero* h,int phase,bool show)
{
    // An adventurer is too large for the game's stack.
    static BattlePrize e;
    static BattlePrizeResult r;
    memset(&e,0,sizeof(e));
    memset(&r,0,sizeof(r));
    e.phase=phase;
    adventurer(h,e.leader);
    strncpy(e.name,h->name,sizeof(e.name)-1);
    e.experience=max(0,h->experience);
    e.claimed=careerValue(h->id,RelicClaims)&511;
    r.resource=r.stat=r.relic=r.picture=r.unit=-1;
    const int owner=h->playerOwner;
    if (unsigned(owner)>=kNumPlayers || !emit(e,r) || owner!=h->playerOwner)
        return;
    if (r.relic>=161) {
        if (!h->add_to_backpack(type_artifact(TArtifact(r.relic))))
            return;
        setCareerValue(h->id,RelicClaims,e.claimed|(1<<(r.relic-161)));
    }
    if (r.text[0] && show)
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,r.picture,r.item,-1,0,-1,0,-1,0);
    if (r.resource>=0) {
        i32& stock=gpGame->player[owner].resources[r.resource];
        stock=min(i32(INT_MAX-r.amount),stock)+r.amount;
        if (phase==prizeCornucopia && owner==giCurPlayer && gpGame->IsLocalHuman(owner))
            refreshMapResources();
    }
    if (r.stat>=0)
        h->AdjustPrimarySkill(r.stat,1);
    if (r.unit>=0 && unitAvailable(r.unit)) {
        addStack(h->heroArmy,r.unit,r.recruits,-1);
    }
    if (r.movement) {
        h->currMobility=min(INT_MAX-r.movement,h->currMobility)+r.movement;
        if (show)
            refreshDialog(); // Boots of Polarity, 19578
    }
    if (r.experience)
        h->GiveExperience(min(r.experience,INT_MAX-h->experience),true,false);
}

// Lines 14205 to 16434. "left" is missing if another hero led the attack.
void setPrizes(hero* const* sides,bool human,int winner)
{
    hero* left=sides[0];
    const bool local=human && gpGame->IsLocalHuman(giCurPlayer);
    int side;
    enum { Thunar=129 };
    hero* thunar=gpGame->GetHero(THeroID(Thunar));
    if (human && thunar && thunar->id==Thunar && thunar->playerOwner>=0)
        prize(thunar,prizeSummoner,false);
    if (human) {
        for (side=0; side<2; ++side) {
            hero* h=sides[side];
            if (!keptOwner(h,side))
                continue;
            if (side==winner && wornOnce(h,eArtifactRingOfTheMagi)) {
                const int wins=careerValue(h->id,RingWins);
                if (wins<h->Level)
                    setCareerValue(h->id,RingWins,wins+1);
            }
            // The Cornucopia rewards either surviving owner.
            prize(h,prizeCornucopia,local && gpGame->IsHuman(h->playerOwner));
        }
        if (keptOwner(left,0)) {
            prize(left,prizeTomes,local);
            prize(left,prizeTrophy,local);
        }
    }
    if (human && keptOwner(left,0) && left->playerOwner==giCurPlayer && gpGame->IsHuman(giCurPlayer))
        prize(left,prizeRelic,local);
}

// 16637. A full set of class artifacts grows with the battles of the attacker.
void setWins(hero* h)
{
    static const int items[3][3]={{161,162,169},{163,168,165},{164,166,167}};
    if (!keptOwner(h,0))
        return;
    for (int i=0; i<3; ++i) {
        const int wins=careerValue(h->id,SetVictories+i);
        if (copies(h,items[i][0],-1) && copies(h,items[i][1],-1) && copies(h,items[i][2],-1) && wins<h->Level)
            setCareerValue(h->id,SetVictories+i,wins+1);
    }
}

// 19374 to 19581.
void bankPrizes(hero* h,bool human,int winner)
{
    if (!keptOwner(h,0))
        return;
    if (winner==0 && guardingBank()) {
        prize(h,prizeMedal,human && gpGame->IsLocalHuman(h->playerOwner));
        setCareerValue(h->id,ChambersTaken,careerValue(h->id,ChambersTaken)+1);
    }
    if (h->playerOwner==giCurPlayer && gpGame->player[giCurPlayer].currHero==h->id)
        prize(h,prizeBoots,human);
}

// ACM_Arts.txt assigns each portrait its artifact number. The template loader
// gives the title decoration its own number outside the portrait range.
class SetsWindow : public WindowDriver {
public:
    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action==WindowActionRight && unsigned(e.item)<kNumArtifactTypes)
            showPopup(akArtifactTraits[e.item].m_description);
        else
            emit(e,r);
    }
};

bool artifactSets()
{
    if (!advancedClasses())
        return false;
    SetsWindow driver;
    WindowState state;
    if (haveWindow(WindowKindArtifactSets))
        return showWindow(WindowKindArtifactSets,state,&driver);

    Window e={0};
    e.window=WindowKindArtifactSets;
    e.subject=1; // The text list also has space for the two sets without portraits.
    e.action=WindowActionOpen;
    std::auto_ptr<WindowResult> list(new WindowResult);
    memset(list.get(),0,sizeof(*list));
    driver.answer(e,*list);
    const char* names[21];
    int ids[21],count=0;
    for (int i=0; i<list->count && count<21; ++i) {
        const WindowChange& change=list->changes[i];
        if (change.op==WindowChangeText && unsigned(change.item-400)<21) {
            names[count]=change.text;
            ids[count++]=change.item;
        }
    }
    if (!count)
        return false;
    std::auto_ptr<WindowResult> detail(new WindowResult);
    int first=0;
    for (;;) {
        const char* rows[12];
        int n=0;
        while (n<10 && first+n<count) {
            rows[n]=names[first+n];
            ++n;
        }
        rows[n]="More sets";
        rows[n+1]="Done";
        const int chosen=askRadio("Artifact sets",rows,n+2,n+1);
        if (chosen<0 || chosen>n)
            return true;
        if (chosen==n) {
            first=first+n<count ? first+n : 0;
            continue;
        }
        e.action=WindowActionRight;
        e.item=ids[first+chosen];
        memset(detail.get(),0,sizeof(*detail));
        driver.answer(e,*detail);
        if (detail->box.text[0])
            NormalDialog(detail->box.text,NORMAL_DIALOG_DEFAULT);
    }
}
}
