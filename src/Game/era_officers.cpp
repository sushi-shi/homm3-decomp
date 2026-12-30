#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "creaturetype.h"
#include "misc.h"
#include "era.h"
#include "era_commanders.h"
#include "era_battle_hooks.h"
#include "module_memory.h"
#include "era_career.h"
#include "era_hits.h"
#include "era_specialist.h"
#include "era_actions.h"
#include "era_officers.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "era_store.h"
#include "bridge.h"

#include <limits.h>
#include <string.h>

namespace Era {

static bool career(const hero* h,Commander npc,OfficerCareerResult& r)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
        return false;
    if (!handles(onOfficerCareer))
        return false;
    OfficerCareer e={{0}};
    npc.abilities|=commandAbility(*h);
    adventurer(h,e.leader);
    e.npc=npc;
    for (int i=0; i<8; ++i)
        e.ancient[i]=min(50000,max(0,careerValue(h->id,AncientTraining+i)));
    e.inherited=careerValue(h->id,InheritedPath);
    e.pendant=careerValue(h->id,GearWins+4);
    const int chosen=careerValue(h->id,OfficerSpellId);
    e.selected=chosen>0 && chosen<=kNumSpells && careerValue(h->id,SpellPurchase+chosen-1) ? chosen-1 : -1;
    return emit(e,r);
}

static void profile(const hero* who,const Commander& npc,const OfficerCareerResult& r,Officer& o)
{
    o.path=careerValue(who->id,CommanderPath);
    o.kills=careerValue(who->id,CommanderKills);
    o.maximum=r.maximum;
    o.master=r.master;
    o.level=npc.level+1;
    o.hero=who->id;
    o.experienceLevel=who->Level;
    o.magic=npc.skills[4];
    o.faction=npc.faction;
    o.spell=r.spell;
    o.second=careerValue(who->id,SecondPassive)&511;
    o.inherited=careerValue(who->id,InheritedPath);
    o.total=careerValue(who->id,AncientTotal);
    o.reserve=false;
    o.constant=r.constant;
    o.dwarf=r.dwarf;
    o.golem=r.golem;
    memcpy(o.traits,r.traits,sizeof(o.traits));
}

static bool describe(hero* who,Officer& o,Commander* npc=NULL)
{
    Commander c;
    OfficerCareerResult r={0};
    if (!who || !commanderState(who,c) || !c.status || !career(who,c,r))
        return false;
    if (npc)
        *npc=c;
    profile(who,c,r,o);
    return true;
}

bool officerOf(const hero* who,Officer& o)
{
    return describe(const_cast<hero*>(who),o);
}

struct OfficerBattle {
    hero* owner;
    army* stack;
    int type, generation;
    Officer officer;
    int talents;
    unsigned revision;
};
static OfficerBattle s_force[2];

static bool active(const OfficerBattle& f)
{
    return f.owner && f.stack && f.type==f.stack->armyType && f.stack->numTroops>0 &&
        f.generation && f.generation==stackGeneration(*f.stack);
}

static OfficerBattle* identify(const army* a)
{
    if (!a || unsigned(a->group)>1)
        return NULL;
    OfficerBattle& f=s_force[a->group];
    return active(f) && f.stack==a ? &f : NULL;
}

void beginOfficers()
{
    memset(s_force,0,sizeof(s_force));
}

// A rule keeps the credits and the class in saved fields.
static void refresh(OfficerBattle& f)
{
    if (f.revision==Store::revision())
        return;
    Officer o={0};
    if (describe(f.owner,o))
        f.officer=o;
    f.revision=Store::revision();
}

// The class system resolves some talents of a Commander itself.
enum { TalentBlock = 8, TalentRegenerate = 11, TalentStare = 12 };

static bool talented(const army* a,int talent)
{
    const OfficerBattle* f=identify(a);
    return f && (f->talents & 1<<talent);
}

bool officerHeals(const army* a) { return talented(a,TalentRegenerate); }
bool officerIntercepts(const army* a) { return talented(a,TalentBlock); }
bool officerPoisons(const army* a) { return talented(a,TalentStare) && moduleSetting("enhanced_commanders")>0; }

// A rule has put the individual of a hero beside the army.
void bindOfficers(combatManager& battle)
{
    if (!handles(onOfficerCareer))
        return;
    for (int side=0; side<2; ++side) {
        hero* who=battle.Heroes[side];
        for (int i=0; who && i<battle.numArmies[side]; ++i) {
            army& a=battle.Armies[side][i];
            Officer officer={0};
            Commander npc;
            if (a.origPos>=0 || !marked(&a,TraitUnique) || !describe(who,officer,&npc))
                continue;
            OfficerBattle& f=s_force[side];
            f.owner=who;
            f.officer=officer;
            f.revision=Store::revision();
            f.talents=npc.abilities;
            f.stack=&a;
            f.type=a.armyType;
            f.generation=stackGeneration(a);
            break;
        }
    }
}

// Save what the hits collected before the field and its stacks disappear.
void finishOfficers(combatManager& battle)
{
    for (int side=0; side<2; ++side) {
        const OfficerBattle& f=s_force[side];
        if (f.owner && battle.Heroes[side]==f.owner)
            finishHits(f.owner,side,active(f));
        memset(&s_force[side],0,sizeof(s_force[side]));
    }
}

bool officerIn(int side,Officer& officer)
{
    return active(s_force[side]) && officerState(side,officer);
}

bool officerState(int side,Officer& officer)
{
    if (!s_force[side].owner)
        return false;
    refresh(s_force[side]);
    officer=s_force[side].officer;
    return true;
}

// Report whether the officer is in the formation or only on the hero's
// record. The tent's rule chooses which passives apply in each case.
bool tentOfficer(int side,Officer& officer)
{
    if (unsigned(side)>=2)
        return false;
    if (officerState(side,officer))
        return true;
    if (!gpCombatManager || !officerOf(gpCombatManager->Heroes[side],officer))
        return false;
    officer.reserve=true;
    return true;
}

// The commander on the field, dead or alive.
army* officerStack(int side)
{
    const OfficerBattle& f=s_force[side];
    return f.owner && f.stack && f.type==f.stack->armyType ? f.stack : NULL;
}

void clearOfficerSlot(const army& a)
{
    if (unsigned(a.group)>=2 || unsigned(a.index)>=combatManager::MAX_COMBAT_ARMIES ||
        !gpCombatManager || &a!=&gpCombatManager->Armies[a.group][a.index])
        return;
    OfficerBattle& f=s_force[a.group];
    if (&a==f.stack)
        f.stack=NULL;
}

// The spell calculations in spells.cpp also apply to other creature casts.
// Scope the override to this cast so the next hero keeps the normal formula.
static int s_spell=-1, s_quantity, s_castDepth;
int officerQuantity(int spell,int raw)
{
    return spell==s_spell && s_quantity>0 && CasterSide::depth()==s_castDepth ? s_quantity : raw;
}

void castOfficer(int spell,int hex,int quantity,int mastery)
{
    int oldSpell=s_spell,oldQuantity=s_quantity,oldDepth=s_castDepth;
    s_castDepth=CasterSide::depth()+1;
    s_spell=spell;
    s_quantity=quantity;
    gpCombatManager->CastSpell(SpellID(spell),hex,combatManager::eCasterCreature,-1,TSkillMastery(mastery),1);
    s_spell=oldSpell;
    s_quantity=oldQuantity;
    s_castDepth=oldDepth;
}

// Advanced Classes 10434, also used by Cure. Work from the pre-cast
// stack because the spell can already have changed its count or wounds.
void nourish(army& a,int count,int lost,int amount)
{
    const int hp=a.sMonInfo.hitPoints;
    if (hp<1 || amount<=0 || count<0 || count>a.origNumTroops || a.origNumTroops<1)
        return;
    const __int64 capacity=__int64(a.origNumTroops)*hp;
    __int64 life=__int64(count)*hp-lost+amount;
    if (life<=0)
        return;
    if (life>capacity)
        life=capacity;
    // Rounding up once leaves zero wounds for an exact multiple of HP.
    a.numTroops=1+int((life-1)/hp);
    a.residualDamage=int(__int64(a.numTroops)*hp-life);
}
}
