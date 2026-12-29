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
#include "era_career.h"
#include "era_landmarks.h"
#include "era_field_training.h"
#include "era_arcana.h"
#include "era_mastery.h"
#include "era_classes.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

struct Wizard {
    const hero* owner;
    Grimoire skills;
    GrimoireResult effects;
    int spent,arrows;
    int turn,casts,used;
    SpellContinuationResult next;
};
static Wizard s_book[2];
static Practice* s_lesson;

void resetArcana()
{
    memset(s_book,0,sizeof(s_book));
    clearMastery();
}

static Wizard* book(const hero* who)
{
    if (who && advancedClasses())
        for (int i=0; i<2; ++i)
            if (who==s_book[i].owner)
                return &s_book[i];
    return NULL;
}

const SchoolEffects* schoolEffects(const hero* h)
{
    Wizard* w=book(h);
    return w ? &w->effects.effects : NULL;
}

static bool calculate(Wizard& w)
{
    GrimoireResult r={0};
    if (!emit(w.skills,r))
        return false;
    w.effects=r;
    return true;
}

static bool prepare(Wizard& w,const hero* who,int strength)
{
    memset(&w,0,sizeof(w));
    if (!advancedClasses() || !who || !handles(onGrimoire) || unsigned(who->id)>=kNumHeroes ||
        unsigned(who->hero_class)>=kNumHeroClasses)
        return false;
    Grimoire& e=w.skills;
    adventurer(who,e.leader);
    e.area=MAP_WIDTH;
    e.strength=strength;
    e.week=read(CurrentMagicWeek,0);
    e.arrowWins=max(0,min(1000,careerValue(who->id,ArrowWins)));
    e.gearPower=max(0,min(1000,who->GetPrimarySkill(ePriSkillPower)-innateSkill(who,ePriSkillPower)));
    e.mana=who->mana;
    e.capacity=who->GetMaxMana();
    for (int i=0; i<kNumSpells; ++i) {
        e.progress[i]=max(0,careerValue(who->id,SpellProgress+i));
        e.upgrade[i]=min(1000,max(0,careerValue(who->id,SpellUpgrade+i)));
    }
    if (!calculate(w))
        return false;
    w.owner=who;
    w.turn=-1;
    return true;
}

void studyMagic(combatManager& b,int side,int strength)
{
    if (!prepare(s_book[side],b.Heroes[side],strength))
        return;
    hero* caster=b.Heroes[side];
    caster->mana=short(min(32767,caster->mana+s_book[side].effects.manaBonus));
}

bool spellPermitted(const hero* caster,int spell)
{
    Wizard* w=book(caster);
    return !w || !gpCombatManager || w->turn!=gpCombatManager->turn_number ||
        !w->casts || unsigned(spell)>=kNumSpells || w->next.allowed[spell]!=0;
}

bool spellTurn(combatManager& b,const hero* caster,int spell)
{
    Wizard* w=book(caster);
    bool tome=freeCast(caster);
    if (!w || unsigned(spell)>=kNumSpells || !handles(onSpellContinuation))
        return tome;

    if (w->turn!=b.turn_number) {
        w->turn=b.turn_number;
        w->casts=0;
        w->next.roundBonus=0;
    }
    if (++w->casts>=64)
        return false;
    SpellContinuation e={{0}};
    e.leader=w->skills.leader;
    e.spell=spell;
    e.turn=w->turn;
    e.week=w->skills.week;
    e.mana=caster->mana;
    e.capacity=w->skills.capacity;
    e.casts=w->casts;
    e.used=min(1000,++w->used);
    e.expert=w->next.expert;
    e.bonus=w->next.bonus;
    e.roundBonus=w->next.roundBonus;
    e.weekBonus=w->next.weekBonus;
    e.tome=tome;
    e.roll=SRandom(0,100);
    e.weekRoll=SRandom(0,99);
    int i;
    for (i=10; i<kNumSpells; ++i)
        e.known[i]=caster->SpellIsAvailable(i) && !gpGame->m_spellDisabledInfo[i];
    SpellContinuationResult r={{0}};
    if (!emit(e,r)) {
        w->turn=-1;
        return tome;
    }
    w->next=r;
    int side=b.Heroes[1]==caster;
    if (r.refund && caster==b.Heroes[side])
        b.Heroes[side]->mana=short(min(32767,caster->mana+r.refund));
    if (r.speed) {
        int team=r.speed>0 ? side : 1-side;
        for (i=0; i<b.numArmies[team]; ++i) {
            army& a=b.Armies[team][i];
            // AC_Function_84 explicitly applies these two weeks only to IDs below 145.
            if (a.numTroops>0 && unsigned(a.armyType)<kNumCreatureTypes) {
                int speed=a.sMonInfo.speed;
                a.sMonInfo.speed=r.speed>0 ? speed+1 : max(2,speed-1);
            }
        }
    }
    for (i=10; i<kNumSpells; ++i)
        if (e.known[i] && r.allowed[i]) {
            if (r.notice[0] && !b.IsQuickCombat() && b.mainWindow && gpGame->IsLocalHuman(caster->playerOwner))
                b.mainWindow->combat_message(r.notice,true,false);
            return true;
        }
    return false;
}

int weekPower(const hero* caster)
{
    Wizard* w=book(caster);
    return w ? w->effects.gearBonus : 0;
}

bool recast(const hero* caster,int spell)
{
    Wizard* w=book(caster);
    return w && unsigned(spell)<70 && w->effects.recast[spell]!=0;
}

void cloneCost(hero* caster,const army* target)
{
    Wizard* w=book(caster);
    if (!w || !target || !w->effects.cloneHealth)
        return;
    __int64 health=__int64(target->numTroops)*target->sMonInfo.hitPoints;
    if (health<=0)
        return;
    __int64 points=health/w->effects.cloneHealth;
    int charge=points>32767 ? 32767 : int(points);
    caster->mana=short(max(w->effects.cloneReserve,caster->mana-charge));
}

int spellPotency(const hero* caster,int spell)
{
    Wizard* w=book(caster);
    return w && unsigned(spell)<kNumSpells ? w->effects.potency[spell] : 0;
}

static const char* name(int id)
{
    const char* text=akSpellTraits[id].m_name;
    return text && text[0] ? text : "Spell";
}

bool spellStudy(hero* h)
{
    Wizard w;
    if (!prepare(w,h,0))
        return false;
    const GrimoireResult& r=w.effects;
    char title[224];
    if (r.enabled)
        sprintf(title,"{Spell Trainer}\nMagic strength %d   Training chance %d%%\nUpgrades per battle %d",r.strength,r.chance,r.quota);
    else
        sprintf(title,"{Spell effects}\nMagic strength %d",r.strength);
    int known[kNumSpells],n=0;
    int i;
    for (i=0; i<kNumSpells; ++i) {
        int key=r.track[i];
        if ((h->SpellIsAvailable(i) || w.skills.progress[key]) &&
            (r.studied[i] || r.bonus[i] || i>=66))
            known[n++]=i;
    }
    if (!n) {
        NormalDialog(title,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        return true;
    }
    int start=0;
    for (;;) {
        char label[7][72],body[7][360];
        const char* choices[8];
        const char* help[8];
        int count=min(7,n-start);
        for (i=0; i<count; ++i) {
            int spell=known[start+i];
            int track=r.track[spell],rank=w.skills.upgrade[track];
            int casts=w.skills.progress[track];
            sprintf(label[i],"%.40s",name(spell));
            char effect[120],progress[150]="";
            if (spell>=66)
                sprintf(effect,"Summoned health %d",r.summoning[spell-66]);
            else if (spell>=15 && spell<=26)
                sprintf(effect,"Damage +%d%%",r.percent[spell]);
            else
                sprintf(effect,"Change to base effect %+d",r.bonus[spell]);
            if (r.studied[spell]) {
                sprintf(label[i],"%.32s  (%d)",name(spell),rank);
                if (spell>=15 && spell<=26)
                    sprintf(progress,"\nDamage ranks %d. Training slows at rank %d.",rank,r.limit[spell]);
                else if (r.limit[spell])
                    sprintf(progress,"\nRank %d. Successful casts %d of %d.",rank,casts,r.limit[spell]);
                else
                    sprintf(progress,"\nMaximum rank %d.",rank);
            }
            sprintf(body[i],"{%.65s}\n%s%s",name(spell),effect,progress);
            choices[i]=label[i];
            help[i]=body[i];
        }
        if (n>7) {
            choices[count]=start+count<n ? "Next page" : "First page";
            help[count]="View more spells.";
        }
        int choice=chooseDetails(title,choices,count+(n>7),help);
        if (choice<0)
            return true;
        if (choice==count)
            start=start+count<n ? start+count : 0;
        else
            NormalDialog(help[choice],NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    }
}

int spellValue(const hero* h,int spell,int value)
{
    Wizard* w=book(h);
    if (!w || unsigned(spell)>=kNumSpells)
        return value;
    int change=w->effects.bonus[spell];
    if (change>0 && value>INT_MAX-change)
        return INT_MAX;
    if (change<0 && value<INT_MIN-change)
        return 0;
    value+=change;
    if (spell==eSpellShield || spell==eSpellAirShield || spell==eSpellMuckAndMire ||
        (spell>=eSpellProtectionFromAir && spell<=eSpellProtectionFromEarth))
        value=max(1,min(100,value));
    if (spell==eSpellBacklash)
        value=min(100,value);
    return value;
}

int arcaneDamage(const hero* h,int spell,int damage)
{
    Wizard* w=book(h);
    if (!w || unsigned(spell)>=kNumSpells || damage<=0)
        return damage;
    __int64 value=__int64(damage)*(100+w->effects.percent[spell])/100;
    int factor=w->effects.schoolFactor[spell];
    if (w->effects.variance[spell])
        factor+=SRandom(0,w->effects.variance[spell]);
    if (factor)
        value=value*factor/100;
    if (w->effects.weekMana && h->mana>0)
        value+=h->mana;
    return value>=INT_MAX ? INT_MAX : int(value);
}

int duration(const hero* h,int rounds)
{
    Wizard* w=book(h);
    return w && w->effects.duration ? w->effects.duration : rounds;
}

int summonCount(const hero* h,int spell,int& type)
{
    Wizard* w=book(h);
    if (!w || spell<66 || spell>69 || !unitAvailable(type))
        return 0;
    int index=spell-66,amount=w->effects.summoning[index];
    if (!amount)
        return 0;
    if (w->effects.upgraded[index]) {
        const int upgrades[]={eCreatureEnergyElemental,eCreatureMagmaElemental,eCreatureIceElemental,eCreatureStormElemental};
        if (unitAvailable(upgrades[index]))
            type=upgrades[index];
    }
    int hp=max(1,akCreatureTypeTraits[type].hitPoints);
    return amount/hp+(amount%hp!=0);
}

Practice::Practice(combatManager& b,const hero* h,int spell,int mastery)
    : m_battle(b),m_who(h),m_spell(spell),m_mastery(mastery),m_targets(0),m_previous(s_lesson)
{
    s_lesson=this;
}

void Practice::strike(const army* a,int spell,int damage)
{
    Practice* p=s_lesson;
    if (!p || p->m_spell!=spell || !p->m_who || !a || damage<=0 || a->numTroops<=0 ||
        unsigned(a->group)>1 || unsigned(a->index)>=combatManager::MAX_COMBAT_ARMIES ||
        p->m_battle.Heroes[a->group]==p->m_who || !unitAvailable(a->armyType))
        return;
    p->m_targets|=1U<<a->index;
}

Practice::~Practice()
{
    s_lesson=m_previous;
    Wizard* w=book(m_who);
    if (w && m_spell==eSpellMagicBolt && w->arrows<2 && m_targets &&
        w->effects.effects.values[m_spell]>0 && w->skills.arrowWins<=w->effects.effects.values[m_spell]) {
        int side=m_battle.Heroes[0]==m_who ? 1 : 0;
        for (int i=0; i<combatManager::MAX_COMBAT_ARMIES; ++i)
            if ((m_targets&(1U<<i)) && m_battle.Armies[side][i].numTroops<=0) {
                ++w->arrows;
                w->skills.arrowWins=min(1000,w->skills.arrowWins+1);
                setCareerValue(m_who->id,ArrowWins,w->skills.arrowWins);
                calculate(*w);
                break;
            }
    }
    if (!w || !w->effects.enabled || unsigned(m_spell)>=kNumSpells ||
        !w->effects.studied[m_spell] || w->spent>=w->effects.quota || !w->skills.leader.human)
        return;
    SpellLesson e={{0}};
    int key=w->effects.track[m_spell];
    e.leader=w->skills.leader;
    e.spell=m_spell;
    e.mastery=m_mastery;
    e.progress=w->skills.progress[key];
    e.upgrade=w->skills.upgrade[key];
    e.chance=w->effects.chance;
    e.quota=w->effects.quota;
    e.spent=w->spent;
    e.quick=m_battle.IsQuickCombat();
    int enemy=m_battle.Heroes[0]==m_who ? 1 : 0;
    int i;
    for (i=0; i<combatManager::MAX_COMBAT_ARMIES; ++i) {
        if (!(m_targets&(1U<<i)))
            continue;
        const army& a=m_battle.Armies[enemy][i];
        e.hit=1;
        if (a.numTroops<1) {
            e.slain=1;
            e.tier=max(e.tier,int(a.sMonInfo.level));
        }
    }
    for (i=0; i<4; ++i)
        e.roll[i]=roll16();
    SpellLessonResult r={e.progress,e.upgrade,e.spent};
    if (!emit(e,r) || r.spent>e.quota ||
        (r.progress==e.progress && r.upgrade==e.upgrade))
        return;
    w->spent=r.spent;
    setCareerValue(m_who->id,SpellProgress+key,r.progress);
    setCareerValue(m_who->id,SpellUpgrade+key,r.upgrade);
    w->skills.progress[key]=r.progress;
    w->skills.upgrade[key]=r.upgrade;
    calculate(*w);
    if (r.message[0] && m_battle.mainWindow && !e.quick && gpGame->IsLocalHuman(m_who->playerOwner)) {
        char line[188];
        sprintf(line,"%.54s. %s",name(m_spell),r.message);
        m_battle.mainWindow->combat_message(line,true,false);
    }
}

// Remember three of the original seven army slots. Each record holds the
// creature and slot, then four groups of eight 3-bit mastery codes. Zero
// means absent, leaving room for spells learned without mastery.
void retainMagic(combatManager& b,int winner)
{
    if (unsigned(winner)>1)
        return;
    Wizard* w=book(b.Heroes[winner]);
    if (!w || !w->effects.durationLimit)
        return;
    int order[]={0,1,2,3,4,5,6};
    for (int n=0; n<3; ++n) {
        int pos=SRandom(n,6);
        int slot=order[pos];
        order[pos]=order[n];
        if (slot>=b.numArmies[winner])
            continue;
        const army& a=b.Armies[winner][slot];
        if (!unitAvailable(a.armyType) || a.numTroops<1 || a.Is(creatureSummoned))
            continue;
        int first=DruidMemory+n*5;
        int id=w->owner->id;
        for (int row=0; row<4; ++row) {
            unsigned bits=0;
            for (int col=0; col<8; ++col) {
                int i=row*8+col;
                SpellID spell=SpellID(i+27);
                int rounds=a.get_spell_time(spell);
                if (w->effects.remember[i] && rounds>0 && rounds<100 &&
                    unsigned(a.get_spell_level(spell))<=eMasteryExpert)
                    bits|=(1+a.get_spell_level(spell))<<(3*col);
            }
            if (bits) {
                setCareerValue(id,first,1+slot+8*a.armyType);
                setCareerValue(id,first+1+row,bits);
            }
        }
    }
}

void inheritMagic(combatManager& b,int side)
{
    Wizard* w=book(b.Heroes[side]);
    if (!w)
        return;
    int id=w->owner->id;
    if (w->effects.startSpell)
        for (int i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops>0 && !a.Is(creatureSiegeWeapon))
                a.SetSpellInfluence(w->effects.startSpell,99,eMasteryExpert,NULL);
        }
    for (int n=0; n<3; ++n) {
        int first=DruidMemory+n*5;
        int tag=careerValue(id,first);
        if (!tag)
            continue;
        setCareerValue(id,first,0);
        int slot=tag>0 ? (tag-1)%8 : 7;
        army& a=b.Armies[side][slot];
        for (int row=0; row<4; ++row) {
            unsigned bits=careerValue(id,first+1+row);
            if (!bits)
                continue;
            setCareerValue(id,first+1+row,0);
            if (!w->effects.durationLimit || slot>=7 || slot>=b.numArmies[side] ||
                a.numTroops<=0 || a.armyType!=(tag-1)/8)
                continue;
            for (int col=0; col<8; ++col) {
                int i=row*8+col;
                int level=(bits>>(col*3))&7;
                if (w->effects.remember[i] && level>0 && level<=4)
                    a.SetSpellInfluence(27+i,w->effects.durationLimit+(b.InPlacementPhase!=0),
                                        TSkillMastery(level-1),NULL);
            }
        }
    }
}
}
