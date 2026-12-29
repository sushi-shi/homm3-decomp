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
#include "era_challenge.h"
#include "era_creature_bank.h"
#include "era_rematch.h"
#include "era_career.h"
#include "era_difficulty.h"
#include "era_sites.h"
#include "era_ranks.h"
#include "era_talents.h"
#include "era_neutral.h"
#include "era_site_battle.h"
#include "era_creatures.h"
#include "era_repairs.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Anzahl_Abilities_List: a line of crexpbon.txt each, by kind, detail and value.
struct Ability {
    unsigned char kind,detail,value;
};
static const Ability s_abilities[30]={
    {'f','D',1},{'L',29,30},{'L',29,30},{'j',16,50},{'c',78,100},{'f','F',1},{'f','c',1},{'f','R',1},
    {'e','=',100},{'l',114,25},{'f','b',1},{'K',15,75},{'f','s',1},{'f','B',1},{'f','A',1},{'f','E',1},
    {'f','r',1},{'j',15,50},{'k',15,50},{'k',21,25},{'K',50,50},{'j',52,50},{'j',45,50},{'w','m',1},
    {'a',74,20},{'K',17,25},{'w','E',1},{'s',30,0},{'g','%',50},{'W','+',30}
};

// The same army slot can be reused by a summon during the fight. Clear its
// temporary abilities in army::Init, even if the new stack is the same type.
// BFBody of crexpo.cpp: the lines that the stack has by nature come first.
struct Guard {
    const army* stack;
    Talent lines[TALENTS];
};
static Guard s_guards[2][combatManager::MAX_COMBAT_ARMIES+1];
// A retry rebuilds the troops. Preserve the selected abilities separately
// from the live stack records, which army::Init clears on reuse.
struct GuardChoice {
    int unit;
    int origin;
    GuardTalentResult talent;
};
static GuardChoice s_choices[combatManager::MAX_COMBAT_ARMIES+1];
static int s_visitor=-1;
static VisitorStatsResult s_visitorStats;

void clearGuard(const army& stack)
{
    if (unsigned(stack.group)<2 && unsigned(stack.index)<=combatManager::MAX_COMBAT_ARMIES) {
        Guard& g=s_guards[stack.group][stack.index];
        if (g.stack==&stack)
            g.stack=NULL;
    }
}

const Talent* guardTalents(const army& a)
{
    if (unsigned(a.group)>=2 || unsigned(a.index)>combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    const Guard& g=s_guards[a.group][a.index];
    return g.stack==&a ? g.lines : NULL;
}

static bool officer(const army& a,int side)
{
    const int first=side==COMBAT_ATTACKER ? eCreatureCommanderAttacker : eCreatureCommanderDefender;
    return a.armyType>=first && a.armyType<first+kNumTownTypes;
}

static void observe(const army& a,GuardStats& s)
{
    const TCreatureTypeTraits& t=a.sMonInfo;
    s.attack=max(0,t.attackSkill);
    s.defense=max(0,t.defenseSkill);
    s.low=max(0,t.damageLowBound);
    s.high=max(0,t.damageHighBound);
    s.hp=max(1,t.hitPoints);
    s.speed=max(0,t.speed);
}

static void apply(army& a,const GuardStats& s)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    t.attackSkill=s.attack;
    t.defenseSkill=s.defense;
    t.damageLowBound=s.low;
    t.damageHighBound=max(s.low,s.high);
    t.hitPoints=a.origHitPoints=max(1,s.hp);
    t.speed=a.origSpeed=s.speed;
}

// A temporary leader has no player.
static bool wild(const combatManager& b)
{
    return b.iPlayer[1]<0;
}

void awaitVisitor(hero* attacker,const hero* leader,int owner,bool human)
{
    s_visitor=-1;
    if (!handles(onVisitor) || !human || BankFight::active())
        return;
    if (!attacker || owner>=0)
        return;
    Visitor e={{0}};
    challenge(e.options);
    e.level=attacker->Level;
    const int faction=leader ? akHeroClassTraits[leader->hero_class].m_townType : -1;
    e.officer=unsigned(faction)<kNumTownTypes ? eCreatureCommanderDefender+faction : -1;
    VisitorResult r={-1};
    if (!emit(e,r) || r.commander<0 || !unitAvailable(r.commander))
        return;
    s_visitor=r.commander;
    NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,r.commander);
}

static void grantAbilities(combatManager& b,int object,int subtype)
{
    for (int i=0;i<b.numArmies[1];++i) {
        army& a=b.Armies[1][i];
        if (a.numTroops<=0 || a.Is(creatureSummoned | creatureClone | creatureSiegeWeapon))
            continue;
        GuardTalent e={{0}};
        challenge(e.options);
        e.unit=a.armyType;
        e.object=object;
        e.subtype=subtype;
        e.shots=min(1000,max(0,a.sMonInfo.numShots));
        e.casts=min(1000,max(0,a.sMonInfo.m_numSpells));
        // A henchman has no adventure slot. Its creature still owns the
        // permanent lines and determines the room for temporary ones.
        e.room=freeLines(a.armyType);
        int k;
        for (k=0;k<30;++k)
            if (hasLine(a.armyType,s_abilities[k].kind,s_abilities[k].detail))
                e.owned|=1<<k;
        GuardChoice& choice=s_choices[i];
        if (!rematchRuns()) {
            choice.unit=a.armyType;
            choice.origin=a.origPos;
            if (!emit(e,choice.talent))
                return;
        } else if (choice.unit!=a.armyType || choice.origin!=a.origPos)
            continue;
        const GuardTalentResult& r=choice.talent;
        if (!r.picks[0])
            continue;
        Guard& g=s_guards[1][i];
        g.stack=&a;
        memcpy(g.lines,talents(a.armyType),sizeof(g.lines));
        int next=0;
        TCreatureTypeTraits& t=a.sMonInfo;
        for (k=0;k<4 && r.picks[k];++k) {
            while (next<TALENTS && g.lines[next].kind)
                ++next;
            if (next==TALENTS)
                break;
            const Ability& pick=s_abilities[r.picks[k]-1];
            g.lines[next].kind=char(pick.kind);
            g.lines[next].detail=pick.detail;
            memset(g.lines[next].level,pick.value,sizeof(g.lines[next].level));
            if (pick.kind!='f')
                continue;
            switch (pick.detail) {
            case 'D': t.attributes|=creatureTwoAttacks; break;
            case 'F': t.attributes|=creatureFlyingArmy; break;
            case 'R': t.attributes|=creatureFreeAttack; break;
            case 'B': t.attributes|=creatureHasExtendedAttack; break;
            case 'A': t.attributes|=creatureMultiHeaded; break;
            case 'E': t.attributes|=creatureNoMeleePenalty; break;
            case 'r': if (t.m_numSpells<=0) t.m_numSpells=1; break;
            }
        }
    }
}

// After the armies are in place and before the bonuses of the guards.
void beginChallenge(combatManager& b,const type_point& p)
{
    memset(s_guards,0,sizeof(s_guards));
    if (!rematchRuns())
        memset(s_choices,0,sizeof(s_choices));
    hero* lead=b.Heroes[0];
    bool human=lead && b.IsHuman[0];
    // Lines 2803-2829 check option 900 even when GEM fights out a computer
    // battle. Its plugin lets BM inspect both armies there (0x75EF87).
    if (wild(b) && handles(onGuardTalent) && battleRanks()) {
        const NewmapCell* c=p.is_valid() ? gpGame->get_cell(p) : NULL;
        grantAbilities(b,b.combatTown ? TOWN : c ? c->type : -1,c ? c->objectIndex : -1);
    }
    if (s_visitor<0 || !human)
        return;
    army* guest=unitAvailable(s_visitor) ?
        b.AddArmy(COMBAT_DEFENDER,TCreatureType(s_visitor),1,98,0,0) : NULL;
    if (!guest) {
        s_visitor=-1;
        return;
    }
    // A rematch rebuilds the same visitor, including damage and wards.
    if (!rematchRuns()) {
        VisitorStats e={{0}};
        challenge(e.options);
        e.level=lead->Level;
        e.attack=lead->GetPrimarySkill(0);
        e.defense=lead->GetPrimarySkill(1);
        for (int i=0;i<b.numArmies[0];++i) {
            const army& a=b.Armies[0][i];
            __int64 hp=__int64(max(0,a.numTroops))*max(0,a.sMonInfo.hitPoints);
            e.health=hp>=INT_MAX-e.health ? INT_MAX : e.health+int(hp);
        }
        memset(&s_visitorStats,0,sizeof(s_visitorStats));
        if (!emit(e,s_visitorStats))
            return;
    }
    const VisitorStatsResult& r=s_visitorStats;
    apply(*guest,r.stats);
    guest->sMonInfo.numShots=guest->sMonInfo.m_numSpells=0;
    static const int turns[]={5,3,7,10,10};
    for (int k=0;k<5;++k)
        if (r.protections[k])
            guest->SetSpellInfluence(r.protections[k],turns[k],TSkillMastery(k==2 ? 3 : 2),NULL);
}

// The first round searches the whole side. BM:G4 identifies a henchman
// by the remaining duration of Disguise on the specified hex.
static army* companion(combatManager& b,int side,bool commander,int hex)
{
    for (int i=0;i<b.numArmies[side];++i) {
        army& a=b.Armies[side][i];
        if (a.gridIndex==hex && (commander ? officer(a,side) : a.get_spell_time(eSpellDisguise)>0))
            return &a;
    }
    return NULL;
}

static void train(army* a,const army* other,bool computer,bool commander)
{
    if (!a || (!computer && !other))
        return;
    OfficerStats e={{0}};
    challenge(e.options);
    e.ai=computer;
    e.commander=commander;
    e.visited=s_visitor>=0;
    observe(*a,e.stats);
    if (other)
        observe(*other,e.mirror);
    OfficerStatsResult r={{0}};
    r.stats=e.stats;
    if (!emit(e,r))
        return;
    apply(*a,r.stats);
    if (r.clear)
        a->sMonInfo.m_numSpells=0;
}

// Line 3134: the Commanders of computer players, as the field is set up. The
// defender's comes first.
void trainOfficers(combatManager& b)
{
    if (!b.Heroes[1] || !handles(onOfficerStats))
        return;
    for (int side=1;side>=0;--side) {
        // OW:I resolves an unowned side to the player taking the turn. A
        // neutral defender can have a hero and still have no player.
        const int owner=b.iPlayer[side]==NO_PLAYER ? giCurPlayer : b.iPlayer[side];
        if (unsigned(owner)>=kNumPlayers || gpGame->IsHuman(owner))
            continue;
        // A full siege lineup can put the Commander after seven stacks
        // and four machines. Look through every deployed slot.
        for (int i=0;i<b.numArmies[side];++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops>0 && officer(a,side)) {
                train(&a,NULL,true,true);
                break;
            }
        }
    }
}

// Lines 2750, 4989 and 5030 in the first round.
void challengeRound(combatManager& b)
{
    if (!b.Heroes[0] || !wild(b))
        return;
    if (handles(onGuardBuffs)) {
        GuardBuffs e={{0}};
        challenge(e.options);
        army* stacks[combatManager::MAX_COMBAT_ARMIES+1];
        for (int i=0;i<b.numArmies[1];++i) {
            army& a=b.Armies[1][i];
            if (a.numTroops<=0 || a.Is(creatureSummoned | creatureClone | creatureSiegeWeapon))
                continue;
            stacks[e.stacks]=&a;
            e.shooter[e.stacks]=a.Is(creatureShootingArmy) != 0;
            e.undead[e.stacks++]=a.Is(creatureUndead) != 0;
        }
        GuardBuffsResult r={0};
        if (emit(e,r))
            for (int k=0;k<r.count;++k)
                for (int j=0;j<e.stacks;++j)
                    stacks[j]->SetSpellInfluence(r.buffs[j*4+k],50,TSkillMastery(1),NULL);
    }
    if (!b.IsHuman[0] || !handles(onOfficerStats))
        return;
    // The script looks for both on the hexes where they were placed. A bank has
    // others, and a companion that was moved before the battle is not found.
    train(companion(b,1,true,98),companion(b,0,true,88),false,true);
    train(companion(b,1,false,30),companion(b,0,false,20),false,false);
}

static void gain(hero* h,const ChallengePrizeResult& r)
{
    int icon=-1,value=0;
    if (r.resource>=0) {
        const int held=gpGame->player[h->playerOwner].resources[r.resource];
        value=min(r.count,INT_MAX-max(0,held));
        if (!value)
            return;
        h->GiveResource(r.resource,value);
        icon=r.resource;
    } else if (r.primary>=0) {
        if (h->GetStoredPrimarySkill(r.primary)>=primaryLimit())
            return;
        icon=RES_PRIMARY_SKILL_ATTACK+r.primary;
        value=1;
    } else if (r.experience) {
        icon=RES_EXPERIENCE;
        value=r.experience;
    } else if (r.spell) {
        int choices[kNumSpells],n=0;
        for (int id=0;id<kNumSpells;++id)
            if (!gpGame->m_spellDisabledInfo[id] && akSpellTraits[id].m_level>=1 &&
                akSpellTraits[id].m_level<=min(4,h->SSLevel[eSecSkillWisdom]+2) &&
                !h->is_in_spellbook(SpellID(id)))
                choices[n++]=id;
        if (!n)
            return;
        value=choices[Random(1,n)-1];
        icon=RES_SPELL;
    } else if (r.artifact) {
        value=randomArtifact(r.artifact);
        if (value<0)
            return;
        icon=RES_ARTIFACT;
    } else
        return;
    NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,icon,value);
    if (r.primary>=0 && h->GetStoredPrimarySkill(r.primary)<primaryLimit())
        h->AdjustPrimarySkill(r.primary,1);
    if (r.experience && h->experience<=INT_MAX-r.experience)
        h->GiveExperience(r.experience,true,false);
    if (icon==RES_SPELL)
        h->SetSpellAccess(SpellID(value),true,true);
    if (icon==RES_ARTIFACT)
        h->GiveArtifact(type_artifact(TArtifact(value)),false,false);
}

static void reward(hero* h,bool visitor)
{
    ChallengePrize e={{0}};
    challenge(e.options);
    e.commander=visitor;
    // A hero that was lost has no owner left.
    e.lost=h->playerOwner<0;
    e.level=h->Level;
    e.experience=max(0,int(h->experience));
    e.book=h->IsWieldingArtifact(eArtifactSpellbook);
    strncpy(e.name,h->name,sizeof(e.name)-1);
    ChallengePrizeResult r={-1,0,-1};
    if (emit(e,r))
        gain(h,r);
}

// After the battle: first for the Commander, then the general reward.
void challengePrize(hero* attacker,bool human,bool humanOnly)
{
    bool visited=s_visitor>=0;
    memset(s_choices,0,sizeof(s_choices));
    s_visitor=-1;
    if (!attacker || !human || !handles(onChallengePrize))
        return;
    if (visited)
        reward(attacker,true);
    if (!humanOnly)
        reward(attacker,false);
}

}
